/* Live WiFi dashboard — a running simulation of wifi.cpp's Karma screen.
 *
 * The firmware's dashboard (drawDashboard / updateHeader in wifi.cpp) is the
 * most informative screen on the device: three stat cards (learned SSIDs,
 * beacon rate, connected clients), an AP line, a "Top:" line with signal
 * bars, and an activity log. This focused screen adds a richer deterministic
 * mock than the generic local-only UI used for the other feature screens.
 *
 * This module recreates that screen's *layout and behaviour* and drives it
 * with a small deterministic simulation, so a reader can see what the device
 * looks like while it runs. It is explicitly not an emulator:
 *
 *   - nothing here transmits; it is arithmetic on arrays of strings
 *   - the radio counters are invented, not read
 *   - it cannot flash, scan, or affect hardware in any way
 *
 * The layout constants mirror wifi.cpp so the shapes agree; the numbers do
 * not claim to be measurements.
 */

/* Places (not a survey) — SSIDs a device in a city might overhear. Using a
 * fixed list keeps the simulation reproducible and avoids generating names
 * that could look like real networks near a reader. */
const SEED_SSIDS = [
  'HOME-2.4G', 'NETGEAR72', 'xfinitywifi', 'linksys', 'TP-Link_A4F2',
  'BT-HH6X2K', 'Virgin Media', 'SKY9C31', 'BTHub6-2J4M', 'EE-4G-WiFi',
  'AndroidAP_3221', 'iPhone-of-Sam', 'Guest', 'Vodafone-9F2C', 'dlink-D8A1',
];

const LOG_LINES = [
  ['[*] Karma armed', 'dim'],
  ['[+] LIVE - answering probes', 'ok'],
  ['[~] probe "HOME-2.4G" -42dBm', 'text'],
  ['[~] probe "xfinitywifi" -61dBm', 'text'],
  ['[+] learned 3 SSIDs', 'ok'],
  ['[*] hopping ch 6 -> 11', 'dim'],
  ['[~] probe "NETGEAR72" -55dBm', 'text'],
  ['[+] AP: xfinitywifi up', 'ok'],
  ['[~] 2 clients associated', 'text'],
  ['[!] no probes for 4s', 'warn'],
  ['[~] probe "AndroidAP_3221" -73dBm', 'text'],
  ['[+] learned 7 SSIDs', 'ok'],
];

/** Deterministic PRNG so a reload does not produce a different story. */
function makeRng(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s * 1664525 + 1013904223) >>> 0;
    return s / 0x100000000;
  };
}

export function createWifiDashboard() {
  const rng = makeRng(0x5eed1234);
  let started = false;
  let tick = 0;
  let learned = [];
  let clients = 0;
  let log = [];
  let channel = 6;
  /* Hold the rate, do not compute it in the getter: the getter runs on every
   * repaint, so deriving it there made the card flicker between random values
   * while nothing was happening. The firmware recomputes its rate on a timer
   * (tickBeaconRate), so this is recomputed on a tick too. */
  let beaconRate = 0;

  function pick() {
    return SEED_SSIDS[Math.floor(rng() * SEED_SSIDS.length)];
  }

  function learnedLabel() {
    return started ? learned.length : 0;
  }

  function rate() {
    return beaconRate;
  }

  function step() {
    tick++;
    if (!started) return;
    // Recomputed exactly once per tick, so repeated paints agree.
    beaconRate = 8 + Math.floor(rng() * 14);
    // A probe arrives every other tick, matching the log's pacing.
    if (tick % 2 === 0) {
      const ssid = pick();
      if (!learned.includes(ssid)) learned.push(ssid);
      log.push([`[~] probe "${ssid}" -${35 + Math.floor(rng() * 45)}dBm`, 'text']);
    }
    if (tick % 7 === 3) {
      channel = [1, 6, 11][Math.floor(rng() * 3)];
      log.push([`[*] hopping ch ${channel}`, 'dim']);
    }
    if (tick % 9 === 5 && clients < 3) {
      clients++;
      log.push([`[+] ${clients} client${clients > 1 ? 's' : ''} associated`, 'ok']);
    }
    if (log.length > 40) log = log.slice(-40);
  }

  function start() {
    if (started) {
      started = false;
      beaconRate = 0;
      log.push(['[*] Stopped', 'warn']);
    } else {
      started = true;
      clients = 0;
      learned = [];
      beaconRate = 8 + Math.floor(rng() * 14);
      log = LOG_LINES.slice(0, 2).map((l) => l.slice());
    }
  }

  function reset() {
    started = false;
    tick = 0;
    learned = [];
    clients = 0;
    log = [];
    channel = 6;
    beaconRate = 0;
  }

  return {
    get started() { return started; },
    get learned() { return learnedLabel(); },
    get beaconRate() { return rate(); },
    get clients() { return clients; },
    get channel() { return channel; },
    get log() { return log.slice(-6); },
    get apLine() {
      if (!started) return { text: learned.length ? 'Ready - press Start' : 'No SSIDs - Start or Add', tone: 'dim' };
      if (!learned.length) return { text: 'Waiting for probes...', tone: 'dim' };
      return { text: `AP: ${learned[learned.length - 1]}`, tone: 'text' };
    },
    get topLine() {
      const best = learned.length ? learned[learned.length - 1] : null;
      if (!started) return { text: 'Add = seed a test SSID', tone: 'dim', bars: -1 };
      if (!best) return { text: 'Top: waiting...', tone: 'dim', bars: -1 };
      // Bars from the simulated arrival order, not from a real RSSI reading.
      return { text: `Top: ${best}`, tone: 'accent', bars: Math.min(4, 1 + (learned.length % 4)) };
    },
    start,
    reset,
    step,
  };
}
