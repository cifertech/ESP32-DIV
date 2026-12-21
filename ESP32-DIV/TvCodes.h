#pragma once
#include <stddef.h>
#include <stdint.h>

// Candidate TV codes adapted from SkidBGone's MIT-licensed tvs.h.
// Copyright (c) 2026 labubuahhginger; see docs/third-party/skidbgone.
// The source does not verify every code on every model; these may perform
// actions other than power. NEC, Samsung and Sony entries only.
namespace tv_codes {
enum class Protocol : uint8_t { NEC, Samsung, Sony };
struct Code { Protocol protocol; uint32_t value; uint16_t bits; const char* label; };
static const Code codes[] = {
  {Protocol::Samsung, 0xE0E040BFu, 32, "Samsung"},
  {Protocol::Samsung, 0xE0E019E6u, 32, "Samsung"},
  {Protocol::Samsung, 0xE0E0F00Fu, 32, "Samsung"},
  {Protocol::NEC, 0x20DF10EFu, 32, "LG"},
  {Protocol::NEC, 0x20DFF807u, 32, "LG"},
  {Protocol::NEC, 0x20DF40BFu, 32, "LG"},
  {Protocol::Sony, 0xA8Cu, 12, "Sony"},
  {Protocol::Sony, 0xA8Cu, 15, "Sony"},
  {Protocol::Sony, 0x740Cu, 20, "Sony"},
  {Protocol::Sony, 0x290Cu, 15, "Sony"},
  {Protocol::NEC, 0xAA5540BFu, 32, "Sharp"},
  {Protocol::NEC, 0xAA55C03Fu, 32, "Sharp"},
  {Protocol::NEC, 0x02FD48B7u, 32, "Toshiba"},
  {Protocol::NEC, 0x02FDB847u, 32, "Toshiba"},
  {Protocol::NEC, 0xD0F040BFu, 32, "Hitachi"},
  {Protocol::NEC, 0x40BF40BFu, 32, "Hisense"},
  {Protocol::NEC, 0x40BF00FFu, 32, "Hisense"},
  {Protocol::NEC, 0x01FE48B7u, 32, "TCL"},
  {Protocol::NEC, 0xE1F8A659u, 32, "Vizio"},
  {Protocol::NEC, 0x44BB40BFu, 32, "Mitsubishi"},
  {Protocol::NEC, 0x57E300FFu, 32, "Vestel"},
  {Protocol::NEC, 0x5EA1F00Fu, 32, "Beko"},
  {Protocol::NEC, 0x19E640BFu, 32, "Haier"},
  {Protocol::NEC, 0x19E6807Fu, 32, "Haier"},
  {Protocol::NEC, 0x04FB40BFu, 32, "Xiaomi"},
  {Protocol::NEC, 0x04FB807Fu, 32, "Xiaomi"},
  {Protocol::NEC, 0xDF2040BFu, 32, "Skyworth"},
  {Protocol::NEC, 0xDF20C03Fu, 32, "Skyworth"},
  {Protocol::NEC, 0x8E7140BFu, 32, "AOC"},
  {Protocol::NEC, 0x8E71C03Fu, 32, "AOC"},
  {Protocol::NEC, 0x10EF40BFu, 32, "Changhong"},
  {Protocol::NEC, 0x10EFC03Fu, 32, "Changhong"},
  {Protocol::NEC, 0x04FB40BFu, 32, "Medion"},
  {Protocol::NEC, 0x00FF8877u, 32, "Telefunken"},
  {Protocol::NEC, 0x00FF7788u, 32, "Telefunken"},
  {Protocol::NEC, 0x00FFC837u, 32, "Blaupunkt"},
  {Protocol::NEC, 0x00FF37C8u, 32, "Blaupunkt"},
  {Protocol::NEC, 0xAA5540BFu, 32, "Pioneer"},
  {Protocol::NEC, 0x01FE40BFu, 32, "RCA"},
  {Protocol::NEC, 0x807F40BFu, 32, "Insignia"},
  {Protocol::NEC, 0x10EF40BFu, 32, "Insignia"},
  {Protocol::NEC, 0xFB0440BFu, 32, "Element"},
  {Protocol::NEC, 0x5EA140BFu, 32, "Westinghouse"},
  {Protocol::NEC, 0x1CE340BFu, 32, "SanyoTV"},
  {Protocol::NEC, 0x4CB340BFu, 32, "SanyoTV"},
  {Protocol::NEC, 0x00FF40BFu, 32, "Funai"},
  {Protocol::NEC, 0x00FF807Fu, 32, "Funai"},
  {Protocol::NEC, 0xF30C40BFu, 32, "Onida"},
  {Protocol::NEC, 0xF30CC03Fu, 32, "Onida"},
  {Protocol::NEC, 0x8E7140BFu, 32, "Vu"},
  {Protocol::NEC, 0x00FF20DFu, 32, "Thomson"},
  {Protocol::NEC, 0x00FFDF20u, 32, "Thomson"},
  {Protocol::NEC, 0xA25D40BFu, 32, "Coocaa"},
  {Protocol::NEC, 0xA25DC03Fu, 32, "Coocaa"},
};
constexpr size_t count = sizeof(codes) / sizeof(codes[0]);
} // namespace tv_codes
