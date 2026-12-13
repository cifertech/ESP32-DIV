/* Live Fox Hunt screen — a running simulation of ESP32-DIV/FoxHuntScreen.cpp.
 *
 * The firmware locks onto one MAC, hops channels, and shows how strong that
 * target is plus whether the operator is walking toward it or away. Fox Hunt
 * is the one screen where the number *is* the feature, so a static "not
 * simulated" placeholder hides the whole point of it.
 *
 * What this is: a scripted walk toward a transmitter. RSSI rises, wobbles a
 * little, and the trend arrow follows the firmware's own rule (a 3 dB change
 * is a real move; less than that is noise). The bars and the "VERY CLOSE"
 * line come from the same thresholds as FoxHunt.h.
 *
 * What this is not: a measurement. Nothing is received, no radio exists here,
 * and the MAC is a documentation address (RFC 7042 uses 00:00:5E:00:53:xx).
 * The walk is deterministic so a reload tells the same story.
 */

/**
 * A MAC that cannot belong to real hardware. RFC 7042 reserves
 * 00:00:5E:00:53:00/48 for documentation and examples.
 */
export const TARGET_MAC = "00:00:5E:00:53:AA";

/** Mirrors foxhunt::kTrendHysteresisDb in ESP32-DIV/FoxHunt.h. */
export const TREND_HYSTERESIS_DB = 3;

/** Mirrors foxhunt::rssiBars. Kept as one function so the preview and the
 * tests cannot disagree about where a bar changes. */
export function rssiBars(rssi) {
  if (rssi === 0) return 0;
  if (rssi <= -90) return 0;
  if (rssi <= -80) return 1;
  if (rssi <= -70) return 2;
  if (rssi <= -60) return 3;
  return 4;
}

/** Mirrors foxhunt::isClose. */
export function isClose(rssi) {
  return rssi >= -55;
}

/** Mirrors foxhunt::trendFrom, including the "nothing seen yet" case. */
export function trendFrom(previous, current) {
  if (previous === 0 || current === 0) return "cold";
  const diff = current - previous;
  if (diff >= TREND_HYSTERESIS_DB) return "warmer";
  if (diff <= -TREND_HYSTERESIS_DB) return "colder";
  return "same";
}

/* The walk: starts far away, ends close. Hand-written rather than random so
 * the trend is always legible and the story always finishes. Values in dBm. */
const WALK = [
  -88, -84, -80, -81, -75, -70, -71, -66, -61, -63,
  -58, -55, -56, -50, -46, -47, -42, -38, -35, -31,
];

/** Channels the firmware hops while hunting (2.4 GHz 1..13). */
const HUNT_CHANNELS = 13;

export function createFoxHunt() {
  let started = false;
  let step = 0;
  let channel = 1;
  let best = -127;
  let hits = 0;
  let previous = 0;

  /** Current reading, or null when nothing has been heard yet. */
  function rssi() {
    if (!started || step === 0) return null;
    return WALK[Math.min(step - 1, WALK.length - 1)];
  }

  function advance() {
    step++;
    const value = WALK[Math.min(step - 1, WALK.length - 1)];

    // A frame from the target was heard, so the hit counter moves.
    hits += 1;
    if (value > best) best = value;

    // The firmware hops every 250 ms while hunting.
    channel = channel >= HUNT_CHANNELS ? 1 : channel + 1;

    const trend = trendFrom(previous === 0 ? 0 : previous, value);
    previous = value;
    return trend;
  }

  return {
    get started() {
      return started;
    },
    get targetMac() {
      return TARGET_MAC;
    },
    get rssi() {
      return rssi();
    },
    get bars() {
      const r = rssi();
      return r === null ? 0 : rssiBars(r);
    },
    get best() {
      return best === -127 ? null : best;
    },
    get hits() {
      return hits;
    },
    get channel() {
      return channel;
    },
    get trend() {
      const r = rssi();
      if (r === null) return "searching";
      // Compare with the previous reading, which is what the screen shows.
      const prevIndex = step - 2;
      if (prevIndex < 0) return "same";
      return trendFrom(WALK[prevIndex], r);
    },
    get close() {
      const r = rssi();
      return r !== null && isClose(r);
    },
    get done() {
      return started && step >= WALK.length;
    },
    /** One screen refresh. Returns the trend so the caller can log it. */
    step() {
      if (!started) return "cold";
      if (step >= WALK.length) return this.trend;
      return advance();
    },
    start() {
      if (started) {
        started = false;
        step = 0;
        channel = 1;
        best = -127;
        hits = 0;
        previous = 0;
        return;
      }
      started = true;
      step = 0;
      channel = 1;
      best = -127;
      hits = 0;
      previous = 0;
      advance(); // first reading arrives immediately
    },
    reset() {
      started = false;
      step = 0;
      channel = 1;
      best = -127;
      hits = 0;
      previous = 0;
    },
  };
}
