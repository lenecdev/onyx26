#pragma once
#include "config_store.hpp"
#include "modules/config.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace onyx {



inline constexpr char command_prefix = '.';



namespace chat_color {
inline constexpr std::uint32_t spark = 0x7CD4FF;
inline constexpr std::uint32_t brand = 0x3F9BFF;
inline constexpr std::uint32_t body = 0xC9CED6;
inline constexpr std::uint32_t accent = 0x9AC4FF;
inline constexpr std::uint32_t good = 0x5FDBA0;
inline constexpr std::uint32_t bad = 0xFF7B72;
}



inline constexpr std::string_view chat_spark = "\xE2\x9C\xA6";

struct ChatSpan {
    std::string text;
    std::uint32_t color = chat_color::body;
    bool bold = false;
};



struct ChatLine {
    std::vector<ChatSpan> spans;
    ChatLine() = default;
    ChatLine(std::string text, std::uint32_t color = chat_color::body, bool bold = false)
        : spans{{std::move(text), color, bold}} {}
    ChatLine(const char* text, std::uint32_t color = chat_color::body, bool bold = false)
        : ChatLine(std::string(text), color, bold) {}
    ChatLine& add(std::string text, std::uint32_t color = chat_color::body, bool bold = false) {
        spans.push_back({std::move(text), color, bold});
        return *this;
    }

    std::string text() const {
        std::string all;
        for (const auto& span : spans) all += span.text;
        return all;
    }
};





inline std::vector<ChatSpan> chat_spans(const ChatLine& line, std::uint32_t accent = chat_color::brand) {
    std::vector<ChatSpan> spans{{std::string(chat_spark) + " ", accent, true},
                                {"[Onyx] ", accent, true}};
    for (auto span : line.spans) {
        if (span.color == chat_color::spark || span.color == chat_color::brand
            || span.color == chat_color::accent) span.color = accent;
        spans.push_back(std::move(span));
    }
    return spans;
}

struct CommandResult {
    bool handled{};
    std::vector<ChatLine> lines;
    std::filesystem::path open_path;
    bool unload{};
};

namespace detail {
inline std::string path_text(const std::filesystem::path& path) {
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}
inline std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> words;
    for (size_t start = 0; start < line.size();) {
        while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
        if (start >= line.size()) break;
        size_t end = start;
        while (end < line.size() && line[end] != ' ' && line[end] != '\t') ++end;
        words.push_back(line.substr(start, end - start));
        start = end;
    }
    return words;
}
inline bool equals_ignore_case(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        const char x = a[i] >= 'A' && a[i] <= 'Z' ? static_cast<char>(a[i] + 32) : a[i];
        const char y = b[i] >= 'A' && b[i] <= 'Z' ? static_cast<char>(b[i] + 32) : b[i];
        if (x != y) return false;
    }
    return true;
}
inline CommandResult help() {
    CommandResult result;
    result.handled = true;
    result.lines.push_back(ChatLine("Onyx commands", chat_color::brand, true));
    const std::pair<const char*, const char*> entries[] = {
        {".help", "this list"},
        {".config save <name>", "save modules and settings"},
        {".config load <name>", "restore a saved config"},
        {".config list", "saved configs"},
        {".config folder", "open the configs folder"},
        {".player", "show your name and copy it"},
        {".friend add|remove|list <name>", "KillAura skips friends; GlowESP and Arrows colour them (Appearance > Friend colour)"},
        {".next", "queue the next game of this Hypixel mode"},
        {".packetlog start <player>", "log client-visible packets and observed actions to a local file"},
        {".packetlog stop|status", "finish the capture or show its status"},
        {".unload", "shut Onyx down (re-inject to start it again)"}};
    for (const auto& [command, description] : entries)
        result.lines.push_back(ChatLine(command, chat_color::accent).add(" - ").add(description));
    return result;
}
inline CommandResult config(const std::vector<std::string_view>& words, ModuleManager& modules,
                            const std::filesystem::path& configs) {
    CommandResult result;
    result.handled = true;
    const std::string_view action = words.size() > 1 ? words[1] : std::string_view{};
    std::string error;
    if (equals_ignore_case(action, "folder")) {
        if (!ensure_directory(configs, error)) {
            result.lines.push_back(ChatLine("Cannot create the configs folder: ", chat_color::bad).add(error, chat_color::bad));
            return result;
        }
        result.open_path = configs;
        result.lines.push_back(ChatLine("Opening ").add(path_text(configs), chat_color::accent));
        return result;
    }
    if (equals_ignore_case(action, "list")) {
        const auto names = list_configs(configs);
        if (names.empty()) {
            result.lines.push_back(ChatLine("No saved configs yet. Use ").add(".config save <name>", chat_color::accent));
            return result;
        }
        std::string joined;
        for (const auto& name : names) {
            if (!joined.empty()) joined += ", ";
            joined += name;
        }
        result.lines.push_back(ChatLine(std::to_string(names.size()) + " saved: ").add(joined, chat_color::accent));
        return result;
    }
    const bool save = equals_ignore_case(action, "save");
    const bool load = equals_ignore_case(action, "load");
    if (!save && !load) {
        result.lines.push_back(ChatLine("Usage: ").add(".config save|load <name>, .config list, .config folder", chat_color::accent));
        return result;
    }
    if (words.size() != 3 || !valid_config_name(words[2])) {
        result.lines.push_back(ChatLine("Config names use letters, digits, - and _ (max 32 characters).", chat_color::bad));
        return result;
    }
    const std::string name(words[2]);
    if (load && !config_exists(configs, name)) {
        result.lines.push_back(ChatLine("No config named ", chat_color::bad)
            .add("\"" + name + "\"", chat_color::accent)
            .add(". Try ", chat_color::bad).add(".config list", chat_color::accent));
        return result;
    }
    const std::string failure = save ? save_config(configs, name, modules)
                                     : load_config(configs, name, modules);
    if (failure.empty()) {
        write_last_config(configs, name);
        result.lines.push_back(ChatLine(save ? "Saved config " : "Loaded config ", chat_color::good)
            .add("\"" + name + "\"", chat_color::accent));
    } else
        result.lines.push_back(ChatLine(save ? "Could not save " : "Could not load ", chat_color::bad)
            .add("\"" + name + "\"", chat_color::accent)
            .add(": " + failure, chat_color::bad));
    return result;
}
}



inline CommandResult run_command(std::string_view line, ModuleManager& modules,
                                 const std::filesystem::path& configs) {
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.remove_suffix(1);
    if (line.size() < 2 || line.front() != command_prefix) return {};
    const auto words = detail::split(line.substr(1));
    if (words.empty()) return {};
    if (detail::equals_ignore_case(words[0], "help")) return detail::help();
    if (detail::equals_ignore_case(words[0], "config")) return detail::config(words, modules, configs);
    if (detail::equals_ignore_case(words[0], "unload")) {
        CommandResult result;
        result.handled = true;


        result.unload = true;
        return result;
    }
    CommandResult result;
    result.handled = true;
    result.lines.push_back(ChatLine("Unknown command ", chat_color::bad)
        .add("\"" + std::string(line) + "\"", chat_color::accent)
        .add(". Try ", chat_color::bad).add(".help", chat_color::accent));
    return result;
}
}
