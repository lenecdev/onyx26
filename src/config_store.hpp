#pragma once
#include "modules/config.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace onyx {







inline constexpr std::string_view config_extension = ".txt";


inline constexpr std::string_view last_config_file = "last-used";



inline bool valid_config_name(std::string_view name) {
    if (name.empty() || name.size() > 32) return false;
    for (char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return false;
    return true;
}

inline std::filesystem::path config_file(const std::filesystem::path& configs, std::string_view name) {
    return configs / (std::string(name) + std::string(config_extension));
}

inline bool ensure_directory(const std::filesystem::path& configs, std::string& error) {
    std::error_code code;
    std::filesystem::create_directories(configs, code);
    if (code || !std::filesystem::is_directory(configs)) {
        error = code ? code.message() : "not a directory";
        return false;
    }
    return true;
}




inline std::vector<std::string> list_configs(const std::filesystem::path& configs) {
    std::vector<std::string> names;
    std::error_code code;
    for (const auto& entry : std::filesystem::directory_iterator(configs, code))
        if (entry.is_regular_file(code) && entry.path().extension() == config_extension)
            names.push_back(entry.path().stem().string());
    std::sort(names.begin(), names.end());
    return names;
}

inline bool config_exists(const std::filesystem::path& configs, std::string_view name) {
    std::error_code code;
    return valid_config_name(name) && std::filesystem::is_regular_file(config_file(configs, name), code);
}

inline std::string save_config(const std::filesystem::path& configs, std::string_view name,
                               const ModuleManager& modules) {
    if (!valid_config_name(name)) return "Config names use letters, digits, - and _ (max 32 characters).";
    std::string error;
    if (!ensure_directory(configs, error)) return "Cannot create the configs folder: " + error;
    std::ofstream out(config_file(configs, name), std::ios::binary | std::ios::trunc);
    const std::string text = serialize_config(modules);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    return out.fail() ? "Could not write the file" : std::string{};
}

inline std::string load_config(const std::filesystem::path& configs, std::string_view name,
                               ModuleManager& modules) {
    if (!valid_config_name(name)) return "Config names use letters, digits, - and _ (max 32 characters).";
    std::ifstream in(config_file(configs, name), std::ios::binary);
    if (!in) return "No config named \"" + std::string(name) + "\"";
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) return "Could not read the file";
    return apply_config(modules, text);
}



inline std::string delete_config(const std::filesystem::path& configs, std::string_view name) {
    if (!valid_config_name(name)) return "Config names use letters, digits, - and _ (max 32 characters).";
    std::error_code code;
    if (!std::filesystem::remove(config_file(configs, name), code))
        return code ? "Could not delete: " + code.message() : "No config named \"" + std::string(name) + "\"";
    return {};
}




inline std::string rename_config(const std::filesystem::path& configs, std::string_view from,
                                 std::string_view to) {
    if (!valid_config_name(from) || !valid_config_name(to))
        return "Config names use letters, digits, - and _ (max 32 characters).";
    if (from == to) return {};
    std::error_code code;
    if (!std::filesystem::is_regular_file(config_file(configs, from), code))
        return "No config named \"" + std::string(from) + "\"";
    if (std::filesystem::exists(config_file(configs, to), code))
        return "\"" + std::string(to) + "\" already exists";
    std::filesystem::rename(config_file(configs, from), config_file(configs, to), code);
    return code ? "Could not rename: " + code.message() : std::string{};
}



inline void write_last_config(const std::filesystem::path& configs, std::string_view name) {
    if (!valid_config_name(name)) return;
    std::error_code code;
    std::filesystem::create_directories(configs, code);
    std::ofstream out(configs / std::filesystem::path(last_config_file), std::ios::binary | std::ios::trunc);
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
}



inline std::string read_last_config(const std::filesystem::path& configs) {
    std::ifstream in(configs / std::filesystem::path(last_config_file), std::ios::binary);
    if (!in) return {};
    std::string name{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    while (!name.empty() && (name.back() == '\n' || name.back() == '\r' || name.back() == ' ' || name.back() == '\t'))
        name.pop_back();
    if (!valid_config_name(name) || !config_exists(configs, name)) return {};
    return name;
}
}
