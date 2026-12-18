#pragma once

#include <string_view>

namespace survival_core {

inline bool valid_utf8(std::string_view s) {
    for (std::size_t i = 0; i < s.size();) {
        unsigned char c = s[i++];
        if (c < 128) continue;
        if (c < 0xc2 || c > 0xf4) return false;
        const int count = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        unsigned cp = c & (0x3fU >> count);
        for (int j = 0; j < count; ++j) {
            if (i == s.size()) return false;
            unsigned char b = s[i++];
            if ((b & 0xc0) != 0x80) return false;
            cp = (cp << 6) | (b & 63);
        }
        if ((count == 2 && cp < 0x800) || (count == 3 && cp < 0x10000)) return false;
        if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return false;
    }
    return true;
}

} // namespace survival_core
