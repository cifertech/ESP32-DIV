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
  static_assert(spectra_ble::kServerCallbacksV2, "expected 2.x callbacks");
  TestCB cb;
  NimBLEServer srv;
  NimBLEConnInfo info;
  NimBLEServerCallbacks& base = cb;
  base.onConnect(&srv, info);
  base.onDisconnect(&srv, info, 0x13);  // remote user terminated
  std::printf("connects=%d disconnects=%d reason=%d\n", cb.connects,
              cb.disconnects, cb.lastReason);
  return (cb.connects == 1 && cb.disconnects == 1 && cb.lastReason == 0x13) ? 0 : 1;
}
