/* device.js — browser-only visual approximation of the ESP32-DIV V2 UI.
 *
 * NOT AN EMULATOR. It does not run ESP32 code, touch hardware, or transmit
 * radio signals. Screens, timings and colours are approximations built from
 * the firmware's menu arrays and the boot sequence in ESP32-DIV.ino.
 */

import {
  MAIN_MENU,
  WIFI_PAGES,
  BLUETOOTH_PAGES,
  PAGED_SUBMENUS,
  SUBMENUS,
  PREVIEW_STATUS,
} from './menu-data.js?v=dedsec-mock-7';
import { createWifiDashboard } from './wifi-dashboard.js?v=dedsec-mock-7';
import { createFoxHunt } from './fox-hunt.js?v=dedsec-mock-7';
import { BOOT_ART } from './boot-art.js?v=dedsec-mock-7';

/* The live dashboard runs on a timer while it is the visible screen. The
 * interval is set here, not in the module, so the simulation advances only
 * when someone is looking at it. */
const dashboard = createWifiDashboard();
let dashboardTimer = null;

function stopDashboardTimer() {
  if (dashboardTimer !== null) {
    clearInterval(dashboardTimer);
    dashboardTimer = null;
  }
}

function startDashboardTimer() {
  stopDashboardTimer();
  dashboardTimer = setInterval(() => {
    dashboard.step();
    if (state.feature === 'Karma Attack') render();
  }, 1200);
}

/* Fox Hunt advances faster than Karma because the firmware redraws it every
 * 200 ms and hops channels every 250 ms; a slower tick would hide the trend. */
const hunt = createFoxHunt();
let huntTimer = null;

function stopHuntTimer() {
  if (huntTimer !== null) {
    clearInterval(huntTimer);
    huntTimer = null;
  }
}

function startHuntTimer() {
  stopHuntTimer();
  huntTimer = setInterval(() => {
    hunt.step();
    if (state.feature === 'Fox Hunt') render();
  }, 700);
}

/* Both live screens are driven by timers; only one can be visible. */
function stopDatabaseTimers() {
  stopDashboardTimer();
  stopHuntTimer();
}

// Firmware setup(): 10 bitmap frames, 100 ms each, repeated twice, then
// the 500 ms logo. The preview adds a short, explicitly preview-only update
// card so recent firmware changes are visible without pretending the physical
// device displays a changelog during boot.
const BOOT_STEPS = [
  ...Array.from({ length: 20 }, (_, i) => ({ ms: 100, render: () => bootLoading(i % 10) })),
  { ms: 500, render: bootLogo },
  { ms: 2200, render: bootUpdateNotes },
];

const GLYPHS = {
  wifi: '\u2248',
  jammer: '\u2248!',
  dialog: '\u25a4',
  setting: '\u2699',
  spoofer: '\u2318',
  analyzer: '\u224b',
  stat: '\u25a6',
  question: '?',
};

const state = {
  view: 'boot', // boot | menu | list | feature
  bootStep: 0,
  selected: 0,
  title: '',
  items: [],
  page: 0,
  pages: null,
  feature: null,
  previewStep: 0,
  previewRunning: false,
  previewSelection: 0,
  previewDetail: false,
  showStatus: true,
  history: [],
};

const screen = document.getElementById('screen');
const layer = document.getElementById('screen-layer');
const live = document.getElementById('live-region');

/* ── helpers ─────────────────────────────────────────────────────── */

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function announce(message) {
  if (live) live.textContent = message;
}

function click(node, handler) {
  node.addEventListener('click', (event) => {
    event.stopPropagation();
    handler();
  });
}

/* ── status bar ──────────────────────────────────────────────────── */

/* The status bar, matching utils.cpp:drawStatusBar().
 *
 * Real layout, left to right: battery outline + fill + percent, then BLE icon
 * and count, Wi-Fi signal bars, temperature, and an SD icon. The preview used
 * to show only "N/A" and a temperature, so two of the five things the device
 * reports were simply missing.
 *
 * Colours follow the firmware: battery text green when known, red when low
 * (<=20%), white "N/A" when no ADC; Wi-Fi bars green when devices were found,
 * white otherwise; BLE cyan when devices were found. Unknown counts are 0
 * here, because the preview scans nothing.
 */
function renderStatusBar() {
  const bar = el('div', 'statusbar');
  if (!state.showStatus) return bar;

  const batt = el('div', 'batt');
  const shell = el('div', 'batt-shell');
  const pct = PREVIEW_STATUS.battery;
  if (pct === null) {
    batt.append(shell, el('span', 'batt-na', 'N/A'));
  } else {
    const fill = el('div', 'batt-fill');
    fill.style.width = `${Math.max(0, Math.min(100, pct))}%`;
    if (pct <= 20) fill.classList.add('low');
    batt.append(shell, el('span', pct <= 20 ? 'batt-pct low' : 'batt-pct', `${pct}%`));
    shell.append(fill);
  }
  bar.append(batt);

  const metrics = el('div', 'status-metrics');

  // BLE: 16x16 icon plus the scan count, cyan when anything was seen.
  const bleOn = PREVIEW_STATUS.bleDevices > 0;
  const ble = el('span', bleOn ? 'st-ble on' : 'st-ble');
  ble.append(el('span', 'st-icon', '\u16d7'));
  ble.append(el('span', 'st-num', String(PREVIEW_STATUS.bleDevices)));
  metrics.append(ble);

  // Wi-Fi: four bars, filled in proportion to the scan count (map 0..15 -> 0..100).
  const wifiOn = PREVIEW_STATUS.wifiDevices > 0;
  const strength = Math.max(0, Math.min(100,
    Math.round((PREVIEW_STATUS.wifiDevices / 15) * 100)));
  const wifi = el('span', wifiOn ? 'st-wifi on' : 'st-wifi');
  for (let i = 0; i < 4; i++) {
    const b = el('i', 'st-bar');
    if (wifiOn && strength > i * 25) b.classList.add('lit');
    b.style.height = `${(i + 1) * 3}px`;
    wifi.append(b);
  }
  metrics.append(wifi);

  metrics.append(el('span', 'st-temp', `${PREVIEW_STATUS.tempC}\u00b0C`));

  // SD card: filled when mounted. The preview has no card, so it stays hollow.
  const sd = el('span', PREVIEW_STATUS.sdMounted ? 'st-sd on' : 'st-sd');
  sd.append(el('span', 'st-sd-shape'));
  metrics.append(sd);

  bar.append(el('span', 'spacer'), metrics);
  return bar;
}

/* ── boot ────────────────────────────────────────────────────────── */

function bootLoading(frame) {
  const wrap = el('div', 'boot-layer');
  const image = el('img', 'boot-skull');
  image.src = BOOT_ART.loading[frame];
  image.alt = '';
  wrap.append(image);
  return wrap;
}

function bootLogo() {
  const wrap = el('div', 'boot-layer');
  const image = el('img', 'boot-logo');
  image.src = BOOT_ART.logo;
  image.alt = '';
  wrap.append(image,
    el('div', 'boot-title', 'ESP32-DIV'),
    el('div', 'boot-sub', 'by CiferTech'),
    el('div', 'boot-ver', BOOT_ART.version));
  return wrap;
}

function bootUpdateNotes() {
  const wrap = el('div', 'boot-layer boot-update');
  const card = el('section', 'boot-update-card');
  card.append(
    el('div', 'boot-update-kicker', 'PREVIEW · V2 / ESP32-S3'),
    el('div', 'boot-update-title', 'RECENT UPDATES'),
    el('div', 'boot-update-line', 'MENU  ·  Safer submenu navigation'),
    el('div', 'boot-update-line', 'FLASH · Image layout validation'),
    el('div', 'boot-update-line', 'UI       ·  Navy palette restored'),
    el('div', 'boot-update-foot', 'Preview notes only — not shown on device boot'));
  wrap.append(card);
  return wrap;
}

/* ── main menu ───────────────────────────────────────────────────── */

function openMenu() {
  stopDatabaseTimers();
  state.history = [];
  state.view = 'menu';
  state.selected = 0;
  state.title = '';
  state.items = [];
  state.pages = null;
  state.feature = null;
  render();
}

function renderMenu() {
  const grid = el('div', 'menu-grid');
  MAIN_MENU.forEach((item, index) => {
    const cell = el('div', `menu-cell${index === state.selected ? ' selected' : ''}`);
    cell.append(el('div', 'glyph', GLYPHS[item.icon] || '\u25a1'));
    cell.append(el('div', '', item.label));
    click(cell, () => {
      state.selected = index;
      openMainItem(item.label);
    });
    grid.append(cell);
  });
  return grid;
}

function openMainItem(label) {
  if (label === 'WiFi') return openPaged('WiFi', WIFI_PAGES);
  if (label === 'Bluetooth') return openPaged('Bluetooth', BLUETOOTH_PAGES);
  if (PAGED_SUBMENUS[label]) return openPaged(label, PAGED_SUBMENUS[label]);
  const items = SUBMENUS[label];
  if (items) return openList(label, items);
  return openFeature(label);
}

function openPaged(title, pages) {
  state.view = 'list';
  state.title = title;
  state.pages = pages;
  state.page = 0;
  state.items = pages[0];
  state.selected = 0;
  render();
}

function openList(title, items) {
  state.view = 'list';
  state.title = title;
  state.pages = null;
  state.page = 0;
  state.items = items;
  state.selected = 0;
  render();
}

function saveList() {
  if (state.view === 'list') {
    state.history.push({ title: state.title, items: state.items, pages: state.pages,
      page: state.page, selected: state.selected });
  }
}

function goBack() {
  if (state.view === 'feature' || (state.view === 'list' && state.history.length)) {
    stopDatabaseTimers();
    const previous = state.history.pop();
    if (!previous) return openMenu();
    Object.assign(state, previous, { view: 'list', feature: null });
    return render();
  }
  if (state.view === 'list') {
    if (state.pages && state.page > 0) {
      state.page -= 1;
      state.items = state.pages[state.page];
      state.selected = 0;
      return render();
    }
    return openMenu();
  }
}

function openFeature(name) {
  saveList();
  state.view = 'feature';
  state.title = name;
  state.feature = name;
  state.previewStep = 0;
  state.previewRunning = false;
  state.previewSelection = 0;
  state.previewDetail = false;
  state.selected = 0;
  state.items = [];
  // Two features have a running simulation behind them.
  stopDatabaseTimers();
  if (name === 'Karma Attack') {
    dashboard.reset();
    startDashboardTimer();
  } else if (name === 'Fox Hunt') {
    hunt.reset();
    startHuntTimer();
  }
  render();
}

/* ── list rendering ──────────────────────────────────────────────── */

function renderList() {
  const wrap = document.createDocumentFragment();

  wrap.append(el('div', 'list-header', state.title));

  const rows = el('div', 'list-rows');
  state.items.forEach((item, index) => {
    const row = el('div', `list-row${index === state.selected ? ' selected' : ''}`);
    row.append(el('span', 'idx', String(index + 1).padStart(2, '0')));
    row.append(el('span', '', item));
    click(row, () => {
      state.selected = index;
      activateListItem(item);
    });
    rows.append(row);
  });
  wrap.append(rows);

  if (state.pages) {
    const dots = el('div', 'page-dots');
    state.pages.forEach((_, i) => dots.append(el('span', i === state.page ? 'on' : '')));
    wrap.append(dots);
  }

  const footer = el('div', 'list-footer');
  footer.append(el('span', '', '\u25c0 Back'));
  if (state.pages) {
    footer.append(el('span', '', `${state.page + 1}/${state.pages.length}`));
  }
  const back = el('span', '', 'Exit \u25b6');
  click(back, () => openMenu());
  footer.append(back);
  wrap.append(footer);

  return wrap;
}

function activateListItem(item) {
  if (/back|main menu/i.test(item)) return openMenu();
  if (state.title === 'More' && SUBMENUS[item]) {
    saveList();
    return openList(item, SUBMENUS[item]);
  }
  openFeature(item);
}

/* ── generic tool screens: local mock UI only, never hardware actions ── */

export function toolPreviewModel(name) {
  const risky = /jam|deauth|flood|spoof|replay|inject|brute|disrupt|clone|attack|spam|kill|emulat|sour apple|proto kill|rubber ducky|mousejack|fuzz|hash export|hvac controller|tesla charge port|doorbell brute|garage protocols/i.test(name);
  let type = 'action';
  if (/karma attack/i.test(name)) type = 'karma';
  else if (/fox hunt/i.test(name)) type = 'hunt';
  else if (/device info/i.test(name)) type = 'info';
  else if (/tcp.*port|port.*scan/i.test(name)) type = 'ports';
  else if (/wifi setup/i.test(name)) type = 'wifi-setup';
  else if (/serial/i.test(name)) type = 'console';
  else if (/update/i.test(name)) type = 'update';
  else if (/gps|wardriver|satellite/i.test(name)) type = 'gps';
  else if (/hvac controller/i.test(name)) type = 'hvac';
  else if (/hash export/i.test(name)) type = 'hash-export';
  else if (/ghost detector/i.test(name)) type = 'ghost';
  else if (/patrol scan/i.test(name)) type = 'patrol';
  else if (/station tracker/i.test(name)) type = 'station-list';
  else if (/tpms|weather/i.test(name)) type = 'sensor';
  else if (/jamming detector|freq scanner|multi-freq|raw recorder|bug sweeper|protoview|relay det|smart meter|^sensors$/i.test(name)) type = 'radio-list';
  else if (/2\.4ghz analyzer|multi-channel 24|fz analyzer/i.test(name)) type = 'spectrum';
  else if (/tesla charge port|doorbell brute|garage protocols/i.test(name)) type = 'action';
  else if (/ir remote|universal controller|tv-b-gone|ir brute|macro sequencer|flipper raw|record/i.test(name)) type = 'ir';
  else if (/file|profile|saved|sd/i.test(name)) type = 'storage';
  else if (/brightness|theme|accent|calibrat|button checker|settings/i.test(name)) type = 'settings';
  else if (/channel analyzer|spectrum/i.test(name)) type = 'spectrum';
  // Don't misrender transmit/control tools as passive discovery lists just
  // because their names contain BLE or WiFi.
  else if (/jammer|spoofer|spammer|deauther|flood|sour apple|rubber ducky|flipper spam|inject|fuzzer/i.test(name)) type = 'action';
  else if (/ble|bluetooth|airtag|skimmer|beacon|flipper detect|gatt explorer|tracker detector|camera finder|flock detect|pwnagotchi detect/i.test(name)) type = 'ble-list';
  else if (/rfid|nfc|card|tag|access|erase|dump|decode/i.test(name)) type = 'rfid';
  else if (/wifi|ssid|access point|rogue|wps|arp|captive|deauth detector|probe request/i.test(name)) type = 'wifi-list';
  else if (/scan|detect|sniff|monitor|reader|hunt/i.test(name)) type = 'radio-list';

  const categories = {
    karma: 'WI-FI DASHBOARD', hunt: 'FOX HUNT', info: 'DEVICE INFORMATION',
    ports: 'TCP SCAN', 'wifi-setup': 'WI-FI SETUP', console: 'SERIAL MONITOR',
    update: 'FIRMWARE UPDATE', gps: 'GPS / WARD RIVER', rfid: 'RFID / NFC',
    ir: 'IR REMOTE', storage: 'SD / PROFILES', settings: 'SETTINGS',
    spectrum: 'CHANNEL ANALYZER', 'ble-list': 'BLE SCANNER',
    'wifi-list': 'WI-FI SCANNER', 'radio-list': 'RADIO SCANNER',
    'station-list': 'WI-FI STATION TRACKER', 'hash-export': 'CAPTURE EXPORT',
    ghost: 'PASSIVE WI-FI MONITOR', patrol: 'PASSIVE RF ACTIVITY MONITOR',
    hvac: 'IR HVAC CONTROLLER', sensor: 'SUB-GHZ SENSOR DECODER',
    action: 'TOOL CONTROL',
  };
  return { name, type, risky, category: categories[type] };
}

function renderToolSimulation(panel) {
  const model = toolPreviewModel(state.feature);
  const step = state.previewStep || 0;
  const status = model.risky && model.type === 'action'
    ? 'OUTPUT DISABLED · PREVIEW ONLY'
    : state.previewRunning ? 'RUNNING · LOCAL SIMULATION' : (step === 2 ? 'COMPLETE · SAMPLE ONLY' : 'READY');
  panel.className += ` tool-preview tool-preview-${model.type}`;
  panel.append(el('div', 'tool-category', model.category), el('div', 'tool-status', status));

  const row = (label, value, className = '') => {
    const item = el('div', `tool-row${className ? ` ${className}` : ''}`);
    item.append(el('span', 'tool-row-label', label), el('span', 'tool-row-value', value));
    return item;
  };
  const section = (title) => panel.append(el('div', 'tool-section-title', title));
  const action = (label, onClick, disabled = false) => {
    const button = el('button', `tool-action${disabled ? ' is-disabled' : ''}`, label);
    button.type = 'button'; button.disabled = disabled;
    if (!disabled) click(button, onClick);
    panel.append(button);
    return button;
  };
  const refresh = () => render();
  const setRunning = (running) => { state.previewRunning = running; state.previewStep = running ? 1 : 2; refresh(); };
  const selectNext = (count) => { state.previewSelection = (state.previewSelection + 1) % count; refresh(); };
  const toggleDetails = () => { state.previewDetail = !state.previewDetail; refresh(); };
  const sample = (label, value, selected = false) => panel.append(row(`${selected ? '>' : ' '} ${label}`, value, 'is-sample'));
  const detailOr = (heading, rows) => {
    section(state.previewDetail ? `${heading} · DETAILS` : heading);
    if (state.previewDetail) {
      sample('Selected item', rows[state.previewSelection % rows.length][0], true);
      sample('Signal / state', rows[state.previewSelection % rows.length][1]);
      panel.append(row('Data source', 'fabricated sample'));
    } else {
      rows.forEach(([label, value], index) => sample(label, value, index === state.previewSelection % rows.length));
    }
  };

  switch (model.type) {
    case 'station-list': {
      const stations = [['LAB-STATION-01', 'CH 6 · req 3 / assoc 1'], ['LAB-STATION-02', 'CH 11 · req 1 / assoc 0']];
      detailOr('OBSERVED STATIONS', stations);
      panel.append(row('Source', 'fabricated · no identifiers'), row('Capture', 'not connected'));
      action('Refresh local sample', () => { state.previewStep = (step + 1) % 3; refresh(); });
      action('Next station', () => selectNext(stations.length));
      break;
    }
    case 'hash-export':
      section('CAPTURE SUMMARY');
      sample('PMKID tuples', '2 · fabricated');
      sample('Source', 'demo capture only');
      panel.append(row('SD card', 'not mounted'), row('Hash contents', 'never displayed'));
      action('Export file · disabled', null, true);
      break;
    case 'ghost': {
      const channel = [1, 6, 11][state.previewSelection % 3];
      section('PASSIVE MANAGEMENT-FRAME COUNTS');
      sample('Hidden-SSID beacon frames', String(step * 2), false);
      sample('All beacon frames', String(step * 9), false);
      sample('Probe responses', String(step * 3), false);
      sample('Probe requests', `${step * 4} · aggregate only`, false);
      panel.append(row('Channel', `${channel} · sample`), row('Last signal', step ? '−61 dBm · sample' : 'N/A'));
      panel.append(row('Identifiers retained', 'none'), row('Radio access', 'not available in preview'));
      action(state.previewRunning ? 'Pause sample' : 'Start sample', () => setRunning(!state.previewRunning));
      action('Hop sample channel', () => selectNext(3));
      action('Reset sample counters', () => { state.previewStep = 0; state.previewRunning = false; refresh(); });
      break;
    }
    case 'patrol': {
      const threshold = 4 + (state.previewSelection % 4);
      const score = [0, 1, 3, 6][step];
      section('PASSIVE RF ACTIVITY · DEMO');
      sample('Activity level', `${score} / threshold ${threshold}`);
      sample('State', score >= threshold ? (state.previewDetail ? 'alert muted' : 'sample alert') : 'baseline / low');
      sample('Wi-Fi observations', `${[0, 2, 5, 9][step]} APs · peak ${['N/A', '−78', '−63', '−46'][step]} dBm`);
      sample('BLE advertisements', `${[0, 3, 7, 14][step]} · peak ${['N/A', '−81', '−66', '−49'][step]} dBm`);
      sample('Wideband samples', `${[0, 1, 2, 5][step]} elevated readings · fabricated`);
      panel.append(row('Data source', 'fabricated samples only'), row('Identifiers retained', 'none'), row('Browser radio access', 'not available'));
      action('Run local sample cycle', () => { state.previewStep = (step + 1) % 4; refresh(); });
      action('Raise threshold', () => { state.previewSelection = (state.previewSelection + 1) % 4; refresh(); });
      action(state.previewDetail ? 'Unmute sample alert' : 'Mute sample alert', () => { state.previewDetail = !state.previewDetail; refresh(); });
      action('Reset demo', () => { state.previewStep = 0; state.previewSelection = 0; state.previewDetail = false; refresh(); });
      break;
    }
    case 'sensor':
      section(model.name === 'TPMS' ? 'TIRE PRESSURE · DEMO' : 'WEATHER TELEMETRY · DEMO');
      if (model.name === 'TPMS') {
        sample('Sensor', 'TEST-TIRE-01');
        sample('Pressure', `${[32.4, 33.1, 32.8][step % 3]} psi`);
        sample('Temperature', `${[21, 22, 21][step % 3]} °C`);
        sample('Battery', 'good · fabricated');
      } else {
        sample('Profile', 'Bresser 5-in-1 · 868.3 MHz');
        sample('Temperature', `${[18.4, 18.6, 18.5][step % 3]} °C`);
        sample('Humidity', `${[54, 55, 54][step % 3]}%`);
        sample('Wind / rain', '2.1 m/s · 0.0 mm');
      }
      panel.append(row('Receiver', 'not connected'), row('Data source', 'fabricated sample'));
      action('Refresh sample', () => { state.previewStep = (step + 1) % 3; refresh(); });
      break;
    case 'wifi-list': {
      const results = [['LAB-NET', '−48 dBm · CH 6'], ['TEST-AP', '−67 dBm · CH 11'], ['GUEST-DEMO', '−79 dBm · CH 1']];
      detailOr('NETWORKS', results);
      if (!state.previewDetail) panel.append(row('Security', 'WPA2 / OPEN / WPA3'));
      action(state.previewRunning ? 'Stop scan' : 'Rescan · local mock', () => setRunning(!state.previewRunning));
      action('Next result', () => selectNext(results.length));
      action(state.previewDetail ? 'Back to results' : 'Details / Select', toggleDetails);
      break;
    }
    case 'ble-list': {
      const results = [['TEST-BEACON', '−54 dBm'], ['DEMO-TAG', '−68 dBm'], ['LAB-SENSOR', '−75 dBm']];
      detailOr('NEARBY DEVICES', results);
      if (!state.previewDetail) panel.append(row('Scan mode', 'passive · sample data'));
      action(state.previewRunning ? 'Stop sample scan' : 'Refresh local results', () => setRunning(!state.previewRunning));
      action('Next device', () => selectNext(results.length));
      action(model.risky ? 'Clone / spam · disabled' : (state.previewDetail ? 'Back to results' : 'Open details'), model.risky ? null : toggleDetails, model.risky);
      break;
    }
    case 'radio-list': {
      const results = [['TEST-DEVICE', '−58 dBm'], ['Channel', '6 · sample'], ['Protocol', 'unknown · mock']];
      detailOr('RECEIVED SAMPLES', results);
      panel.append(row('Capture', state.previewRunning ? 'active · mock' : 'idle · no receiver'));
      action(state.previewRunning ? 'Stop mock capture' : 'Start mock capture', () => setRunning(!state.previewRunning));
      action('Next sample', () => selectNext(results.length));
      break;
    }
    case 'spectrum':
      section('CHANNEL ACTIVITY · MOCK');
      [1, 6, 11].forEach((channel, i) => {
        const bar = el('div', 'tool-spectrum-row');
        bar.append(el('span', 'tool-spectrum-label', `CH ${channel}`));
        const track = el('span', 'tool-spectrum-track');
        const fill = el('span', 'tool-spectrum-fill');
        fill.style.width = `${[36, 72, 48][(i + step) % 3]}%`;
        track.append(fill); bar.append(track); panel.append(bar);
      });
      action('Refresh sample graph', () => { state.previewStep = (step + 1) % 3; refresh(); });
      break;
    case 'ports':
      section('TARGET / RESULTS');
      sample('192.0.2.1', 'TEST-NET');
      sample('80 / TCP', state.previewRunning ? 'checking · mock' : (step === 2 ? 'closed · mock' : 'not scanned'));
      sample('443 / TCP', state.previewRunning ? 'checking · mock' : (step === 2 ? 'open · mock' : 'not scanned'));
      panel.append(row('Network sockets', 'none opened'));
      action(state.previewRunning ? 'Stop mock scan' : (step === 2 ? 'Scan again' : 'Run mock scan'), () => setRunning(!state.previewRunning));
      break;
    case 'wifi-setup':
      section('SAVED NETWORK');
      sample('SSID', 'DEMO-NET');
      sample('Security', 'WPA2 · sample');
      panel.append(row('Password', 'not collected'), row('Connection', state.previewRunning ? 'connected · simulated' : (step === 2 ? 'disconnected · simulated' : 'not attempted')));
      action(state.previewRunning ? 'Disconnect · local only' : 'Connect · local only', () => setRunning(!state.previewRunning));
      break;
    case 'console': {
      section('SERIAL · 115200 BAUD');
      const lines = ['[boot] ESP32-DIV V2', '[info] preview console', '[ready] no device attached'];
      for (let i = 0; i < step; i++) lines.push(`[demo] sample log entry ${i}`);
      panel.append(el('pre', 'tool-console', lines.join('\n')));
      action('Append sample line', () => { state.previewStep = (step + 1) % 4; refresh(); });
      break;
    }
    case 'update':
      section('FIRMWARE');
      sample('Installed', 'v1.7.2');
      sample('Available', 'select a local .bin');
      panel.append(row('Update stage', ['idle', 'checking · mock', 'ready · no write'][step % 3]));
      panel.append(row('Write to flash', 'disabled'));
      action('Preview update steps', () => { state.previewStep = (step + 1) % 3; refresh(); });
      break;
    case 'gps':
      section('GPS STATUS');
      sample('Fix', step ? 'DEMO FIX' : 'NO FIX');
      sample('Satellites', `${step ? 4 + (step % 3) : 0} · mock`);
      sample('Coordinates', 'not available');
      panel.append(row('GPS receiver', 'not connected'));
      action('Refresh mock data', () => { state.previewStep = (step + 1) % 3; refresh(); });
      break;
    case 'rfid':
      section('CARD / TAG');
      sample('Reader', step ? 'DEMO TAG' : 'waiting');
      sample('UID', 'hidden · sample only');
      panel.append(row('Reader state', state.previewRunning ? 'reading · simulated' : 'idle'));
      action('Show mock read state', () => setRunning(!state.previewRunning));
      if (model.risky) action('Clone / write · disabled', null, true);
      break;
    case 'hvac': {
      const brands = ['DemoCool', 'SampleAir', 'LabClimate'];
      section('CANDIDATE NEC PROFILE');
      sample('Brand', brands[state.previewSelection % brands.length], true);
      sample('Code', `0x${(0x2a00 + state.previewSelection).toString(16).toUpperCase()} / 0x${(0x10 + state.previewSelection).toString(16).toUpperCase()}`);
      panel.append(row('Profile validity', 'unverified sample'), row('IR transmission', 'disabled · preview only'));
      action('Next brand', () => selectNext(brands.length));
      action(state.previewRunning ? 'Stop mock test' : 'Test profile · simulated', () => setRunning(!state.previewRunning));
      break;
    }
    case 'ir': {
      section('REMOTE CONTROL');
      const keys = ['POWER', 'VOL+', 'CH+', 'OK', 'VOL−', 'CH−'];
      const pad = el('div', 'tool-ir-pad');
      keys.forEach((key, index) => {
        const keyButton = el('button', `tool-ir-key${index === state.previewSelection ? ' selected' : ''}`, key);
        keyButton.type = 'button';
        click(keyButton, () => { state.previewSelection = index; state.previewStep = 1; refresh(); });
        pad.append(keyButton);
      });
      panel.append(pad, row('Selected key', keys[state.previewSelection], 'is-sample'), row('IR output', 'disabled · preview only'));
      break;
    }
    case 'storage': {
      const files = [['demo.ir', 'IR · sample'], ['example.sub', 'SubGHz · read-only'], ['readme.txt', 'text · sample']];
      detailOr('SD / PROFILE LIST', files);
      panel.append(row('SD status', 'not mounted'));
      action(state.previewDetail ? 'Back to files' : 'Open selected sample', toggleDetails);
      if (!state.previewDetail) action('Next file', () => selectNext(files.length));
      break;
    }
    case 'settings':
      section('DEVICE OPTIONS');
      sample('Brightness', `${[50, 70, 90][step % 3]}%`, state.previewSelection === 0);
      sample('Theme', ['DedSec', 'Navy', 'Stock'][step % 3], state.previewSelection === 1);
      sample('Accent', ['Blue', 'Red', 'White'][step % 3], state.previewSelection === 2);
      panel.append(row('Saved to device', 'no · preview only'));
      action('Change mock setting', () => { state.previewSelection = (state.previewSelection + 1) % 3; state.previewStep = (step + 1) % 3; refresh(); });
      break;
    default:
      section('CONTROL');
      sample('Mode', model.risky ? 'transmit action' : 'tool demo');
      panel.append(row('Hardware output', 'disabled'), row('Preview state', status));
      action('Start · disabled', null, true);
      action('Inspect UI state', () => { state.previewStep = (step + 1) % 3; refresh(); });
      break;
  }
  panel.append(el('div', 'tool-safety', 'PREVIEW ONLY · all sample data is fabricated; hardware actions are disabled.'));
}

/* ── feature screens ─────────────────────────────────────────────── */

function renderFeature() {
  const wrap = document.createDocumentFragment();
  wrap.append(el('div', 'list-header', state.title));

  const panel = el('div', 'feature-panels');
  panel.append(el('div', 'feature-title', state.title));

  if (state.feature === 'Karma Attack') {
    return renderKarma(panel);
  }

  if (state.feature === 'Fox Hunt') {
    return renderFoxHunt(panel);
  }

  if (state.feature === 'Device Info') {
    panel.append(
      el('div', 'feature-line', 'Board: ESP32-DIV V2 (preview)'),
      el('div', 'feature-line dim', 'Chip: ESP32-S3'),
      el('div', 'feature-line dim', 'Battery: N/A (simulated)'),
      el('div', 'feature-line warn', 'Heap and temperature unavailable'),
    );
  } else {
    renderToolSimulation(panel);
  }

  const back = el('div', 'feature-back', '\u25c0 Back');
  click(back, () => goBack());
  panel.append(back);
  wrap.append(panel);
  return wrap;
}

/* The live Karma dashboard, laid out like wifi.cpp:updateHeader().
 *
 * Stat cards: learned SSIDs | beacon rate | clients. Then the AP line, the
 * "Top:" line with signal bars, and the activity log. The Start/Stop button
 * is a real control in the preview because it is a real control on the
 * device (the centre touch key drives it there).
 */
function renderKarma(panel) {
  const d = dashboard;

  panel.classList.add('karma');
  panel.append(el('div', 'karma-live', d.started ? 'LIVE' : 'IDLE'));

  const cards = el('div', 'karma-cards');
  const card = (label, value, tone) => {
    const c = el('div', 'karma-card');
    c.append(el('div', `karma-value${tone ? ' ' + tone : ''}`, String(value)));
    c.append(el('div', 'karma-label', label));
    return c;
  };
  cards.append(
    card('SSIDS', d.learned, d.learned > 0 ? 'on' : ''),
    card('RATE', d.beaconRate, d.started && d.beaconRate > 0 ? 'accent' : ''),
    card('CLIENTS', d.clients, d.clients > 0 ? 'ok' : ''),
  );
  panel.append(cards);

  const ap = d.apLine;
  panel.append(el('div', `karma-line tone-${ap.tone}`, ap.text));

  const top = d.topLine;
  const topRow = el('div', 'karma-top');
  topRow.append(el('span', `karma-line tone-${top.tone}`, top.text));
  if (top.bars >= 0) {
    const bars = el('span', 'karma-bars');
    for (let i = 0; i < 4; i++) {
      const b = el('i', i < top.bars ? 'lit' : '');
      b.style.height = `${(i + 1) * 3}px`;
      bars.append(b);
    }
    topRow.append(bars);
  }
  panel.append(topRow);

  panel.append(el('div', 'karma-log-title', 'ACTIVITY'));
  const log = el('div', 'karma-log');
  const lines = d.log;
  if (!lines.length) {
    log.append(el('div', 'karma-log-line tone-dim', '* idle - press Start'));
  } else {
    for (const [text, tone] of lines) {
      log.append(el('div', `karma-log-line tone-${tone}`, text));
    }
  }
  panel.append(log);

  const controls = el('div', 'karma-controls');
  const toggle = el('button', d.started ? 'karma-btn stop' : 'karma-btn', d.started ? 'Stop' : 'Start');
  toggle.type = 'button';
  click(toggle, () => {
    d.start();
    render();
  });
  const add = el('button', 'karma-btn ghost', 'Add');
  add.type = 'button';
  click(add, () => {
    // Seeds one SSID, the same effect as the device's "Add" key.
    d.step();
    render();
  });
  controls.append(toggle, add);
  panel.append(controls);

  const back = el('div', 'feature-back', '\u25c0 Back');
  click(back, () => goBack());
  panel.append(back);
  return panel;
}

/* The live Fox Hunt screen, laid out like FoxHuntScreen.cpp.
 *
 * TARGET (the MAC), a big SIGNAL readout with bars, the trend arrow, and the
 * channel/hits/best footer. The firmware cannot give a bearing -- one antenna
 * -- so the trend is the only directional information, and it is shown the
 * same way here: an arrow and a word, not a compass.
 */
function renderFoxHunt(panel) {
  const d = hunt;
  const rssi = d.rssi;
  const trendWord = {
    warmer: 'WARMER >>',
    colder: '<< COLDER',
    same: 'HOLDING',
    searching: 'SEARCHING',
    cold: 'SEARCHING',
  }[d.trend] || 'SEARCHING';

  panel.classList.add('foxhunt');
  panel.append(el('div', 'fox-live', d.started ? 'HUNTING' : 'IDLE'));

  const target = el('div', 'fox-block');
  target.append(el('div', 'fox-label', 'TARGET'));
  target.append(el('div', 'fox-mac', d.targetMac));
  panel.append(target);

  const signal = el('div', 'fox-block');
  signal.append(el('div', 'fox-label', 'SIGNAL'));

  const readout = el('div', 'fox-readout');
  const value = el('span', 'fox-dbm', rssi === null ? '--' : String(rssi));
  if (rssi !== null && d.close) value.classList.add('close');
  readout.append(value);
  if (rssi !== null) readout.append(el('span', 'fox-unit', 'dBm'));

  const bars = el('span', 'fox-bars');
  for (let i = 0; i < 4; i++) {
    const b = el('i', i < d.bars ? 'lit' : '');
    b.style.height = `${(i + 1) * 4}px`;
    bars.append(b);
  }
  readout.append(bars);
  signal.append(readout);
  panel.append(signal);

  panel.append(el('div', `fox-trend trend-${d.trend}`, trendWord));

  const footer = el('div', 'fox-footer');
  footer.append(el('span', 'fox-stat', `ch ${d.channel}`));
  footer.append(el('span', 'fox-stat', `hits ${d.hits}`));
  footer.append(
    el('span', 'fox-stat', d.best === null ? 'best --' : `best ${d.best} dBm`),
  );
  panel.append(footer);

  if (d.close) panel.append(el('div', 'fox-close-note', 'VERY CLOSE'));

  const controls = el('div', 'karma-controls');
  const toggle = el(
    'button',
    d.started ? 'karma-btn stop' : 'karma-btn',
    d.started ? 'Stop' : 'Start',
  );
  toggle.type = 'button';
  click(toggle, () => {
    d.start();
    render();
  });
  controls.append(toggle);
  panel.append(controls);

  const note = el('div', 'fox-note');
  note.append(
    el('div', 'fox-note-line', 'Simulated walk toward the target.'),
  );
  note.append(
    el('div', 'fox-note-line dim', 'No radio. MAC is RFC 7042 documentation.'),
  );
  panel.append(note);

  const back = el('div', 'feature-back', '\u25c0 Back');
  click(back, () => goBack());
  panel.append(back);
  return panel;
}

/* ── render ──────────────────────────────────────────────────────── */

function render() {
  layer.replaceChildren();
  updateBootControls();
  if (state.view === 'boot') {
    layer.append(BOOT_STEPS[state.bootStep].render());
    return;
  }
  layer.append(renderStatusBar());
  const body = el('div', 'body');
  if (state.view === 'menu') body.append(renderMenu());
  else if (state.view === 'list') body.append(renderList());
  else body.append(renderFeature());
  layer.append(body);

  const label =
    state.view === 'menu'
      ? `Main menu, ${MAIN_MENU[state.selected].label} selected`
      : state.view === 'list'
        ? `${state.title} menu, ${state.items[state.selected] || 'no item'} selected`
        : `${state.title} feature screen`;
  announce(label);
}

/* ── boot sequence ───────────────────────────────────────────────── */

let bootTimer = null;
state.bootManual = false;

function updateBootControls() {
  const mode = document.getElementById('btn-boot-mode');
  const previous = document.getElementById('btn-boot-prev');
  const next = document.getElementById('btn-boot-next');
  const label = document.getElementById('boot-step-label');
  if (!mode || !previous || !next || !label) return;
  const inBoot = state.view === 'boot';
  mode.setAttribute('aria-pressed', String(state.bootManual));
  mode.textContent = state.bootManual ? 'Automatic boot' : 'Manual boot steps';
  previous.disabled = !inBoot || !state.bootManual || state.bootStep === 0;
  next.disabled = !inBoot || !state.bootManual;
  if (!inBoot) {
    label.textContent = 'Boot complete';
    return;
  }
  const name = state.bootStep < 20
    ? `Loading frame ${state.bootStep + 1}/20`
    : state.bootStep === 20 ? 'Logo' : 'Recent updates';
  label.textContent = `${name} · step ${state.bootStep + 1}/${BOOT_STEPS.length}`;
  next.textContent = state.bootStep === BOOT_STEPS.length - 1 ? 'Finish ▶' : 'Next ▶';
}

function startBoot() {
  clearTimeout(bootTimer);
  stopDatabaseTimers();
  state.history = [];
  state.feature = null;
  state.view = 'boot';
  state.bootStep = 0;
  render();
  if (state.bootManual) return;
  const advance = () => {
    if (state.bootStep >= BOOT_STEPS.length - 1) {
      openMenu();
      return;
    }
    state.bootStep += 1;
    render();
    bootTimer = setTimeout(advance, BOOT_STEPS[state.bootStep].ms);
  };
  bootTimer = setTimeout(advance, BOOT_STEPS[0].ms);
}

function stepBoot(delta) {
  if (!state.bootManual || state.view !== 'boot') return;
  clearTimeout(bootTimer);
  const nextStep = state.bootStep + delta;
  if (nextStep < 0) return;
  if (nextStep >= BOOT_STEPS.length) {
    openMenu();
    return;
  }
  state.bootStep = nextStep;
  render();
}

/* ── input ───────────────────────────────────────────────────────── */

function moveSelection(delta) {
  if (state.view === 'menu') {
    const n = MAIN_MENU.length;
    state.selected = (state.selected + delta + n) % n;
  } else if (state.view === 'list') {
    const n = state.items.length;
    state.selected = (state.selected + delta + n) % n;
  } else {
    return;
  }
  render();
}

function activate() {
  if (state.view === 'menu') return openMainItem(MAIN_MENU[state.selected].label);
  if (state.view === 'list') return activateListItem(state.items[state.selected]);
  if (state.view === 'feature') return goBack();
}

function nextPage() {
  if (state.view !== 'list' || !state.pages) return;
  state.page = (state.page + 1) % state.pages.length;
  state.items = state.pages[state.page];
  state.selected = 0;
  render();
}

document.addEventListener('keydown', (event) => {
  const key = event.key;
  if (state.view === 'boot') return;
  if (key === 'ArrowUp' || key === 'ArrowLeft') {
    moveSelection(-1);
    event.preventDefault();
  } else if (key === 'ArrowDown' || key === 'ArrowRight') {
    moveSelection(1);
    event.preventDefault();
  } else if (key === 'Enter' || key === ' ') {
    activate();
    event.preventDefault();
  } else if (key === 'Escape' || key === 'Backspace') {
    goBack();
    event.preventDefault();
  } else if (key === 'PageDown' || key === 'Tab') {
    nextPage();
    event.preventDefault();
  }
});

/* ── controls ────────────────────────────────────────────────────── */

document.getElementById('btn-reboot').addEventListener('click', () => startBoot());
document.getElementById('btn-boot-mode').addEventListener('click', () => {
  state.bootManual = !state.bootManual;
  startBoot();
});
document.getElementById('btn-boot-prev').addEventListener('click', () => stepBoot(-1));
document.getElementById('btn-boot-next').addEventListener('click', () => stepBoot(1));

const themeButton = document.getElementById('btn-theme');
if (document.body?.classList && themeButton) {
  document.body.classList.add('dedsec-theme');
  themeButton.addEventListener('click', () => {
    const enabled = document.body.classList.toggle('dedsec-theme');
    themeButton.textContent = enabled ? 'Switch to stock palette' : 'Switch to DedSec palette';
    themeButton.setAttribute('aria-pressed', String(enabled));
  });
}
document.getElementById('btn-menu').addEventListener('click', openMenu);
document.getElementById('btn-back').addEventListener('click', goBack);
document.getElementById('btn-next').addEventListener('click', nextPage);
document.getElementById('key-up').addEventListener('click', () => moveSelection(-1));
document.getElementById('key-down').addEventListener('click', () => moveSelection(1));
document.getElementById('key-select').addEventListener('click', activate);

document.getElementById('chk-status').addEventListener('change', (event) => {
  state.showStatus = event.target.checked;
  render();
});

/* Clicking the screen behaves like the device's touch panel. */
screen.addEventListener('click', () => {
  if (state.view === 'boot') return;
  activate();
});

startBoot();
