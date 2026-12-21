#!/usr/bin/env bash
# Run every host-side check in the repository.
#
# These are host checks only: no ESP32 toolchain, no hardware, no radio.
# Passing them does not validate firmware behaviour on a device.
set -uo pipefail
cd "$(dirname "$0")/.."

failures=0
run() {
  local name="$1"
  shift
  echo
  echo "━━━ $name ━━━"
  if "$@"; then
    echo "PASS: $name"
  else
    echo "FAIL: $name"
    failures=$((failures + 1))
  fi
}

run "C++ firmware helpers" ./tests/run_tests.sh
run "TST-507 TPMS decoder (host test)" bash -c 'g++ -std=c++17 -Wall -Wextra -Werror tests/tst507_decoder_test.cpp -o /tmp/tst507_decoder_test && /tmp/tst507_decoder_test'
run "Ghost Detector parser (host test)" bash -c 'g++ -std=c++17 -Wall -Wextra -Werror tests/test_wifi_ghost.cpp -o /tmp/test_wifi_ghost && /tmp/test_wifi_ghost'
run "Ghost Detector firmware wiring" python3 tests/firmware_logic/ghost_wiring_test.py
run "V2.1 GPS/NFC shared-pin handoff" python3 tests/firmware_logic/v21_gps_nfc_test.py
run "Menu cursor wraps within active submenu" \
  g++ -std=c++17 -Wall -Wextra -Werror -IESP32-DIV \
  tests/firmware_logic/menu_nav.cpp -o /tmp/spectra_menu_nav
run "Menu cursor wrap behavior" /tmp/spectra_menu_nav
run "Device Info screen (host stubs)" python3 tests/firmware_logic/device_info_test.py
run "Tools section screens (host stubs)" python3 tests/firmware_logic/tools_section_test.py
run "Flipper IR importer (mock SD)" python3 tests/firmware_logic/flipper_import_test.py
run "IR macro sequencer (mock SD)" python3 tests/firmware_logic/ir_macro_test.py
run "TV-B-Gone sweep (mock IR)" python3 tests/firmware_logic/tv_power_test.py
run "IR brute force (mock IR)" python3 tests/firmware_logic/ir_brute_test.py
run "Wi-Fi survey (mock WiFi)" python3 tests/firmware_logic/wifi_survey_test.py
run "Rogue AP trusted BSSID list" python3 tests/firmware_logic/rogue_ap_list_test.py
run "Flipper Detect and Spam (mock BLE)" python3 tests/firmware_logic/flipper_tools_test.py
run "Fast Pair advertisement (mock BLE)" python3 tests/firmware_logic/fast_pair_test.py
run "Beacon Cloner (mock BLE)" python3 tests/firmware_logic/beacon_cloner_test.py
run "Security guards" python3 tests/firmware_logic/security_guards_test.py
run "TCP scanner screen (mock Wi-Fi)" python3 tests/firmware_logic/tcp_scan_screen_test.py
run "TCP connect scanner" ./tests/run_tcp_connect.sh
run "Open Drone ID beacon decoder" ./tests/run_remoteid.sh
run "Test build sites agree (sanitizer drift)" python3 tools/check_test_build_sites.py
run "Fox Hunt screen type-checks (compile gate)" ./tests/run_foxhunt_screen.sh
run "Touch mapping + deauth guard (extracted shapes)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror -IESP32-DIV \
  tests/firmware_logic/touch_deauth.cpp -o /tmp/spectra_touch_deauth
run "Touch mapping + deauth guard (run)" /tmp/spectra_touch_deauth
run "Upstream issue fixes (fuel gauge, RF_CH tables, deauth layout)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror -IESP32-DIV \
  tests/firmware_logic/issue_fixes.cpp -o /tmp/spectra_issue_fixes
run "Upstream issue fixes (run)" /tmp/spectra_issue_fixes
run "Jammer channel tables in band (issue #259)" python3 tools/check_jammer_tables.py
run "Menu arrays match declared sizes (Fox Hunt)" python3 tools/check_menu_arrays.py
run "KILAZ feature parity table" python3 tools/check_feature_parity.py
run "ESP Web Tools manifests match release assets" python3 tests/test_esp_web_manifests.py
run "Merged firmware flash layout validation" python3 -m unittest tests.test_verify_merged_firmware
run "OUI parser vs registry format" python3 tools/check_oui_parser.py
run "Deauth frame geometry (issue #253)" python3 tools/check_deauth_frames.py
run "Teardown paths, radio serialisation, capture pool (#126, #217, #274, #275)" \
  python3 tools/check_packet_monitor.py
run "BleCompat 1.x callbacks (issue #97)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror \
  -Itests/firmware_logic/blemock_v1/nimble -IESP32-DIV \
  tests/firmware_logic/ble_v1.cpp -o /tmp/spectra_ble_v1
run "BleCompat 1.x callbacks (run)" /tmp/spectra_ble_v1
run "BleCompat 2.x callbacks (issue #97)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror \
  -Itests/firmware_logic/blemock_v2/nimble -IESP32-DIV \
  tests/firmware_logic/ble_v2.cpp -o /tmp/spectra_ble_v2
run "BleCompat 2.x callbacks (run)" /tmp/spectra_ble_v2
run "FftCompat 1.x (issue #22)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror \
  -Itests/firmware_logic/fftmock_v1 -IESP32-DIV \
  tests/firmware_logic/fft_v1.cpp -o /tmp/spectra_fft_v1
run "FftCompat 1.x (run)" /tmp/spectra_fft_v1
run "FftCompat 2.x (issue #22)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror \
  -Itests/firmware_logic/fftmock_v2 -IESP32-DIV \
  tests/firmware_logic/fft_v2.cpp -o /tmp/spectra_fft_v2
run "FftCompat 2.x (run)" /tmp/spectra_fft_v2
run "Battery sentinel (extracted from utils.cpp)" \
  python3 tests/firmware_logic/extract_test.py
run "EEPROM layout (extracted from wifi.cpp)" \
  python3 tests/firmware_logic/eeprom_test.py
run "SpectraSurvey scheduler + mock sketch" ./tools/SpectraSurvey/run_tests.sh
run "Python tools" python3 -m unittest tests.test_tools
run "Dependency manifest vs sketch API" python3 tools/audit_dependencies.py
run "Web installer bundle" python3 tools/make_web_installer.py --self-test
run "Namespace calls declared" python3 tools/check_namespace_calls.py
run "C++ includes cover namespaced calls" python3 tools/check_cpp_includes.py
run "Namespace calls (self-test)" python3 tools/check_namespace_calls.py --self-test
run "Third-party includes covered" python3 tools/check_includes_covered.py
run "Third-party includes (self-test)" python3 tools/check_includes_covered.py --self-test
run "Channel to frequency plan" python3 tools/check_channel_freq.py
run "Channel to frequency (self-test)" python3 tools/check_channel_freq.py --self-test
run "Dashboard server" python3 -m unittest tests.test_web_server
run "Device preview (module)" node tests/js/device_preview_test.mjs
run "Device preview (single file)" node tests/js/single_file_preview_test.mjs
run "Firmware source resolution" node tests/js/firmware_source_test.mjs
run "Degraded page (no build.json)" node tests/js/degraded_page_test.mjs
run "Boot artwork pixel comparison" python3 tests/firmware_logic/boot_art_test.py
run "V2 boot animation preview" node tests/js/boot_animation_test.mjs
run "Generated boot artwork matches firmware" python3 web/generate-boot-art.py --check
run "Preview artwork matches firmware" node tests/js/preview_artwork_test.mjs
run "Navy theme palette" node tests/js/theme_test.mjs
run "Live WiFi dashboard" node tests/js/wifi_dashboard_test.mjs
run "Live Fox Hunt screen" node tests/js/fox_hunt_test.mjs
run "Fox Hunt reachable from the menu" node tests/js/fox_hunt_nav_test.mjs
run "Fork configuration" node tests/js/fork_config_test.mjs

echo
if command -v python3 >/dev/null; then
  run "LLM red-team pipeline" bash -c \
    'cd integrations/llm-redteam && python3 -m unittest discover -s tests'
fi

echo
echo "══════════════════════════════════════"
if [ "$failures" -eq 0 ]; then
  echo "All host checks passed."
else
  echo "$failures check group(s) failed."
fi
exit "$failures"
