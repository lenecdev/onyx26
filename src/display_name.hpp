#pragma once

#include <string>
#include <string_view>

namespace onyx {











inline bool formatting_code(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

inline std::string strip_formatting(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte == 0xC2 && i + 1 < text.size()
            && static_cast<unsigned char>(text[i + 1]) == 0xA7) {



            i += (i + 2 < text.size() && formatting_code(text[i + 2])) ? 3 : 2;
            continue;
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

}
