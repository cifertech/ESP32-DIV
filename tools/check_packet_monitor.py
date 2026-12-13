#!/usr/bin/env python3
"""Check the "unreachable cleanup" fixes (#274, #275, #255).

#274 — leaving Packet Monitor on a *touch* exit never called pcapStop(), so the
radio stayed in promiscuous mode and the pcap stayed open. The cleanup branches
inside ptmLoop() are only reached on a physical BTN_SELECT press. The fix is a
ptmTeardown() that the dispatcher calls after its feature loop.

#275 — the capture pool held 3 slots on classic ESP32 while the UI loop drained
at most 12 per pass, so a handshake burst was dropped before it reached the
card. The pool is now 8 and the drain budget is derived from it.

The same shape appears in SubGHz: the jammer and the jamming detector only
clean up inside their own loop functions, which the dispatcher stops calling the
moment it sees a touch exit. Both now expose a Teardown() the dispatcher calls.

This script asserts the structural invariants. It does not run the firmware.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WIFI = ROOT / "ESP32-DIV" / "wifi.cpp"
SHARED = ROOT / "ESP32-DIV" / "shared.h"
INO = ROOT / "ESP32-DIV" / "ESP32-DIV.ino"
CONFIG = ROOT / "ESP32-DIV" / "config.h"
WIFICONFIG = ROOT / "ESP32-DIV" / "wificonfig.h"


def fail(msgs, msg):
    msgs.append(msg)


def main():
    failures = []

    for path in (WIFI, SHARED, INO, CONFIG, WIFICONFIG):
        if not path.exists():
            fail(failures, f"{path} not found")
    if failures:
        for f in failures:
            print("FAIL: " + f, file=sys.stderr)
        return 1

    wifi = WIFI.read_text(encoding="utf-8")
    shared = SHARED.read_text(encoding="utf-8")
    ino = INO.read_text(encoding="utf-8")

    # --- #274: teardown must exist, be declared, and be called by dispatch ---
    if "void ptmTeardown()" not in wifi:
        fail(failures, "ptmTeardown() is not defined in wifi.cpp")
    else:
        body = wifi[wifi.find("void ptmTeardown()"):]
        body = body[: body.find("\n}") + 2]
        for needed in ("esp_wifi_set_promiscuous(false)", "pcapStop()"):
            if needed not in body:
                fail(failures, f"ptmTeardown() does not call {needed}")
        if "s_ptmHwReady = false" not in body:
            fail(failures, "ptmTeardown() does not reset s_ptmHwReady")

    for cfg in (CONFIG, WIFICONFIG):
        text = cfg.read_text(encoding="utf-8")
        if "void ptmTeardown();" not in text:
            fail(failures, f"ptmTeardown() is not declared in {cfg.name}")

    calls = len(re.findall(r"PacketMonitor::ptmTeardown\(\)", ino))
    if calls < 2:
        fail(
            failures,
            f"ESP32-DIV.ino calls PacketMonitor::ptmTeardown() {calls} time(s); "
            "both Packet Monitor dispatch sites need it",
        )

    # --- #275: pool size and drain budget ---
    pools = [int(m) for m in re.findall(r"#define ESP32DIV_PCAP_POOL_SIZE\s+(\d+)", shared)]
    if not pools:
        fail(failures, "ESP32DIV_PCAP_POOL_SIZE is not defined in shared.h")
    for p in pools:
        if p < 8:
            fail(
                failures,
                f"ESP32DIV_PCAP_POOL_SIZE is {p}; below 8 a handshake burst "
                "overflows the pool (issue #275)",
            )

    if "PCAP_DRAIN_BUDGET" not in wifi:
        fail(failures, "PCAP_DRAIN_BUDGET is not defined; drain is a magic number")
    else:
        m = re.search(r"PCAP_DRAIN_BUDGET\s*=\s*PCAP_POOL_SIZE", wifi)
        if not m:
            fail(failures, "PCAP_DRAIN_BUDGET is not derived from PCAP_POOL_SIZE")
        if "drained < PCAP_DRAIN_BUDGET" not in wifi:
            fail(failures, "the drain loop does not use PCAP_DRAIN_BUDGET")

    # The old hard-coded cap must be gone.
    if re.search(r"drained\s*<\s*12\b", wifi):
        fail(failures, "a hard-coded drain cap of 12 is still present")

    # --- #255: SubGHz jammer and jamming detector teardown ---
    subghz = (ROOT / "ESP32-DIV" / "subghz.cpp").read_text(encoding="utf-8")
    for fn, why in (
        ("void Teardown()", "jamming detector leaves the CC1101 running"),
        ("void subjammerTeardown()", "SubGHz jammer leaves the CC1101 in TX"),
    ):
        if fn not in subghz:
            fail(failures, f"{fn} is not defined in subghz.cpp ({why})")

    for call in ("jammingdetector::Teardown()", "subjammer::subjammerTeardown()"):
        n = len(re.findall(re.escape(call), ino))
        if n < 2:
            fail(
                failures,
                f"ESP32-DIV.ino calls {call} {n} time(s); both dispatch sites need it",
            )

    # The jammer teardown must actually park the radio.
    m = re.search(r"void subjammerTeardown\(\)\s*\{(.*?)\n\}", subghz, re.S)
    if m:
        body = m.group(1)
        if "setSidle()" not in body:
            fail(failures, "subjammerTeardown() does not call setSidle()")
        if "jammingRunning = false" not in body:
            fail(failures, "subjammerTeardown() does not clear jammingRunning")

    # --- #217/#190/#164: deauther state cleared on exit ---
    if "void deautherTeardown()" not in wifi:
        fail(failures, "deautherTeardown() is not defined in wifi.cpp "
                       "(stale attack_running blocks re-entry)")
    else:
        m = re.search(r"void deautherTeardown\(\)\s*\{(.*?)\n\}", wifi, re.S)
        body = m.group(1) if m else ""
        for needed, why in (
            ("attack_running = false", "attack flag not cleared"),
            ("selected_ap_index = -1", "selected AP not reset"),
            ("consecutive_failures = 0", "failure counter not reset"),
        ):
            if needed not in body:
                fail(failures, f"deautherTeardown() does not do: {needed} ({why})")

    n = len(re.findall(r"Deauther::deautherTeardown\(\)", ino))
    if n < 2:
        fail(failures, f"ESP32-DIV.ino calls Deauther::deautherTeardown() {n} time(s); "
                       "both dispatch sites need it")

    # --- #126/#130: background Wi-Fi scanner must not race a foreground scan ---
    if "bgScanPaused" not in wifi:
        fail(failures, "bgScanPaused is not defined; the background scanner can "
                       "race a foreground scan and reboot the device (#126)")
    else:
        # The flag must be tested before any radio call in the task loop.
        task = re.search(r"static void bgWifiScanTask\(void\* ?\)\s*\{(.*?)\n\}",
                         wifi, re.S)
        if not task:
            fail(failures, "bgWifiScanTask() not found")
        else:
            body = task.group(1)
            guard = body.find("bgScanPaused")
            first_radio = min(
                [i for i in (body.find("WiFi.mode"), body.find("WiFi.scanDelete"),
                             body.find("WiFi.scanNetworks")) if i >= 0] or [-1])
            if guard < 0 or (first_radio >= 0 and guard > first_radio):
                fail(failures, "bgWifiScanTask() does not check bgScanPaused before "
                               "touching the radio")

    for fn in ("void pauseBackgroundWifiScan()", "void resumeBackgroundWifiScan()"):
        if fn not in wifi:
            fail(failures, f"{fn} is not defined in wifi.cpp")

    if "WifiScan::pauseBackgroundWifiScan()" not in wifi:
        fail(failures, "wifiscanSetup() does not pause the background scanner")
    if "void wifiscanTeardown()" not in wifi:
        fail(failures, "wifiscanTeardown() is not defined")

    n = len(re.findall(r"WifiScan::wifiscanTeardown\(\)", ino))
    if n < 2:
        fail(failures, f"ESP32-DIV.ino calls WifiScan::wifiscanTeardown() {n} time(s); "
                       "both dispatch sites need it")

    if failures:
        print("FAIL: unreachable-cleanup fixes regressed", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1

    print("OK: teardown paths (#126/#217/#255/#274), radio serialisation and "
          "capture pool (#275) in place")
    return 0


if __name__ == "__main__":
    sys.exit(main())
