#include "hexdump.h"
#include <sstream>
#include <iomanip>
#include <cctype>
#include <algorithm>

std::string hexdump(const void* data, int length) {
    if (!data || length <= 0) return "  <empty>";

    const unsigned char* p = reinterpret_cast<const unsigned char*>(data);
    const int display = std::min(length, HEXDUMP_MAX_BYTES);
    std::ostringstream out;

    for (int offset = 0; offset < display; offset += 16) {
        // Offset column
        out << "  " << std::hex << std::setw(4) << std::setfill('0') << offset << ": ";

        int row_len = std::min(16, display - offset);

        // Hex section — split in two groups of 8 with a gap
        for (int i = 0; i < 16; ++i) {
            if (i == 8) out << " ";          // middle gap
            if (i < row_len)
                out << std::hex << std::setw(2) << std::setfill('0')
                    << static_cast<int>(p[offset + i]) << " ";
            else
                out << "   ";                // padding for short last row
        }

        out << " ";

        // ASCII section
        for (int i = 0; i < row_len; ++i) {
            unsigned char c = p[offset + i];
            out << (std::isprint(c) ? static_cast<char>(c) : '.');
        }

        if (offset + 16 < display)
            out << "\n";
    }

    if (length > HEXDUMP_MAX_BYTES) {
        out << "\n  ... truncated, total " << std::dec << length << " bytes";
    }

    return out.str();
}
