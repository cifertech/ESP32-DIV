#include "FoxHunt.h"

#include <string.h>

namespace foxhunt {

/* Accepts "AA:BB:CC:DD:EE:FF", "aa-bb-cc-dd-ee-ff" and bare "aabbccddeeff".
 * Hex digits are case-insensitive; separators must be consistent in kind but
 * may be omitted entirely.
 *
 * Rejects: wrong length, non-hex digits, mixed ':' and '-', and an odd number
 * of digits. Rejecting matters more than accepting: a malformed MAC that
 * parses as zeros would make every probe request match. */
bool parseMac(const char* text, uint8_t out[kMacSize]) {
  if (!text) return false;

  uint8_t digits = 0;
  uint8_t buf[kMacSize] = {0};
  char sep = '\0';

  for (const char* p = text; *p; ++p) {
    const char c = *p;
    if (c == ':' || c == '-') {
      if (sep == '\0') {
        sep = c;
      } else if (sep != c) {
        return false;                     // "AA:BB-CC" is a typo, not a format
      }
      continue;
    }

    uint8_t v;
    if (c >= '0' && c <= '9') v = static_cast<uint8_t>(c - '0');
    else if (c >= 'a' && c <= 'f') v = static_cast<uint8_t>(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') v = static_cast<uint8_t>(c - 'A' + 10);
    else return false;                    // whitespace, garbage

    if (digits >= kMacSize * 2) return false;   // too long

    const uint8_t byteIndex = static_cast<uint8_t>(digits / 2);
    if ((digits & 1) == 0) {
      buf[byteIndex] = static_cast<uint8_t>(v << 4);
    } else {
      buf[byteIndex] = static_cast<uint8_t>(buf[byteIndex] | v);
    }
    digits++;
  }

  if (digits != kMacSize * 2) return false;

  /* A broadcast target would match everything, so the hunt would be
   * meaningless. Refuse it rather than show a permanently "close" target. */
  bool allOnes = true;
  bool allZero = true;
  for (uint8_t i = 0; i < kMacSize; i++) {
    if (buf[i] != 0xFF) allOnes = false;
    if (buf[i] != 0x00) allZero = false;
  }
  if (allOnes || allZero) return false;

  memcpy(out, buf, kMacSize);
  return true;
}

}  // namespace foxhunt
