#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx {













enum class WeatherKind { None = 0, Rain = 1, Thunder = 2, Snow = 3, Fog = 4, Fall = 5 };
inline constexpr int weather_kind_count = 6;

struct WeatherSnapshot {
    bool enabled{};
    std::uint32_t epoch{};

    bool force_clear = true;
    bool instant_clear{};
    int kind{};


    float rain_strength = 0.7f;
    float rain_tilt = 12;
    float rain_wind_dir = 45;
    bool puddles = true;
    float puddle_amount = 0.5f;
    float reflections = 0.7f;
    float rain_volume = 1;


    float bolt_rate = 6;
    float thunder_volume = 1;


    float snow_strength = 0.6f;
    bool blizzard{};
    float wind = 0.6f;
    float snow_wind_dir = 90;
    float wind_volume = 0.8f;


    float fog_density = 0.5f;
    float fog_height = 8;
    float fog_speed = 0.6f;
    float fog_scale = 1;
    float fog_red = 0.82f, fog_green = 0.85f, fog_blue = 0.9f;

    WeatherKind weather() const {
        return kind >= 0 && kind < weather_kind_count ? static_cast<WeatherKind>(kind) : WeatherKind::None;
    }


    bool clearing() const { return enabled && force_clear; }

    WeatherKind active() const { return enabled ? weather() : WeatherKind::None; }
    bool raining() const {
        const auto running = active();
        return running == WeatherKind::Rain || running == WeatherKind::Thunder;
    }
};



inline constexpr int ambience_flag_rebuild = 1;




inline constexpr int ambience_flag_clear = 2;
}
