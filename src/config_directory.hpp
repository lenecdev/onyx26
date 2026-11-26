#pragma once
#include <cstdlib>
#include <filesystem>
#include <stdexcept>

namespace onyx {
enum class ConfigPlatform { macos, windows, linux_os };



inline std::filesystem::path shared_configs_directory(ConfigPlatform platform,
        const std::filesystem::path& home, const std::filesystem::path& config_home = {}) {
    if (platform == ConfigPlatform::windows && config_home.is_absolute())
        return config_home / "Onyx" / "configs";
    if (platform == ConfigPlatform::linux_os && config_home.is_absolute())
        return config_home / "onyx" / "configs";
    if (!home.is_absolute())
        throw std::runtime_error("Cannot resolve an absolute user config directory; no Minecraft-folder fallback");
    switch (platform) {
        case ConfigPlatform::macos: return home / "Library" / "Application Support" / "Onyx" / "configs";
        case ConfigPlatform::windows: return home / "AppData" / "Roaming" / "Onyx" / "configs";
        case ConfigPlatform::linux_os: return home / ".config" / "onyx" / "configs";
    }
    throw std::runtime_error("Unsupported config platform");
}

inline std::filesystem::path shared_configs_directory() {
#ifdef _WIN32

    const auto environment = [](const wchar_t* name) {
        const wchar_t* value = _wgetenv(name);
        return value ? std::filesystem::path(value) : std::filesystem::path{};
    };
    return shared_configs_directory(ConfigPlatform::windows,
        environment(L"USERPROFILE"), environment(L"APPDATA"));
#else
    const auto environment = [](const char* name) {
        const char* value = std::getenv(name);
        return value ? std::filesystem::path(value) : std::filesystem::path{};
    };
#ifdef __APPLE__
    return shared_configs_directory(ConfigPlatform::macos, environment("HOME"));
#else
    return shared_configs_directory(ConfigPlatform::linux_os,
        environment("HOME"), environment("XDG_CONFIG_HOME"));
#endif
#endif
}
}
