// SpectraSurvey.ino — a separate, minimal serial Wi-Fi survey sketch.
//
// Deliberately NOT part of the main ESP32-DIV firmware:
//   * the main firmware owns the display, touchscreen, SD card and radio
//     modes; a diagnostic sketch that shares them is hard to verify;
//   * this sketch prints plain text over serial and touches no other
//     peripheral, so it can be flashed to check the radio and board in
//     isolation.
//
// It is idle on boot and does not transmit: it only performs passive
// scans when the operator types "start". "stop" ends the survey, "status"
// prints counters. All timing decisions live in SurveyScheduler.h, which
// is host-tested under tests/.
//
// STATUS: host-tested logic, NOT built with the ESP32 toolchain and NOT
// tested on a device. See tools/SpectraSurvey/README.md.

#include <WiFi.h>

#include "SurveyScheduler.h"

namespace {

SurveyScheduler g_scheduler;
unsigned long g_lastPrintMs = 0;
constexpr unsigned long kPrintIntervalMs = 2000;

const char* phaseName(SurveyPhase phase) {
  switch (phase) {
    case SurveyPhase::Idle:
      return "idle";
    case SurveyPhase::Scanning:
      return "scanning";
    case SurveyPhase::Reporting:
      return "reporting";
  }
  return "unknown";
}

void printBanner() {
  Serial.println();
  Serial.println(F("[spectra-survey] serial Wi-Fi survey"));
  Serial.println(F("idle: no scan until 'start' is received"));
  Serial.println(F("commands: start | stop | status | interval <ms> | help"));
  Serial.println();
}

void printHelp() {
  Serial.println(F("start             begin surveying (passive scans)"));
  Serial.println(F("stop              stop surveying"));
  Serial.println(F("status            print phase, counters and channel histogram"));
  Serial.println(F("interval <ms>     scan interval, minimum 50 ms"));
  Serial.println(F("help              this text"));
}

void printStatus() {
  const SurveyCounters& c = g_scheduler.counters();
  Serial.printf("[spectra-survey] phase=%s scans=%lu frames=%lu reports=%lu\n",
                phaseName(g_scheduler.phase()), (unsigned long)c.scans,
                (unsigned long)c.frames, (unsigned long)c.reports);

  const SurveyChannelStats& ch = g_scheduler.channels();
  Serial.print(F("[spectra-survey] channels:"));
  for (int i = 0; i < SURVEY_CHANNELS; i++) {
    if (ch.frames[i] == 0) continue;
    Serial.printf(" ch%d=%lu", i + 1, (unsigned long)ch.frames[i]);
  }
  Serial.println();
}

void runScan() {
  // Passive scan: no probe requests are transmitted.
  const int found = WiFi.scanNetworks(false, true);
  if (found < 0) {
    Serial.printf("[spectra-survey] scan failed: %d\n", found);
    return;
  }
  for (int i = 0; i < found; i++) {
    // Count the AP's primary channel as an observation on that channel.
    g_scheduler.noteFrame(WiFi.channel(i));
  }
  WiFi.scanDelete();
  g_scheduler.noteScanDone(millis());
}

void handleCommand(const String& lineIn) {
  String line = lineIn;
  line.trim();
  if (line.isEmpty()) return;

  if (line.equalsIgnoreCase("start")) {
    if (g_scheduler.start(millis())) {
      Serial.println(F("[spectra-survey] survey started"));
    } else {
      Serial.println(F("[spectra-survey] already running"));
    }
    return;
  }
  if (line.equalsIgnoreCase("stop")) {
    g_scheduler.stop(millis());
    Serial.println(F("[spectra-survey] survey stopped"));
    return;
  }
  if (line.equalsIgnoreCase("status")) {
    printStatus();
    return;
  }
  if (line.equalsIgnoreCase("help")) {
    printHelp();
    return;
  }
  if (line.startsWith("interval ")) {
    const long ms = line.substring(9).toInt();
    if (ms >= 50) {
      g_scheduler.setScanIntervalMs((uint32_t)ms);
      Serial.printf("[spectra-survey] scan interval %ld ms\n", ms);
    } else {
      Serial.println(F("[spectra-survey] interval must be >= 50 ms"));
    }
    return;
  }
  Serial.printf("[spectra-survey] unknown command: %s\n", line.c_str());
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  g_scheduler.begin(millis());
  g_scheduler.setScanIntervalMs(2000);
  g_scheduler.setReportIntervalMs(10000);

  printBanner();
}

void loop() {
  const uint32_t now = (uint32_t)millis();

  if (Serial.available()) {
    handleCommand(Serial.readStringUntil('\n'));
  }

  if (g_scheduler.shouldAutoStop(now)) {
    g_scheduler.stop(now);
    Serial.println(F("[spectra-survey] run limit reached, stopped"));
  }

  if (g_scheduler.pollScan(now)) {
    runScan();
  }

  if (g_scheduler.pollReport(now)) {
    printStatus();
    g_scheduler.noteReportDone();
  }

  // Heartbeat so the operator can see the sketch is alive while idle.
  if (now - g_lastPrintMs >= kPrintIntervalMs) {
    g_lastPrintMs = now;
    if (g_scheduler.active()) {
      Serial.printf("[spectra-survey] alive, phase=%s\n",
                    phaseName(g_scheduler.phase()));
    }
  }

  delay(10);
}
