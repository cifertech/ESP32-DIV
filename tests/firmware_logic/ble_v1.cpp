#include "NimBLEDevice.h"
#include "BleCompat.h"
#include <cstdio>

struct TestCB : BleServerCallbacks {
  int connects = 0;
  int disconnects = 0;
  int lastReason = -1;
  void onBleConnected(NimBLEServer*) override { ++connects; }
  void onBleDisconnected(NimBLEServer*, int reason) override {
    ++disconnects;
    lastReason = reason;
  }
};

int main() {
  // The install is 1.x, so the selected override set must be the 1.x one.
  static_assert(!spectra_ble::kServerCallbacksV2, "expected 1.x callbacks");
  TestCB cb;
  NimBLEServer srv;
  NimBLEServerCallbacks& base = cb;
  base.onConnect(&srv);
  base.onDisconnect(&srv);
  std::printf("connects=%d disconnects=%d reason=%d\n", cb.connects,
              cb.disconnects, cb.lastReason);
  return (cb.connects == 1 && cb.disconnects == 1 && cb.lastReason == 0) ? 0 : 1;
}
