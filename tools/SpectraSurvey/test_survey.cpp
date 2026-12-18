// Host tests for SurveyScheduler.h plus a mock-Arduino compile/run smoke
// test. Run with tools/SpectraSurvey/run_tests.sh (or plain g++ — see that
// script). No ESP32 toolchain needed. This does NOT validate radio
// behaviour on a device.

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "SurveyScheduler.h"

// Mock Arduino API must be included before the sketch is #included below.
#include "arduino_mock/Arduino.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    ++g_checks;                                                           \
    if (!(cond)) {                                                        \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
      ++g_failures;                                                       \
    }                                                                     \
  } while (0)

#define CHECK_EQ(a, b)                                                    \
  do {                                                                    \
    ++g_checks;                                                           \
    const long long _va = (long long)(a);                                 \
    const long long _vb = (long long)(b);                                 \
    if (_va != _vb) {                                                     \
      std::printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__,      \
                  __LINE__, #a, #b, _va, _vb);                            \
      ++g_failures;                                                       \
    }                                                                     \
  } while (0)

// ── Mock Arduino/WiFi implementation ────────────────────────────────────
MockWiFi WiFi;
MockSerial Serial;

static uint32_t g_millis = 0;
uint32_t millis() { return g_millis; }
void mockSetMillis(uint32_t v) { g_millis = v; }
void mockAdvanceMillis(uint32_t d) { g_millis += d; }

// ── Scheduler tests ─────────────────────────────────────────────────────

static void testStartsIdle() {
  SurveyScheduler s;
  s.begin(1000);
  CHECK(!s.active());
  CHECK(s.phase() == SurveyPhase::Idle);
  CHECK(!s.pollScan(1000));
  CHECK(!s.pollReport(100000));

  // Frames while idle are ignored: the sketch must not record passively
  // before the operator starts it.
  s.noteFrame(6);
  CHECK_EQ(s.counters().frames, 0);
}

static void testStartScansImmediatelyThenRespectsInterval() {
  SurveyScheduler s;
  s.begin(0);
  s.setScanIntervalMs(1000);
  CHECK(s.start(5000));
  CHECK(s.active());

  // The first poll right after start requests a scan.
  CHECK(s.pollScan(5000));
  CHECK(!s.pollScan(5100));
  CHECK(!s.pollScan(5999));
  CHECK(s.pollScan(6000));

  // Restarting while active is rejected.
  CHECK(!s.start(6001));
}

static void testScanIntervalFloor() {
  SurveyScheduler s;
  s.setScanIntervalMs(1);
  s.begin(0);
  s.start(0);
  CHECK(s.pollScan(0));
  CHECK(!s.pollScan(49));   // clamped to 50 ms minimum
  CHECK(s.pollScan(50));
}

static void testReportsEveryInterval() {
  SurveyScheduler s;
  s.begin(0);
  s.setReportIntervalMs(10000);
  s.start(0);
  CHECK(!s.pollReport(9999));
  CHECK(s.pollReport(10000));
  CHECK(!s.pollReport(10001));
  CHECK(s.pollReport(20000));
  CHECK_EQ(s.counters().reports, 2);
}

static void testStopIsIdempotentAndHaltsEverything() {
  SurveyScheduler s;
  s.begin(0);
  s.start(0);
  s.pollScan(0);
  s.noteFrame(3);
  s.stop(100);

  CHECK(!s.active());
  CHECK(s.phase() == SurveyPhase::Idle);
  CHECK(!s.pollScan(5000));
  s.noteFrame(3);
  CHECK_EQ(s.counters().frames, 1);  // unchanged after stop
  s.stop(6000);
  CHECK(!s.active());
}

static void testFrameCountersAndChannels() {
  SurveyScheduler s;
  s.begin(0);
  s.start(0);
  s.noteFrame(1);
  s.noteFrame(1);
  s.noteFrame(6);
  s.noteFrame(6);
  s.noteFrame(6);
  CHECK_EQ(s.counters().frames, 5);
  CHECK_EQ(s.channels().frames[0], 2);  // channel 1
  CHECK_EQ(s.channels().frames[5], 3);  // channel 6
  CHECK_EQ(s.channels().frames[13], 0);
}

static void testChannelBoundsAreClamped() {
  SurveyScheduler s;
  s.begin(0);
  s.start(0);
  s.noteFrame(0);    // invalid: bucket 0 (unknown)
  s.noteFrame(15);   // invalid: bucket 0
  s.noteFrame(200);  // invalid: bucket 0
  s.noteFrame(14);   // valid last channel
  CHECK_EQ(s.channels().frames[0], 3);
  CHECK_EQ(s.channels().frames[13], 1);
  CHECK_EQ(s.counters().frames, 4);
}

static void testRestartResetsCounters() {
  SurveyScheduler s;
  s.begin(0);
  s.start(0);
  s.noteFrame(4);
  s.pollScan(0);
  s.stop(10);

  s.start(20);
  CHECK_EQ(s.counters().frames, 0);
  CHECK_EQ(s.counters().scans, 0);
  CHECK_EQ(s.channels().frames[3], 0);
}

static void testAutoStopLimit() {
  SurveyScheduler s;
  s.begin(0);
  s.setRunLimitMs(60000);
  s.start(1000);
  CHECK(!s.shouldAutoStop(1000));
  CHECK(!s.shouldAutoStop(60999));
  CHECK(s.shouldAutoStop(61000));

  // No limit configured -> never auto-stops.
  SurveyScheduler t;
  t.begin(0);
  t.start(0);
  t.setRunLimitMs(0);
  CHECK(!t.shouldAutoStop(0xFFFFFFFFu));
}

static void testIntervalSurvivesNearOverflow() {
  // millis() wraps every ~49.7 days; unsigned subtraction handles it.
  SurveyScheduler s;
  s.begin(0xFFFFFF00u);
  s.setScanIntervalMs(1000);
  s.start(0xFFFFFF00u);
  CHECK(s.pollScan(0xFFFFFF00u));
  CHECK(!s.pollScan(0xFFFFFF10u));
  CHECK(s.pollScan(0xFFFFFF00u + 1000));  // wraps past zero
}

static void testReportPhaseTransitions() {
  SurveyScheduler s;
  s.begin(0);
  s.setReportIntervalMs(1000);
  s.start(0);
  CHECK(s.phase() == SurveyPhase::Scanning);
  CHECK(!s.pollReport(999));
  CHECK(s.pollReport(1000));
  CHECK(s.phase() == SurveyPhase::Reporting);
  s.noteReportDone();
  CHECK(s.phase() == SurveyPhase::Scanning);
}

// ── Mock sketch compile/run smoke test ──────────────────────────────────
// SpectraSurvey.ino is #included after the mock headers have provided the
// Arduino API, so a successful build confirms the sketch still compiles
// against the small API surface it uses. The sketch's anonymous-namespace
// helpers are reachable here because this is the same translation unit.
#include "SpectraSurvey.ino"

static int runSketchSmokeTest() {
  const int failures_before = g_failures;

  mockSetMillis(0);
  Serial.out.clear();
  Serial.pending.clear();
  setup();

  CHECK(Serial.out.find("idle") != std::string::npos);
  CHECK(!g_scheduler.active());

  // No scan while idle.
  mockAdvanceMillis(5000);
  loop();
  CHECK_EQ(WiFi.scans, 0);

  // Start -> first loop performs a scan.
  WiFi.channels = {1, 6, 6, 11};
  Serial.pending.push_back("start");
  loop();
  CHECK(g_scheduler.active());
  CHECK_EQ(WiFi.scans, 1);
  CHECK_EQ(g_scheduler.counters().frames, 4);

  // Status command prints counters.
  Serial.out.clear();
  Serial.pending.push_back("status");
  loop();
  CHECK(Serial.out.find("phase=scanning") != std::string::npos);
  CHECK(Serial.out.find("ch6=2") != std::string::npos);

  // Stop command halts scanning.
  Serial.pending.push_back("stop");
  loop();
  CHECK(!g_scheduler.active());

  WiFi.channels.clear();
  Serial.pending.clear();
  return g_failures - failures_before;
}

int main() {
  testStartsIdle();
  testStartScansImmediatelyThenRespectsInterval();
  testScanIntervalFloor();
  testReportsEveryInterval();
  testStopIsIdempotentAndHaltsEverything();
  testFrameCountersAndChannels();
  testChannelBoundsAreClamped();
  testRestartResetsCounters();
  testAutoStopLimit();
  testIntervalSurvivesNearOverflow();
  testReportPhaseTransitions();
  runSketchSmokeTest();

  std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
