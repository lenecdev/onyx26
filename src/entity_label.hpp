#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace onyx {


inline std::string plain_entity_name(std::string_view text) {
    std::string plain;
    plain.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        if (text[i] == '\xC2' && i + 1 < text.size() && text[i + 1] == '\xA7') {
            if (i + 2 == text.size()) break;
            char code = text[i + 2];
            if (code >= 'A' && code <= 'Z') code += 'a' - 'A';
            if ((code >= '0' && code <= '9') || (code >= 'a' && code <= 'f')
                || (code >= 'k' && code <= 'o') || code == 'r' || code == 'x') {
                i += 3;
                continue;
            }
        }
        plain += text[i++];
    }
    return plain;
}
inline bool npc_label(std::string_view plain) {
    for (size_t i = 0; i + 5 <= plain.size(); ++i) {
        if (plain[i] == '[' && (plain[i + 1] == 'N' || plain[i + 1] == 'n')
            && (plain[i + 2] == 'P' || plain[i + 2] == 'p')
            && (plain[i + 3] == 'C' || plain[i + 3] == 'c') && plain[i + 4] == ']')
            return true;
    }
    return false;
}




inline std::optional<std::string> entity_label(std::string_view name,
                                              std::string_view display, bool living) {
    auto plain = plain_entity_name(name);
    if (living && (npc_label(plain) || npc_label(plain_entity_name(display)))) return std::nullopt;
    return plain;
}
}
