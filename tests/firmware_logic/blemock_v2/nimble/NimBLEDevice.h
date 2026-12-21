// TEST DOUBLE — not the real library.
// Minimal stand-in for NimBLE-Arduino 2.x used only by
// tests/firmware_logic/ble_v*.cpp to prove BleCompat.h selects the
// right callback signatures. Do not ship.
#pragma once
// Mock of NimBLE-Arduino 2.x: connection callbacks take NimBLEConnInfo&.
#include <cstdint>
struct NimBLEConnInfo { int dummy = 0; };
class NimBLEServer {};
class NimBLEAdvertising {};
class NimBLEAdvertisementData {};
class NimBLEScan {};
struct NimBLEScanResults {};
class NimBLEAdvertisedDevice {};
struct NimBLEAdvertisedDeviceCallbacks {};
class NimBLEAddress {};
class NimBLEUUID {};

class NimBLEServerCallbacks {
 public:
  virtual ~NimBLEServerCallbacks() = default;
  virtual void onConnect(NimBLEServer*, NimBLEConnInfo&) {}
  virtual void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int /*reason*/) {}
  virtual void onConnectFail(NimBLEServer*, NimBLEConnInfo&, int) {}
};
class NimBLECharacteristicCallbacks {};
class NimBLEScanCallbacks {};

class NimBLEDevice {
 public:
  static void startAdvertising() {}
};
