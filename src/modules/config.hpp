#pragma once
#include "module_manager.hpp"
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace onyx {










namespace config {
inline constexpr std::string_view header = "onyx-config 1";

inline std::string number_text(double value) {
    char buffer[40];

    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), value).ptr;
    return std::string(buffer, end);
}
inline bool parse_number(std::string_view text, double& out) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}
inline bool parse_index(std::string_view text, size_t& out) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}
inline std::string hex_text(unsigned rgb) {
    char buffer[6];
    for (int i = 5; i >= 0; --i) buffer[i] = "0123456789ABCDEF"[(rgb >> (4 * (5 - i))) & 0xFu];
    return std::string(buffer, buffer + 6);
}
inline bool parse_hex(std::string_view digits, unsigned& out) {
    if (digits.size() != 6) return false;
    unsigned rgb = 0;
    for (char c : digits) {
        const unsigned digit = c >= '0' && c <= '9' ? static_cast<unsigned>(c - '0')
            : c >= 'a' && c <= 'f' ? static_cast<unsigned>(c - 'a') + 10
            : c >= 'A' && c <= 'F' ? static_cast<unsigned>(c - 'A') + 10 : 16u;
        if (digit > 15) return false;
        rgb = rgb << 4 | digit;
    }
    out = rgb;
    return true;
}
inline std::string encode(const SettingValue& value) {
    return std::visit([](const auto& setting) -> std::string {
        using T = std::decay_t<decltype(setting)>;
        if constexpr (std::is_same_v<T, BooleanSetting>) return setting.value ? "1" : "0";
        else if constexpr (std::is_same_v<T, NumberSetting>) return number_text(setting.value());
        else if constexpr (std::is_same_v<T, SelectSetting>) return std::to_string(setting.value());
        else if constexpr (std::is_same_v<T, ColorSetting>) {




            const std::string text = hex_text(setting.rgb());
            return setting.linked() ? "accent:" + text : text;
        } else if constexpr (std::is_same_v<T, ButtonSetting> || std::is_same_v<T, PreviewSetting>) {
            return "-";
        } else if constexpr (std::is_same_v<T, BlockColorListSetting>) {


            std::string text;
            for (const auto& entry : setting.entries()) {
                if (!text.empty()) text += ',';
                text += entry.id + '=' + hex_text(entry.rgb);
            }
            return text.empty() ? "-" : text;
        } else {
            if(setting.named()) {
                std::string text;
                auto names=setting.names();std::sort(names.begin(),names.end());
                for(const auto& name:names) {if(!text.empty())text+=',';text+=name;}
                return text.empty()?"-":text;
            }
            std::string text;
            for (size_t i = 0; i < setting.options().size(); ++i) {
                if (i) text += ',';
                text += setting.selected(i) ? '1' : '0';
            }
            return text;
        }
    }, value);
}
inline bool decode(SettingValue& value, std::string_view text) {
    return std::visit([&](auto& setting) {
        using T = std::decay_t<decltype(setting)>;
        if constexpr (std::is_same_v<T, BooleanSetting>) {
            if (text != "0" && text != "1") return false;
            setting.value = text == "1";
            return true;
        } else if constexpr (std::is_same_v<T, NumberSetting>) {
            double parsed = 0;
            if (!parse_number(text, parsed)) return false;
            setting.set(parsed);
            return true;
        } else if constexpr (std::is_same_v<T, SelectSetting>) {
            size_t index = 0;
            if (!parse_index(text, index)) return false;
            setting.set(index);
            return true;
        } else if constexpr (std::is_same_v<T, ColorSetting>) {
            constexpr std::string_view prefix = "accent:";
            const bool linked = text.size() > prefix.size() && text.substr(0, prefix.size()) == prefix;
            if (linked && !setting.offers_accent()) return false;
            const std::string_view digits = linked ? text.substr(prefix.size()) : text;
            unsigned rgb = 0;
            if (!parse_hex(digits, rgb)) return false;
            setting.set(rgb);
            setting.link(linked);
            return true;
        } else if constexpr (std::is_same_v<T, ButtonSetting> || std::is_same_v<T, PreviewSetting>) {
            return true;
        } else if constexpr (std::is_same_v<T, BlockColorListSetting>) {
            std::vector<BlockColorListSetting::Entry> entries;
            if (text != "-") for (size_t start = 0; start <= text.size();) {
                const size_t comma = text.find(',', start);
                const std::string_view field = text.substr(start, comma == std::string_view::npos ? comma : comma - start);
                const size_t equals = field.rfind('=');
                if (equals == std::string_view::npos) return false;
                unsigned rgb = 0;
                if (!parse_hex(field.substr(equals + 1), rgb)) return false;
                entries.push_back({std::string(field.substr(0, equals)), rgb});
                if (comma == std::string_view::npos) break;
                start = comma + 1;
            }
            return setting.assign(std::move(entries));
        } else {
            if(setting.named()) {
                std::vector<std::string> names;
                if(text!="-") for(size_t start=0;start<=text.size();) {
                    const auto comma=text.find(',',start);
                    names.emplace_back(text.substr(start,comma==std::string_view::npos?comma:comma-start));
                    if(comma==std::string_view::npos)break;
                    start=comma+1;
                }
                return setting.set_names(names);
            }
            size_t index = 0;
            for (size_t start = 0; start <= text.size(); ++index) {
                const size_t comma = text.find(',', start);
                const std::string_view field = text.substr(start, comma == std::string_view::npos ? comma : comma - start);
                if (field != "0" && field != "1") return false;
                if (index < setting.options().size()) setting.set(index, field == "1");
                if (comma == std::string_view::npos) break;
                start = comma + 1;
            }
            return true;
        }
    }, value);
}
}

inline std::string serialize_config(const ModuleManager& modules) {
    std::string text(config::header);
    text += '\n';
    for (const auto& module : modules.all()) {
        text += "enabled ";
        text += module->id;
        text += module->enabled() ? " 1\n" : " 0\n";
        text += "bind " + module->id + " " + std::to_string(module->bind.key()) + ' ' +
                std::to_string(static_cast<int>(module->bind.mode())) + '\n';
        for (const auto& setting : module->settings) {
            text += "value ";
            text += module->id;
            text += ' ';
            text += setting.id;
            text += ' ';
            text += config::encode(setting.value);
            text += '\n';
        }
    }
    return text;
}



inline std::string apply_config(ModuleManager& modules, std::string_view text) {
    std::vector<std::string_view> lines;
    for (size_t start = 0; start <= text.size();) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        lines.push_back(line);
        if (end == text.size()) break;
        start = end + 1;
    }
    if (lines.empty() || lines.front() != config::header) return "not an Onyx config file";
    size_t applied = 0;
    for (size_t i = 1; i < lines.size(); ++i) {
        std::string_view line = lines[i];
        while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string_view> fields;
        for (size_t start = 0; start <= line.size();) {
            size_t end = line.find(' ', start);
            if (end == std::string_view::npos) end = line.size();
            if (end > start) fields.push_back(line.substr(start, end - start));
            if (end == line.size()) break;
            start = end + 1;
        }
        if (fields.empty()) continue;
        if (fields[0] == "enabled" && fields.size() == 3) {
            if (fields[2] != "0" && fields[2] != "1") return "bad enabled value on line " + std::to_string(i + 1);
            if (auto* module = modules.find(fields[1])) { module->set_enabled(fields[2] == "1"); ++applied; }
        } else if (fields[0] == "bind" && (fields.size() == 3 || fields.size() == 4)) {
            int key = -1;
            const auto parsed = std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), key);
            if (parsed.ec != std::errc{} || parsed.ptr != fields[2].data() + fields[2].size() ||
                (key != -1 && !KeyBind::valid_key(key))) return "bad bind value on line " + std::to_string(i + 1);


            int mode = 0;
            if (fields.size() == 4) {
                const auto read = std::from_chars(fields[3].data(), fields[3].data() + fields[3].size(), mode);
                if (read.ec != std::errc{} || read.ptr != fields[3].data() + fields[3].size() ||
                    mode < 0 || mode >= bind_mode_count) return "bad bind mode on line " + std::to_string(i + 1);
            }
            if (auto* module = modules.find(fields[1])) {
                module->bind.set(key);
                if (fields.size() == 4) module->bind.set_mode(mode);
                ++applied;
            }
        } else if (fields[0] == "value" && fields.size() == 4) {
            auto* module = modules.find(fields[1]);
            if (!module) continue;
            for (auto& setting : module->settings)
                if (setting.id == fields[2]) {
                    if (!config::decode(setting.value, fields[3])) return "bad setting value on line " + std::to_string(i + 1);
                    ++applied;
                    break;
                }
        } else return "unrecognized line " + std::to_string(i + 1);
    }
    return applied ? std::string{} : "config contains nothing this build recognizes";
}
}
