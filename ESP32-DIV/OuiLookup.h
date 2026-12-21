/* OUI vendor lookup from a CSV on SD.
 *
 * Why this exists: scans show a MAC address and nothing else. The vendor half
 * of the address (the OUI, first three octets) identifies the manufacturer,
 * which is often the most useful thing on the row -- "Espressif" next to a
 * blinking MAC tells you it is probably the thing you are hunting.
 *
 * Why it is a CSV reader rather than a compiled-in table: the IEEE registry has
 * ~39,000 MA-L assignments. Embedded in flash that is a meaningful fraction of
 * the app partition for data that changes quarterly, and it cannot be updated
 * without reflashing. As a file on SD it costs nothing in flash and can be
 * replaced by dropping a newer CSV on the card.
 *
 * Format expected: the IEEE `oui.csv` registry export, columns
 *   Registry,Assignment,Organization Name,Organization Address
 * Only MA-L rows matter: those assign a full 24-bit prefix. MA-M and MA-S
 * assign a range inside one and need length handling, so they are skipped
 * rather than misread.
 *
 * The parse deliberately lives in its own translation unit with no Arduino
 * dependency, so the quoting rules can be host-tested. IEEE's name field
 * contains commas inside quotes ("Nokia Shanghai Bell Co., Ltd."), which is
 * the exact case a naive split-on-comma gets wrong.
 */
#ifndef OUI_LOOKUP_H
#define OUI_LOOKUP_H

#include <stddef.h>
#include <stdint.h>

namespace oui {

/* Longest vendor name this will store, including the terminator.
 *
 * 48 is a compromise measured against the registry: 6,634 of 38,851 names are
 * 32 characters or longer, and cutting them at 32 produces things like
 * "Fiberhome Telecommunication Tec", which reads as corruption rather than
 * truncation. 48 keeps the distinguishing part of almost every name while
 * staying small enough to hold several cached entries in RAM. */
constexpr size_t kNameMax = 48;

/* Shortens a vendor name to `width` characters for display.
 *
 * Truncating raw text is what produced "Technologies" -> "Tec". This cuts at a
 * word boundary instead and marks the cut with "..", so a shortened name reads
 * as shortened. Falls back to a hard cut when there is no usable boundary --
 * some IEEE names are single long tokens.
 *
 * `width` must be at least 4; anything smaller returns an empty string rather
 * than a misleading fragment. */
void shortenForDisplay(const char* name, char* out, size_t outSize, size_t width);

/* Result of one lookup. `found` false means the prefix is not in the file --
 * which is normal, the registry does not cover every address in use. */
struct Vendor {
  char name[kNameMax];
  bool found;
};

/* Parses the three-octet prefix from a MAC written as "AA:BB:CC:DD:EE:FF",
 * "aa-bb-cc-dd-ee-ff" or bare hex. Returns false (and leaves `out` untouched)
 * if the text is not a full 6-byte MAC.
 *
 * The whole address is required, not just a prefix: taking the first six hex
 * digits of any string silently accepts "AABBCC" and even "A1B2C3extra",
 * which would then look up a vendor for text that was never a MAC. */
bool parseMacPrefix(const char* text, uint32_t& out);

/* Extracts fields from one CSV line.
 *
 * Handles the two things a naive split gets wrong:
 *   - quoted fields containing commas ("Nokia Shanghai Bell Co., Ltd.")
 *   - doubled quotes inside a quoted field ("Acme ""Ltd""") meaning one quote
 *
 * Fills `prefix` (parsed from the Assignment column) and `name`. Returns false
 * if the line has fewer fields than needed, is not an MA-L row when
 * `requireMal` is set, or the assignment is not 6 hex digits. On false neither
 * output is modified. */
bool parseCsvLine(const char* line, uint32_t& prefix, char* name, size_t nameSize,
                  bool requireMal);

/* Case-insensitive prefix match, used to trim addresses and to match the
 * "MA-L" registry token without pulling in <strings.h>. */
bool equalsIgnoreCase(const char* a, const char* b);

}  // namespace oui

#endif  // OUI_LOOKUP_H
