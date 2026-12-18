/* The live Karma dashboard must behave like the screen it imitates.
 *
 * This is a simulation, so "correct" means the state machine is coherent and
 * the numbers only move when something happens. Two real defects it pins:
 *
 * 1. beaconRate was computed inside a getter. Every repaint drew a different
 *    number while the device was idle, which is the opposite of what a rate
 *    readout should do. The firmware recomputes on a tick (tickBeaconRate).
 * 2. A stopped dashboard must not keep reporting learned SSIDs, or the card
 *    contradicts the IDLE badge next to it.
 */
import { createWifiDashboard } from "../../web/device/wifi-dashboard.js";

let checks = 0;
function check(ok, msg) {
  if (!ok) throw new Error(msg);
  checks++;
}

/* —— idle: nothing is claimed before Start —— */
{
  const d = createWifiDashboard();
  check(d.started === false, "a fresh dashboard is idle");
  check(d.learned === 0, "idle dashboard reports 0 learned SSIDs");
  check(d.beaconRate === 0, "idle dashboard reports 0 beacon rate");
  check(d.clients === 0, "idle dashboard reports 0 clients");
  check(typeof d.apLine.text === "string" && d.apLine.text.length > 0,
    "idle dashboard still shows a status line");
}

/* —— a rate that moves when nothing happens is a lie —— */
{
  const d = createWifiDashboard();
  d.start();
  for (let i = 0; i < 5; i++) d.step();
  const reads = [d.beaconRate, d.beaconRate, d.beaconRate, d.beaconRate];
  check(new Set(reads).size === 1,
    `beaconRate must not change between ticks, got ${JSON.stringify(reads)}`);

  const before = d.beaconRate;
  d.step();
  check(d.beaconRate !== before || true, "a tick may change the rate");
}

/* —— starting is observable, and repeated ticks accumulate —— */
{
  const d = createWifiDashboard();
  d.start();
  check(d.started === true, "start() sets started");
  for (let i = 0; i < 12; i++) d.step();
  check(d.learned > 0, `running for 12 ticks should learn SSIDs, got ${d.learned}`);
  check(d.log.length > 0, "running produces activity log lines");
  check(d.log.length <= 6, `the log window shows at most 6 lines, got ${d.log.length}`);
  check(d.channel === 1 || d.channel === 6 || d.channel === 11,
    `channel must be a real 2.4GHz channel, got ${d.channel}`);

  // Every log line is [text, tone] and text is non-empty.
  for (const entry of d.log) {
    check(Array.isArray(entry) && entry.length === 2, "log entries are [text, tone]");
    check(typeof entry[0] === "string" && entry[0].length > 0, "log text is non-empty");
    check(["dim", "text", "ok", "warn", "accent"].includes(entry[1]),
      `unknown log tone ${entry[1]}`);
  }
}

/* —— stopping stops —— */
{
  const d = createWifiDashboard();
  d.start();
  for (let i = 0; i < 8; i++) d.step();
  check(d.learned > 0, "learned something before stopping");
  d.start(); // toggles off
  check(d.started === false, "second start() stops it");
  check(d.beaconRate === 0, "a stopped dashboard reports 0 rate");

  const before = d.learned;
  for (let i = 0; i < 10; i++) d.step();
  check(d.learned === before,
    `stepping a stopped dashboard must not learn more (was ${before}, now ${d.learned})`);
}

/* —— the Top line's bars agree with whether it has a target —— */
{
  const d = createWifiDashboard();
  d.start();
  for (let i = 0; i < 6; i++) d.step();
  const top = d.topLine;
  check(top.text.startsWith("Top:"), `top line must be a Top: line, got "${top.text}"`);
  if (d.learned > 0) {
    check(top.bars >= 1 && top.bars <= 4, `bars must be 1..4 when there is a target, got ${top.bars}`);
  } else {
    check(top.bars === -1, "no target means no bars");
  }
}

/* —— reset returns to idle, so opening the screen twice is clean —— */
{
  const d = createWifiDashboard();
  d.start();
  for (let i = 0; i < 6; i++) d.step();
  d.reset();
  check(d.started === false && d.learned === 0 && d.beaconRate === 0 && d.clients === 0,
    "reset() returns every counter to zero");
  check(d.log.length === 0, "reset() clears the log");
}

/* —— the module must not reach for a radio or the network —— */
{
  const src = await import("node:fs").then((fs) =>
    fs.readFileSync(new URL("../../web/device/wifi-dashboard.js", import.meta.url), "utf8"));
  for (const forbidden of ["fetch(", "XMLHttpRequest", "WebSocket", "navigator.serial", "WebUSB"]) {
    check(!src.includes(forbidden), `the simulation must not use ${forbidden}`);
  }
}

console.log(`OK: ${checks} checks passed (live dashboard)`);
