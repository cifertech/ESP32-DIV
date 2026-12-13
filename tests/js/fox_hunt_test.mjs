/* The live Fox Hunt screen must behave like the firmware screen it imitates.
 *
 * This is a simulation, so "correct" means the display logic matches
 * ESP32-DIV/FoxHunt.h exactly and the story is coherent. The defects these
 * checks exist to catch:
 *
 * 1. Claiming a signal before Start. An idle Fox Hunt showing -31 dBm would
 *    say the transmitter is right there when nothing has been scanned.
 * 2. Trend flicker. Without hysteresis every 1 dB wobble flips the arrow,
 *    which reads as noise rather than as a direction.
 * 3. The threshold drift risk: the preview has its own copy of rssiBars and
 *    isClose, so they are compared against the firmware's constants here.
 */
import {
  createFoxHunt,
  rssiBars,
  isClose,
  trendFrom,
  TARGET_MAC,
  TREND_HYSTERESIS_DB,
} from "../../web/device/fox-hunt.js";

let checks = 0;
function check(ok, msg) {
  if (!ok) throw new Error(msg);
  checks++;
}

/* —— idle: nothing is claimed before Start —— */
{
  const hunt = createFoxHunt();
  check(hunt.started === false, "not started at construction");
  check(hunt.rssi === null, "no reading before Start");
  check(hunt.bars === 0, "no bars before Start");
  check(hunt.best === null, "no best reading before Start");
  check(hunt.hits === 0, "no hits before Start");
  check(hunt.trend === "searching", "trend is 'searching', not a direction");
  check(hunt.close === false, "must not claim the target is close");
}

/* —— the target MAC must not be a real address —— */
{
  check(
    TARGET_MAC.startsWith("00:00:5E:00:53:"),
    "target uses the RFC 7042 documentation prefix",
  );
  check(/^([0-9A-F]{2}:){5}[0-9A-F]{2}$/.test(TARGET_MAC), "MAC is well formed");
}

/* —— starting produces a reading immediately —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  check(hunt.started === true, "started after start()");
  check(hunt.rssi !== null, "first reading arrives at once");
  check(hunt.hits === 1, "the first frame counts as a hit");
  check(hunt.channel === 2, "channel hops on the first read");
  check(hunt.best === hunt.rssi, "best starts at the first reading");
}

/* —— the walk gets stronger overall —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  const readings = [hunt.rssi];
  for (let i = 0; i < 40; i++) {
    hunt.step();
    if (hunt.rssi !== null) readings.push(hunt.rssi);
  }
  check(
    readings[readings.length - 1] > readings[0],
    "walk ends stronger than it starts",
  );
  check(hunt.best >= readings[0], "best is at least the first reading");
  check(
    hunt.best === Math.max(...readings.filter((r) => r !== null)),
    "best tracks the strongest reading",
  );
}

/* —— trend uses the firmware's hysteresis, not raw difference —— */
{
  check(trendFrom(-70, -50) === "warmer", "20 dB rise is warmer");
  check(trendFrom(-50, -70) === "colder", "20 dB fall is colder");
  check(trendFrom(-70, -71) === "same", "1 dB wobble is not a move");
  check(trendFrom(-70, -68) === "same", "2 dB wobble is not a move");
  check(trendFrom(-70, -67) === "warmer", "exactly 3 dB is a move");
  check(trendFrom(0, -50) === "cold", "no previous reading is 'cold'");
  check(TREND_HYSTERESIS_DB === 3, "hysteresis matches FoxHunt.h");
}

/* —— the walk must not flicker between warmer and colder —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  let flips = 0;
  let last = hunt.trend;
  for (let i = 0; i < 60; i++) {
    hunt.step();
    const now = hunt.trend;
    if (now !== last && now !== "same") flips++;
    if (now === "same") flips = flips; // holding is not a flip
    last = now;
  }
  // A monotonic walk may still wobble a couple of times, but it must not
  // alternate every tick.
  check(flips < 12, `trend flipped ${flips} times; the walk should be legible`);
}

/* —— bars and thresholds match the firmware —— */
{
  check(rssiBars(-30) === 4, "-30 dBm is full scale");
  check(rssiBars(-65) === 3, "-65 dBm is 3 bars");
  check(rssiBars(-75) === 2, "-75 dBm is 2 bars");
  check(rssiBars(-85) === 1, "-85 dBm is 1 bar");
  check(rssiBars(-95) === 0, "-95 dBm is no bars");
  check(rssiBars(0) === 0, "no reading is no bars");
  for (let r = -100; r <= 0; r++) {
    check(rssiBars(r) >= 0 && rssiBars(r) <= 4, `bars in range for ${r}`);
  }
  check(isClose(-55) === true, "-55 dBm counts as close");
  check(isClose(-56) === false, "-56 dBm does not");
}

/* —— bars are monotonic in signal strength —— */
{
  let previous = -1;
  for (let r = -95; r <= -30; r++) {
    const bars = rssiBars(r);
    check(bars >= previous, `bars must not fall as signal rises (${r})`);
    previous = bars;
  }
}

/* —— stopping clears everything —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  for (let i = 0; i < 5; i++) hunt.step();
  check(hunt.rssi !== null, "readings before stop");
  hunt.start(); // second call stops
  check(hunt.started === false, "stopped");
  check(hunt.rssi === null, "no reading after stop");
  check(hunt.hits === 0, "hits cleared after stop");
  check(hunt.best === null, "best cleared after stop");
  check(hunt.trend === "searching", "trend back to searching");
}

/* —— reset returns to the initial state —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  for (let i = 0; i < 7; i++) hunt.step();
  hunt.reset();
  check(hunt.started === false, "reset stops the hunt");
  check(hunt.rssi === null, "reset clears the reading");
  check(hunt.channel === 1, "reset returns to channel 1");
}

/* —— the walk is deterministic —— */
{
  const a = createFoxHunt();
  const b = createFoxHunt();
  a.start();
  b.start();
  const seriesA = [];
  const seriesB = [];
  for (let i = 0; i < 20; i++) {
    a.step();
    b.step();
    seriesA.push(a.rssi);
    seriesB.push(b.rssi);
  }
  check(
    JSON.stringify(seriesA) === JSON.stringify(seriesB),
    "two hunts produce the same walk",
  );
}

/* —— the walk terminates rather than looping forever —— */
{
  const hunt = createFoxHunt();
  hunt.start();
  for (let i = 0; i < 200; i++) hunt.step();
  check(hunt.done === true, "walk reports done");
  check(hunt.rssi !== null, "final reading still shown");
  check(hunt.close === true, "the walk ends close to the target");
}

console.log(`OK: ${checks} checks passed (fox hunt)`);
