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
  SUBMENUS,
  PREVIEW_STATUS,
} from './menu-data.js';

const BOOT_STEPS = [
  { ms: 700, render: bootLoading },
  { ms: 900, render: bootLogo },
  { ms: 500, render: bootVersion },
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
  showStatus: true,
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

function renderStatusBar() {
  const bar = el('div', 'statusbar');
  if (!state.showStatus) return bar;

  const batt = el('div', 'batt');
  const shell = el('div', 'batt-shell');
  if (PREVIEW_STATUS.battery === null) {
    batt.append(shell, el('span', 'batt-na', 'N/A'));
  } else {
    const fill = el('div', 'batt-fill');
    fill.style.width = `${Math.max(0, Math.min(100, PREVIEW_STATUS.battery))}%`;
    batt.append(shell, document.createTextNode(`${PREVIEW_STATUS.battery}%`));
    shell.append(fill);
  }
  bar.append(batt);

  if (PREVIEW_STATUS.wifiDevices > 0) {
    bar.append(el('span', 'metric', `W${PREVIEW_STATUS.wifiDevices}`));
  }
  if (PREVIEW_STATUS.bleDevices > 0) {
    bar.append(el('span', 'metric', `B${PREVIEW_STATUS.bleDevices}`));
  }
  bar.append(el('span', 'spacer'));
  bar.append(el('span', 'temp', `${PREVIEW_STATUS.tempC}\u00b0C`));
  return bar;
}

/* ── boot ────────────────────────────────────────────────────────── */

function bootLoading() {
  const wrap = el('div', 'boot-layer');
  wrap.append(el('div', 'boot-ring'));
  return wrap;
}

function bootLogo() {
  const wrap = el('div', 'boot-layer');
  const logo = el('div', 'boot-glow', '\u25c8');
  wrap.append(logo, el('div', 'boot-title', 'ESP32-DIV'));
  return wrap;
}

function bootVersion() {
  const wrap = el('div', 'boot-layer');
  wrap.append(
    el('div', 'boot-glow', '\u25c8'),
    el('div', 'boot-title', 'ESP32-DIV'),
    el('div', 'boot-sub', 'by CiferTech'),
    el('div', 'boot-ver', 'preview \u00b7 not firmware'),
  );
  return wrap;
}

/* ── main menu ───────────────────────────────────────────────────── */

function openMenu() {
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

function goBack() {
  if (state.view === 'feature') return openMainItem(state.title);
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
  state.view = 'feature';
  state.title = name;
  state.feature = name;
  state.selected = 0;
  state.items = [];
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
  if (item === 'Touch Calibrate') {
    return openFeature(item);
  }
  openFeature(item);
}

/* ── feature screen (static, clearly labelled) ───────────────────── */

function renderFeature() {
  const wrap = document.createDocumentFragment();
  wrap.append(el('div', 'list-header', state.title));

  const panel = el('div', 'feature-panels');
  panel.append(el('div', 'feature-title', state.title));

  if (state.feature === 'Touch Calibrate') {
    panel.append(
      el('div', 'feature-line', 'Touch the four targets.'),
      el('div', 'feature-line dim', 'Preview only \u2014 nothing is saved.'),
      el('div', 'feature-line warn', 'Calibration validates 12-bit ranges'),
      el('div', 'feature-line warn', 'and requires fresh presses.'),
    );
  } else {
    panel.append(
      el('div', 'feature-line', 'Feature screen not simulated.'),
      el('div', 'feature-line dim', ''),
      el('div', 'feature-line dim', 'The preview recreates the boot'),
      el('div', 'feature-line dim', 'animation and menu layout only.'),
      el('div', 'feature-line dim', 'It does not run firmware.'),
    );
  }

  const back = el('div', 'feature-back', '\u25c0 Back');
  click(back, () => goBack());
  panel.append(back);
  wrap.append(panel);
  return wrap;
}

/* ── render ──────────────────────────────────────────────────────── */

function render() {
  layer.replaceChildren();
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

function startBoot() {
  state.view = 'boot';
  state.bootStep = 0;
  render();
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

document.getElementById('btn-reboot').addEventListener('click', () => {
  clearTimeout(bootTimer);
  startBoot();
});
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
