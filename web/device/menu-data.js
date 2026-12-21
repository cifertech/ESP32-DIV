/* menu-data.js — menu structure extracted from ESP32-DIV/ESP32-DIV.ino.
 *
 * Kept in sync by hand with the firmware arrays:
 *   menu_items            (NUM_MENU_ITEMS = 8)
 *   wifi_page0_items / wifi_page1_items
 *   bluetooth_page0_items / bluetooth_page1_items
 *   nrf_submenu_items, subghz_submenu_items, tools_submenu_items
 *   other_submenu_items, rfid_submenu_items, gps_submenu_items,
 *   ir_submenu_items, about_submenu_items
 *
 * This is display data for the browser preview only. It does not run
 * firmware code and does not claim any feature works on hardware.
 */

export const MAIN_MENU = [
  { label: 'WiFi', icon: 'wifi' },
  { label: '2.4GHz', icon: 'jammer' },
  { label: 'More', icon: 'dialog' },
  { label: 'Settings', icon: 'setting' },
  { label: 'Bluetooth', icon: 'spoofer' },
  { label: 'SubGHz', icon: 'analyzer' },
  { label: 'Tools', icon: 'stat' },
  { label: 'About', icon: 'question' },
];

/* WiFi submenu is paged: 8 items, 7 items, then 2 items. */
export const WIFI_PAGES = [
  [
    'Packet Monitor',
    'Beacon Spammer',
    'WiFi Deauther',
    'Probe Request Flood',
    'Deauth Detector',
    'WiFi Scanner',
    'Captive Portal',
    'Hidden SSID Revealer',
  ],
  ['WPS Scanner', 'ARP Scanner', 'Karma Attack', 'Fox Hunt', 'Channel Analyzer', 'Evil Twin Detect', 'Rogue AP Scanner'],
  ['Station Tracker', 'Hash Export', 'Ghost Detector'],
];

export const BLUETOOTH_PAGES = [
  [
    'BLE Jammer',
    'BLE Spoofer',
    'Sour Apple',
    'AirTag Spoofer',
    'AirTag Sniffer',
    'Sniffer',
    'BLE Scanner',
    'BLE Rubber Ducky',
  ],
  ['Skimmer Detect', 'Beacon Cloner', 'Flipper Detect', 'Flipper Spam'],
  ['GATT Explorer', 'BLE Fuzzer', 'Tracker Detector', 'Camera Finder', 'Flock Detect', 'Pwnagotchi Detect'],
];

/* These submenu pages mirror the paged firmware sections. */
export const PAGED_SUBMENUS = {
  '2.4GHz': [
    ['Scanner', 'Proto Kill', 'ESB Sniffer', 'ESB Replay', 'MouseJack Scan', 'MouseJack Inject'],
    ['2.4GHz Analyzer', 'Multi-Channel 24', 'Drone Detector', 'WiFi Cam Detect'],
  ],
  SubGHz: [
    ['Replay Attack', 'SubGHz Jammer', 'De Bruijn / Brute', 'Jamming Detector', 'Saved Profile', 'Tesla Charge Port'],
    ['Freq Scanner', 'Multi-Freq Scanner', 'FZ Analyzer', 'RAW Recorder', 'Bug Sweeper', 'ProtoView', 'Doorbell Brute', 'Garage Protocols'],
    ['TPMS', 'Weather', 'Smart Meter', 'Sensors', 'Relay Det'],
  ],
};

export const SUBMENUS = {
  '2.4GHz': PAGED_SUBMENUS['2.4GHz'].flat(),
  More: ['IR Remote', 'RFID/NFC', 'GPS', 'Patrol Scan', 'Main Menu'],
  SubGHz: PAGED_SUBMENUS.SubGHz.flat(),
  Tools: [
    'Serial Monitor',
    'Update Firmware',
    'Touch Calibrate',
    'SD File Manager',
    'Device Info',
    'Button Checker',
    'WiFi Setup',
    'TCP Port Scan',
    'Back to Main Menu',
  ],
  'RFID/NFC': [
    'Card Reader',
    'Card Clone',
    'Erase',
    'Dump',
    'Decode Access',
    'Jam Reader',
    'Tag Disrupt',
    'Disrupt Emulate',
    'Back to Main Menu',
  ],
  GPS: ['Wardriver', 'Satellite Scanner', 'Back to Main Menu'],
  'IR Remote': ['Record', 'Saved Profile', 'Universal Controller', 'Flipper Raw Import',
    'Macro Sequencer', 'TV-B-Gone', 'IR Brute Force', 'HVAC Controller', 'Back to Main Menu'],
  About: ['Back to Main Menu'],
  Settings: ['Brightness', 'Theme', 'Accent', 'Touch Calibrate', 'Back to Main Menu'],
};

/* Status-bar counters are simulated: the preview has no radio. */
/* What drawStatusBar() reads. The preview scans nothing and has no SD card,
 * so the counts stay 0 and sdMounted stays false; battery is null because the
 * default V2 profile configures no battery ADC pin, which is the same reason
 * the real device prints "N/A". tempC is a placeholder -- the device reads
 * its internal sensor, which the preview cannot do. */
export const PREVIEW_STATUS = {
  battery: null,
  wifiDevices: 0,
  bleDevices: 0,
  tempC: 41,
  sdMounted: false,
};
