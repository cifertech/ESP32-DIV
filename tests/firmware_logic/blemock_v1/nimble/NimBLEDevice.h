// TEST DOUBLE — not the real library.
// Minimal stand-in for NimBLE-Arduino 1.x used only by
// tests/firmware_logic/ble_v*.cpp to prove BleCompat.h selects the
// right callback signatures. Do not ship.
#pragma once
// Mock of NimBLE-Arduino 1.x: connection callbacks take only the server.
#include <cstdint>
#include <string>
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
  virtual void onConnect(NimBLEServer*) {}
  virtual void onDisconnect(NimBLEServer*) {}
  virtual void onConnectFail(NimBLEServer*, int) {}
};
class NimBLECharacteristicCallbacks {};
class NimBLEScanCallbacks {};

class NimBLEDevice {
 public:
  static void startAdvertising() {}
};
