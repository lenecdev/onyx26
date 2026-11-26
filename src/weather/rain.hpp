#pragma once
#include "heightfield.hpp"
#include "weather_policy.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace onyx::weather {


struct Random {
    std::uint64_t state = 0x9E3779B97F4A7C15ull;
    std::uint32_t next() {
        state ^= state << 13; state ^= state >> 7; state ^= state << 17;
        return static_cast<std::uint32_t>(state >> 16);
    }
    float unit() { return static_cast<float>(next() & 0xFFFFFF) / static_cast<float>(0x1000000); }
    float range(float low, float high) { return low + (high - low) * unit(); }
};



inline constexpr float rain_fall_speed = 9.5f;




inline constexpr float rain_box = 32;
inline constexpr float rain_box_height = 32;
inline constexpr int rain_drops_max = 12000;
inline constexpr int rain_splashes_max = 900;




struct RainMotion { float x{}, y{}, z{}; };
inline RainMotion rain_motion(const WeatherSnapshot& weather) {
    const float tilt = std::clamp(std::isfinite(weather.rain_tilt) ? weather.rain_tilt : 0.0f, -60.0f, 60.0f);
    const float bearing = (std::isfinite(weather.rain_wind_dir) ? weather.rain_wind_dir : 0.0f) * 0.017453292f;
    const float sideways = std::tan(tilt * 0.017453292f) * rain_fall_speed;
    return {-std::sin(bearing) * sideways, -rain_fall_speed, std::cos(bearing) * sideways};
}



inline int rain_drop_count(float strength) {
    const float s = std::clamp(std::isfinite(strength) ? strength : 0.0f, 0.0f, 1.0f);
    return static_cast<int>(std::lround(rain_drops_max * (0.08f + 0.92f * s * s)));
}
inline int rain_splash_count(float strength) {
    const float s = std::clamp(std::isfinite(strength) ? strength : 0.0f, 0.0f, 1.0f);
    return static_cast<int>(std::lround(rain_splashes_max * s));
}




inline constexpr float wetting_seconds = 20;
inline constexpr float drying_seconds = 60;
inline float advance_wetness(float wetness, bool raining, float strength, float delta) {
    if (!std::isfinite(wetness)) wetness = 0;
    if (!std::isfinite(delta) || delta <= 0) return std::clamp(wetness, 0.0f, 1.0f);
    const float target = raining ? std::clamp(0.35f + 0.65f * strength, 0.0f, 1.0f) : 0.0f;
    const float rate = 1.0f / (target > wetness ? wetting_seconds : drying_seconds);
    if (target > wetness) wetness = std::min(target, wetness + rate * delta);
    else wetness = std::max(target, wetness - rate * delta);
    return std::clamp(wetness, 0.0f, 1.0f);
}


struct RainSound { bool above{}; double x{}, y{}, z{}; float volume{}, pitch{}; };






class RainVoice {
    float until_{};
public:
    void forget() { until_ = 0; }
    std::optional<RainSound> advance(const WeatherSnapshot& weather, const Heightfield& field,
                                     double x, double y, double z, float delta, Random& random) {
        if (!weather.raining() || !field.placed()) { until_ = 0; return std::nullopt; }
        if (std::isfinite(delta) && delta > 0) until_ -= std::min(delta, 0.25f);
        if (until_ > 0) return std::nullopt;
        until_ = random.range(0.1f, 0.3f);
        const float strength = std::clamp(weather.rain_strength, 0.0f, 1.0f);
        const float volume = std::clamp(weather.rain_volume, 0.0f, 1.0f) * (0.4f + 0.6f * strength);
        if (volume <= 0) return std::nullopt;


        for (int attempt = 0; attempt < 10; ++attempt) {
            const int cx = static_cast<int>(std::floor(x)) + static_cast<int>(random.range(-10, 11));
            const int cz = static_cast<int>(std::floor(z)) + static_cast<int>(random.range(-10, 11));
            const float top = field.at(cx, cz);
            if (top == field_unknown) continue;
            if (top < y - 10 || top > y + 24) continue;
            const bool above = top > y + 1;
            return RainSound{above, cx + 0.5, top, cz + 0.5,
                             (above ? 0.1f : 0.2f) * volume, above ? 0.5f : 1.0f};
        }
        return std::nullopt;
    }
};
}
