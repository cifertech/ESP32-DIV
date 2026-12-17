#pragma once
// config.h — merged from bleconfig.h, wificonfig.h, subconfig.h

/* ───────────── Common includes ───────────── */
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <PCF8574.h>
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include <Wire.h>
#include <EEPROM.h>
#include <Preferences.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <RCSwitch.h>
#include <SD.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_wifi_types.h>
#include <esp_system.h>
#include <esp_event.h>
#include <esp_event_loop.h>
#include <nvs_flash.h>

// Use NimBLE for all BLE functionality, via the BleCompat shim which
// exposes BLEDevice/BLEScan/etc as aliases to NimBLE types.
#include "BleCompat.h"

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"

#include "FftCompat.h"
#include "Eapol.h"
#include "StationTracker.h"
#include "ELECHOUSE_CC1101_SRC_DRV.h"
#include "utils.h"
#include "shared.h"

using namespace std;

/* ───────────── Common externs ───────────── */
extern TFT_eSPI tft;
extern PCF8574 pcf;

/* ───────────── BLE namespaces ───────────── */
namespace BleJammer {
  void blejamSetup();
  void blejamLoop();
  void exit();
}
namespace BleSpoofer {
  void spooferSetup();
  void spooferLoop();
  void exit();
}
namespace SourApple {
  void sourappleSetup();
  void sourappleLoop();
  void exit();
}
namespace AirTagSpoofer {
  void airTagSetup();
  void airTagLoop();
  void exit();
}
namespace AirTagSniffer {
  void airTagSnifferSetup();
  void airTagSnifferLoop();
  void exit();
}
namespace BleSkimmer {
  void bleSkimmerSetup();
  void bleSkimmerLoop();
  void exit();
}
/** Init NimBLE once (releases unused Classic BT RAM first). Safe to call repeatedly. */
bool ensureBleStackReady();

namespace BleScan {
  void bleScanSetup();
  void bleScanLoop();
  void exit();
  // Background BLE scanner: runs periodically in its own task, caching results.
  void startBackgroundScanner();
  // Last known BLE device count from background/foreground scans.
  int  getLastCount();
}

/** One-shot NimBLE bring-up (releases Classic BT RAM first). Safe to call repeatedly. */
bool ensureBleStackReady();
namespace Scanner {
  void scannerSetup();
  void scannerLoop();
  void exit();
}
namespace ProtoKill {
  void prokillSetup();
  void prokillLoop();
  void exit();
}
namespace EsbSniffer {
  void esbSnifferSetup();
  void esbSnifferLoop();
  void exit();
}
namespace EsbReplay {
  void esbReplaySetup();
  void esbReplayLoop();
  void exit();
}
namespace MouseJack {
  void mouseJackSetup();
  void mouseJackLoop();
  void exit();
}
namespace MouseJackInject {
  void mouseJackInjectSetup();
  void mouseJackInjectLoop();
  void exit();
}
namespace BleSniffer {
  void blesnifferSetup();
  void blesnifferLoop();
  void exit();
}

/* ───────────── SubGHz namespaces ───────────── */
namespace replayat {
  void ReplayAttackSetup();
  void ReplayAttackLoop();
}
namespace SavedProfile {
  void saveSetup();
  void saveLoop();
}
namespace subjammer {
  void subjammerSetup();
  void subjammerLoop();
  /* Stops the CC1101 transmit task and returns the radio to idle. Called from
   * the exit paths in ESP32-DIV.ino; defined in subghz.cpp. Without this
   * declaration the sketch does not compile ("'subjammerTeardown' is not a
   * member of 'subjammer'"). */
  void subjammerTeardown();
}
namespace SubBrute {
  void subBruteSetup();
  void subBruteLoop();
}
namespace jammingdetector {
  void Setup();
  void Loop();
  /* Stops the detector and returns the radio to idle. See subjammerTeardown. */
  void Teardown();
}

/* ───────────── WiFi namespaces ───────────── */
namespace PacketMonitor {
  void ptmSetup();
  void ptmLoop();
  void ptmTeardown();
  size_t getPmkidCount();
  const eapol::Pmkid* getPmkidAt(size_t index);
  size_t getStationCount();
  const station_tracker::Table::Entry* getStationAt(size_t index);
}
namespace BeaconSpammer {
  void beaconSpamSetup();
  void beaconSpamLoop();
}
namespace DeauthDetect {
  void deauthdetectSetup();
  void deauthdetectLoop();
}
namespace WifiScan {
  void wifiscanSetup();
  void wifiscanLoop();
  void wifiscanTeardown();
  // Background WiFi scanner: runs when no feature is active, caching results.
  void startBackgroundScanner();
  // Last known WiFi network count from background/foreground scans.
  int  getLastCount();
  bool wifiCacheValidForReuse();
  int  staWifiScanSync();
  bool loadApListFromWifiCache(wifi_ap_record_t** ap_list, int* network_count,
                               int (*compare_ap)(const void*, const void*));
}
namespace CaptivePortal {
  void cportalSetup();
  void cportalLoop();
}
namespace Deauther {
  void deautherSetup();
  void deautherLoop();
  void deautherTeardown();
}
namespace ProbeRequestFlood {
  void probeRequestFloodSetup();
  void probeRequestFloodLoop();
}
namespace HiddenSsidReveal {
  void hiddenSsidSetup();
  void hiddenSsidLoop();
}
namespace WpsScanner {
  void wpsScannerSetup();
  void wpsScannerLoop();
}
namespace ArpScanner {
  void arpScannerSetup();
  void arpScannerLoop();
}
namespace KarmaAttack {
  void karmaSetup();
  void karmaLoop();
}
namespace FirmwareUpdate {
  void updateSetup();
  void updateLoop();
}

namespace WifiSetup {
  void setup();
  void loop();
}

namespace BeaconCloner { void setup(); void loop(); void exit(); }

namespace TcpPortScan { void setup(); void loop(); }

namespace FlipperTools { void setup(bool detect); void loop(); void exit(); }

namespace WifiSurvey { void setup(bool twins); void loop(); void exit(); }
namespace RogueApScanner { void setup(); void loop(); void exit(); }
void showFeatureUnavailable(const char* featureName, const char* requirement);

/* ───────────── Additional feature packs ───────────── */
namespace Offensive {
  bool autoArm(const char* tool);
  bool budgetExpired();
  void resetBudget();
}
namespace SubSweep {
  enum Mode { FREQ_SCAN, MULTI_FREQ, FZ_ANALYZER, RAW_REC, PROTOVIEW, BUG_SWEEPER };
  void setup(Mode m);
  void loop();
  void exit();
}
namespace SubDecoders {
  enum Kind { TPMS, WEATHER, METER, SENSORS, RELAY };
  void setup(Kind k);
  void loop();
  void exit();
}
namespace SubExtra {
  void teslaSetup();    void teslaLoop();    void teslaExit();
  void doorbellSetup(); void doorbellLoop(); void doorbellExit();
  void garageSetup();   void garageLoop();   void garageExit();
}
namespace TwoFourGhz {
  void analyzerSetup(); void analyzerLoop(); void analyzerExit();
  void multiSetup();    void multiLoop();    void multiExit();
  void droneSetup();    void droneLoop();    void droneExit();
  void wifiCamSetup();  void wifiCamLoop();  void wifiCamExit();
}
namespace BleExtra {
  void gattSetup();    void gattLoop();    void gattExit();
  void fuzzSetup();    void fuzzLoop();    void fuzzExit();
  void trackerSetup(); void trackerLoop(); void trackerExit();
  void cameraSetup();  void cameraLoop();  void cameraExit();
  void flockSetup();   void flockLoop();   void flockExit();
  void pwnSetup();     void pwnLoop();     void pwnExit();
}
namespace WifiExtra {
  void stationSetup();    void stationLoop();    void stationExit();
  void hashExportSetup(); void hashExportLoop(); void hashExportExit();
}
namespace IrExtra {
  void hvacSetup();
  void hvacLoop();
  void hvacExit();
}
namespace SettingsExtra {
  uint8_t screenTimeout();
  void setScreenTimeout(uint8_t s);
  bool ledEnabled();
  void setLedEnabled(bool e);
  uint8_t region();
  void setRegion(uint8_t r);
  void licenseScreen();
  void touch();
}
