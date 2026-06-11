#pragma once
#include <string>

// Maximum bytes to dump per call before printing "... truncated ..."
static constexpr int HEXDUMP_MAX_BYTES = 256;

// Produce a classic hex+ASCII dump:
//   0000: 48 65 6C 6C 6F 20 77 6F  72 6C 64 21 0A 00 00 00  Hello wo rld!....
// data     - pointer to buffer
// length   - actual byte count (may be larger than HEXDUMP_MAX_BYTES)
// Returns multi-line string (no trailing newline).
std::string hexdump(const void* data, int length);
