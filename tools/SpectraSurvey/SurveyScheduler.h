#pragma once
// SurveyScheduler.h — pure scheduling logic for the SpectraSurvey sketch.
//
// Kept free of Arduino dependencies so tests/test_survey_scheduler.cpp can
// compile and verify it on the host with a fake clock. The sketch calls
// begin()/pow()/noteFrame() and the scheduler decides when to sample, when
// to aggregate, and when to print a summary.

#include <stdint.h>

// Phases reported to the sketch (and printed to serial).
enum class SurveyPhase : uint8_t {
  Idle = 0,       // between requests; waiting for the operator command
  Scanning = 1,   // a scan is in progress
  Reporting = 2,  // summary being emitted
};

struct SurveyCounters {
  uint32_t scans = 0;
  uint32_t frames = 0;
  uint32_t reports = 0;
};

// Fixed-size per-channel frame histogram. Wi-Fi 2.4 GHz channels 1..14.
static constexpr int SURVEY_CHANNELS = 14;

struct SurveyChannelStats {
  uint32_t frames[SURVEY_CHANNELS];

  void reset() {
    for (int i = 0; i < SURVEY_CHANNELS; i++) frames[i] = 0;
  }

  // Record one observed frame on a channel. Out-of-range channels are
  // counted as "unknown" (index 0) rather than writing out of bounds.
  void note(uint8_t channel) {
    int idx = (channel >= 1 && channel <= SURVEY_CHANNELS) ? channel - 1 : 0;
    if (frames[idx] < 0xFFFFFFFFu) frames[idx]++;
  }
};

class SurveyScheduler {
 public:
  // Idle by default: the sketch must not scan until asked. This mirrors
  // the report's "idle until requested" requirement and keeps the tool
  // from transmitting or capturing passively on boot.
  SurveyScheduler() = default;

  void begin(uint32_t nowMs) {
    nowMs_ = nowMs;
    phase_ = SurveyPhase::Idle;
    active_ = false;
    idleSince_ = nowMs;
    lastScanMs_ = 0;
  }

  // Operator command: start a survey. Returns false if already active.
  bool start(uint32_t nowMs) {
    if (active_) return false;
    active_ = true;
    phase_ = SurveyPhase::Scanning;
    startedMs_ = nowMs;
    lastScanMs_ = nowMs - scanIntervalMs_;  // scan immediately
    counters_ = SurveyCounters{};
    channels_.reset();
    return true;
  }

  // Operator command: stop the survey. Idempotent.
  void stop(uint32_t nowMs) {
    (void)nowMs;
    active_ = false;
    phase_ = SurveyPhase::Idle;
  }

  // True when the scheduler wants a scan this poll. Must be called in a
  // tight loop; it is non-blocking and never sleeps.
  bool pollScan(uint32_t nowMs) {
    if (!active_) return false;
    if (nowMs - lastScanMs_ < scanIntervalMs_) return false;
    lastScanMs_ = nowMs;
    counters_.scans++;
    return true;
  }

  // Called by the sketch after a scan completes.
  void noteScanDone(uint32_t nowMs) {
    (void)nowMs;
    if (!active_) return;
    phase_ = SurveyPhase::Scanning;
  }

  // Called for every observed frame (from a promiscuous callback). Safe to
  // call when idle: frames are ignored.
  void noteFrame(uint8_t channel) {
    if (!active_) return;
    counters_.frames++;
    channels_.note(channel);
  }

  // True every reportIntervalMs_ while active; emits a summary.
  bool pollReport(uint32_t nowMs) {
    if (!active_) return false;
    if (nowMs - lastReportMs_ < reportIntervalMs_) return false;
    lastReportMs_ = nowMs;
    counters_.reports++;
    phase_ = SurveyPhase::Reporting;
    return true;
  }

  // After the summary is printed, return to scanning.
  void noteReportDone() {
    if (active_) phase_ = SurveyPhase::Scanning;
  }

  // Auto-stop after runLimitMs_ so an unattended survey cannot run forever.
  bool shouldAutoStop(uint32_t nowMs) const {
    return active_ && runLimitMs_ != 0 && (nowMs - startedMs_) >= runLimitMs_;
  }

  bool active() const { return active_; }
  SurveyPhase phase() const { return phase_; }
  const SurveyCounters& counters() const { return counters_; }
  const SurveyChannelStats& channels() const { return channels_; }

  void setScanIntervalMs(uint32_t ms) { scanIntervalMs_ = (ms < 50) ? 50 : ms; }
  void setReportIntervalMs(uint32_t ms) {
    reportIntervalMs_ = (ms < 1000) ? 1000 : ms;
  }
  void setRunLimitMs(uint32_t ms) { runLimitMs_ = ms; }

 private:
  bool active_ = false;
  SurveyPhase phase_ = SurveyPhase::Idle;
  uint32_t nowMs_ = 0;
  uint32_t startedMs_ = 0;
  uint32_t idleSince_ = 0;
  uint32_t lastScanMs_ = 0;
  uint32_t lastReportMs_ = 0;
  uint32_t scanIntervalMs_ = 1000;
  uint32_t reportIntervalMs_ = 10000;
  uint32_t runLimitMs_ = 0;  // 0 = no limit
  SurveyCounters counters_{};
  SurveyChannelStats channels_{};
};
