#include "OuiLookup.h"

#include <string.h>

namespace oui {

namespace {

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

char toLowerAscii(char c) {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

/* Copies `src` into `dst`, truncating at max-1. Always terminates. */
void copyTruncated(char* dst, size_t max, const char* src) {
  if (max == 0) return;
  size_t i = 0;
  for (; i + 1 < max && src[i]; i++) dst[i] = src[i];
  dst[i] = '\0';
}

/* Splits one CSV record into at most kMaxFields fields, in place in `work`.
 *
 * Quoting rules that matter for this file: a name like
 *   "Nokia Shanghai Bell Co., Ltd."
 * contains a comma, and a double quote inside a quoted field is written as
 * two quotes. Splitting on every comma turns the first into two fields and
 * shifts every later column by one, which silently looks up the wrong
 * assignment -- so quoting is handled rather than stripped.
 *
 * Returns the number of fields found. `field[i]` points into `work`. */
constexpr int kMaxFields = 4;

int splitFields(char* work, char* field[kMaxFields]) {
  int count = 0;
  char* out = work;      // write cursor: unescaped text goes here
  char* write = work;
  bool inQuotes = false;

  // Unescape in place. `work` only ever shrinks, so reading ahead of `write`
  // is safe even though both walk the same buffer.
  out = work;
  for (char* p = work; *p; ++p) {
    const char c = *p;
    if (inQuotes) {
      if (c == '"') {
        if (p[1] == '"') {
          *write++ = '"';
          ++p;
        } else {
          inQuotes = false;
        }
      } else {
        *write++ = c;
      }
      continue;
    }
    if (c == '"') {
      inQuotes = true;
      continue;
    }
    if (c == '\r' || c == '\n') break;
    if (c == ',') {
      *write++ = '\0';
      if (count < kMaxFields) field[count++] = out;
      out = write;
      continue;
    }
    *write++ = c;
  }
  *write = '\0';
  if (count < kMaxFields) field[count++] = out;

  return count;
}

}  // namespace

bool equalsIgnoreCase(const char* a, const char* b) {
  if (!a || !b) return false;
  while (*a && *b) {
    if (toLowerAscii(*a) != toLowerAscii(*b)) return false;
    a++;
    b++;
  }
  return *a == '\0' && *b == '\0';
}

bool parseMacPrefix(const char* text, uint32_t& out) {
  if (!text) return false;

  /* The OUI is the first six hex digits. Accumulate only those: a MAC has 12
   * digits, and shifting a full 48-bit address into a uint32_t discards the
   * leading bytes -- exactly the ones wanted -- leaving a meaningless value.
   * The remaining six digits are validated but not stored. */
  uint32_t value = 0;
  int digits = 0;

  for (const char* p = text; *p; ++p) {
    const char c = *p;
    if (c == ':' || c == '-') continue;

    const int v = hexValue(c);
    if (v < 0) return false;           // spaces, "N/A", punctuation
    if (digits >= 12) return false;    // longer than a MAC: reject, do not truncate

    if (digits < 6) {
      value = (value << 4) | static_cast<uint32_t>(v);
    }
    digits++;
  }

  if (digits != 12) return false;      // a prefix alone is not enough
  out = value;
  return true;
}

void shortenForDisplay(const char* name, char* out, size_t outSize, size_t width) {
  if (!out || outSize == 0) return;
  out[0] = '\0';
  if (!name) return;

  const size_t len = strlen(name);

  /* Buffer must hold the text plus "..". */
  const size_t room = (outSize - 1 < width) ? outSize - 1 : width;
  if (room == 0) return;

  /* An exact fit is not a truncation: only shorten when the text is actually
   * longer than the space. Checking this before the minimum-width rule avoids
   * turning "Short" at width 4 into "Sh..". */
  if (len <= room) {
    copyTruncated(out, outSize, name);
    return;
  }
  if (room < 5) return;   // no room for any text plus ".."

  /* Cut at the last space that still leaves room for "..", so the result
   * never ends mid-word. */
  size_t cut = room - 2;             // reserve two characters for ".."
  size_t boundary = cut;
  while (boundary > 0 && name[boundary] != ' ') boundary--;
  if (boundary > 0) {
    cut = boundary;
  }
  /* Trim any trailing spaces before appending the marker. */
  while (cut > 0 && name[cut - 1] == ' ') cut--;

  size_t i = 0;
  for (; i < cut && i + 3 < outSize; i++) out[i] = name[i];
  out[i++] = '.';
  out[i++] = '.';
  out[i] = '\0';
}

bool parseCsvLine(const char* line, uint32_t& prefix, char* name, size_t nameSize,
                  bool requireMal) {
  if (!line || !name || nameSize == 0) return false;

  /* Longest realistic IEEE record is well under 512 bytes. Lines longer than
   * this are skipped rather than half-parsed: a truncated address field could
   * otherwise produce a plausible-looking but wrong prefix. */
  char work[512];
  const size_t len = strlen(line);
  if (len >= sizeof(work)) return false;
  memcpy(work, line, len + 1);

  char* field[kMaxFields] = {nullptr, nullptr, nullptr, nullptr};
  const int n = splitFields(work, field);
  if (n < 3) return false;

  // Registry column. MA-M and MA-S assign a sub-range of a 24-bit prefix and
  // need length handling, so only MA-L is safe to treat as a flat OUI.
  if (requireMal && !equalsIgnoreCase(field[0], "MA-L")) return false;

  // Assignment column: exactly six hex digits.
  uint32_t parsed = 0;
  int digits = 0;
  for (const char* p = field[1]; p && *p; ++p) {
    const int v = hexValue(*p);
    if (v < 0) return false;
    if (digits >= 6) return false;
    parsed = (parsed << 4) | static_cast<uint32_t>(v);
    digits++;
  }
  if (digits != 6) return false;

  prefix = parsed;
  copyTruncated(name, nameSize, field[2]);
  return true;
}

}  // namespace oui
