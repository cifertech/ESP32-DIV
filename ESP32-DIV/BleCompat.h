#pragma once

#include <NimBLEDevice.h>

#include <type_traits>

using BLEDevice                 = NimBLEDevice;
using BLEServer                 = NimBLEServer;
using BLEAdvertising            = NimBLEAdvertising;
using BLEAdvertisementData      = NimBLEAdvertisementData;
using BLEScan                   = NimBLEScan;
using BLEScanResults            = NimBLEScanResults;
using BLEAdvertisedDevice       = NimBLEAdvertisedDevice;
using BLEAdvertisedDeviceCallbacks = NimBLEAdvertisedDeviceCallbacks;
using BLEAddress                = NimBLEAddress;
using BLEUUID                   = NimBLEUUID;

/*────────────────────────────────────────────────────────────────────────
 * NimBLE-Arduino 1.x / 2.x server-callback compatibility
 *────────────────────────────────────────────────────────────────────────
 *
 * NimBLE-Arduino 2.0 (2024-12-14) made every connection-oriented callback take
 * a `NimBLEConnInfo&`, and NimBLEServerCallbacks::onDisconnect gained a trailing
 * `int reason`. A 1.x-style `void onConnect(NimBLEServer*) override` therefore
 * fails against 2.x with "marked 'override', but does not override" (#97).
 *
 * Both versions ship the same header name and expose no version macro, so the
 * signature is detected with SFINAE. Subclasses derive from BleServerCallbacks,
 * implement two neutral handlers, and the base emits the correct overrides:
 *
 *   class ServerCB : public BleServerCallbacks {
 *     void onBleConnected(NimBLEServer* s) override { ... }
 *     void onBleDisconnected(NimBLEServer* s, int reason) override { ... }
 *   };
 *
 * Set -DSPECTRA_NIMBLE_V1=1 to pin the 1.x signatures on a future 2.x install.
 */
namespace spectra_ble {

template <typename T, typename = void>
struct HasV2OnConnect : std::false_type {};

template <typename T>
struct HasV2OnConnect<
    T,
    decltype(void(std::declval<T&>().onConnect(std::declval<NimBLEServer*>(),
                                               std::declval<NimBLEConnInfo&>())))>
    : std::true_type {};

template <typename T, typename = void>
struct HasV2OnDisconnect : std::false_type {};

template <typename T>
struct HasV2OnDisconnect<
    T,
    decltype(void(std::declval<T&>().onDisconnect(
        std::declval<NimBLEServer*>(), std::declval<NimBLEConnInfo&>(),
        std::declval<int>())))> : std::true_type {};

#if defined(SPECTRA_NIMBLE_V1)
static constexpr bool kServerCallbacksV2 = false;
#else
static constexpr bool kServerCallbacksV2 =
    HasV2OnConnect<NimBLEServerCallbacks>::value &&
    HasV2OnDisconnect<NimBLEServerCallbacks>::value;
#endif

/* The two overload sets. Both are templates so only the selected one is
 * instantiated: a non-template class body is compiled even when it is not the
 * chosen alternative, and its `override` markers would be checked against the
 * installed library's signature. */
template <bool /*Enable*/>
struct V2Callbacks : NimBLEServerCallbacks {
  virtual void onBleConnected(NimBLEServer* server) = 0;
  virtual void onBleDisconnected(NimBLEServer* server, int reason) = 0;

  void onConnect(NimBLEServer* server, NimBLEConnInfo& connInfo) override {
    (void)connInfo;
    onBleConnected(server);
  }
  void onDisconnect(NimBLEServer* server, NimBLEConnInfo& connInfo,
                    int reason) override {
    (void)connInfo;
    onBleDisconnected(server, reason);
  }
};

template <bool /*Enable*/>
struct V1Callbacks : NimBLEServerCallbacks {
  virtual void onBleConnected(NimBLEServer* server) = 0;
  virtual void onBleDisconnected(NimBLEServer* server, int reason) = 0;

  void onConnect(NimBLEServer* server) override { onBleConnected(server); }
  void onDisconnect(NimBLEServer* server) override {
    onBleDisconnected(server, 0);
  }
};

template <bool V2>
struct ServerCallbackOverrides
    : std::conditional<V2, V2Callbacks<V2>, V1Callbacks<V2>>::type {};

}  // namespace spectra_ble

using BleServerCallbacks =
    spectra_ble::ServerCallbackOverrides<spectra_ble::kServerCallbacksV2>;
