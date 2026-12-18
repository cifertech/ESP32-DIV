#pragma once
#include <Arduino.h>
#include <stdint.h>

// Placeholder / example fixed-code OOK tables. These are NOT verified remote
// captures; a target device answering is not guaranteed.
static const uint32_t kTeslaPort[] = { 0x02FFB3FF, 0x02FFB3F0, 0x02FFB3FC };
static const uint8_t  kTeslaBits = 26;

struct DoorbellPrefix { const char* brand; uint32_t prefix; uint8_t bits; };
static const DoorbellPrefix kDoorbells[] = {
  { "Byron", 0x00A00000, 24 }, { "Friedland", 0x01B00000, 24 },
  { "Heath Zenith", 0x02C00000, 24 }, { "Utilitech", 0x03D00000, 24 },
  { "Carlon", 0x04E00000, 24 }, { "Honeywell", 0x05F00000, 24 },
};

struct GarageCode { const char* brand; uint32_t code; uint8_t bits; };
static const GarageCode kGarage[] = {
  { "Linear", 0x0A1B2C, 20 }, { "Chamberlain", 0x1D3E4F, 24 },
  { "LiftMaster", 0x2E5F60, 24 }, { "Genie", 0x3F7081, 24 },
  { "Craftsman", 0x408192, 24 },
};

// Candidate NEC addresses/commands only. Many HVAC units use brand-specific
// multi-byte IR protocols rather than NEC.
struct HvacCode { const char* brand; uint16_t addr; uint16_t cmd; };
static const HvacCode kHvac[] = {
  { "Samsung", 0x0707, 0x02 }, { "LG", 0x8800, 0x0C },
  { "Daikin", 0x1111, 0x18 }, { "Mitsubishi", 0x6C00, 0x18 },
  { "Haier", 0x0A0A, 0x18 }, { "Gree", 0x5050, 0x18 },
  { "Midea", 0x4141, 0x18 }, { "Carrier", 0x2020, 0x18 },
  { "Panasonic", 0x4004, 0x18 }, { "Toshiba", 0x3333, 0x18 },
  { "Fujitsu", 0x7070, 0x18 }, { "Generic", 0x0000, 0x18 },
};

// Name-match signatures. Advertised names are spoofable and only report what
// a device calls itself, never proof of device type.
struct BleSig { const char* label; const char* needle; };
static const BleSig kBleTrackers[] = {
  { "AirTag", "AirTag" }, { "Tile", "Tile" }, { "SmartTag", "SmartTag" },
  { "Chipolo", "Chipolo" }, { "Pebblebee", "Pebblebee" },
  { "Moto Tag", "Moto" }, { "Eufy", "eufy" }, { "Nut", "Nut" },
};

static const BleSig kBleCameras[] = {
  { "Wyze", "Wyze" }, { "Ring", "Ring" }, { "Blink", "Blink" },
  { "Arlo", "Arlo" }, { "Nest", "Nest" }, { "Hikvision", "Hik" },
  { "Generic cam", "Cam" }, { "Generic spy", "Spy" },
};

static const BleSig kFlockSigs[] = {
  { "Flock", "Flock" }, { "Flock X", "X3" }, { "Flock Raven", "Raven" },
};

static const char* const kPwnagotchiNames[] = { "pwnagotchi", "Pwnagotchi", "pwngrid" };
