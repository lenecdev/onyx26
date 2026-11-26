#pragma once
#include "rain.hpp"
#include "weather_policy.hpp"
#include <algorithm>
#include <cmath>

namespace onyx::weather {








inline constexpr float snow_fall_speed = 1.25f;
inline constexpr int snow_flakes_max = 20000;

inline constexpr float blizzard_speed = 17;

class Gusts {
    float value_ = 0.6f, target_ = 0.6f, until_{};
public:
    float value() const { return value_; }
    void forget() { value_ = target_ = 0.6f; until_ = 0; }



    float advance(float delta, Random& random) {
        if (!std::isfinite(delta) || delta <= 0) return value_;
        until_ -= delta;
        if (until_ <= 0) {
            until_ = random.range(0.7f, 2.6f);
            target_ = random.unit() < 0.125f ? random.range(1.2f, 1.55f) : random.range(0.35f, 0.95f);
        }
        const float rate = target_ > value_ ? 1.6f : 0.7f;
        value_ += (target_ - value_) * std::min(1.0f, rate * delta);
        return value_;
    }
};



inline RainMotion snow_motion(const WeatherSnapshot& weather, float gust) {
    const float bearing = (std::isfinite(weather.snow_wind_dir) ? weather.snow_wind_dir : 0.0f) * 0.017453292f;
    const float wind = std::clamp(std::isfinite(weather.wind) ? weather.wind : 0.0f, 0.0f, 1.0f);
    const float sideways = weather.blizzard ? blizzard_speed * wind * gust : 0.5f;
    const float fall = weather.blizzard ? snow_fall_speed * 1.6f : snow_fall_speed;
    return {-std::sin(bearing) * sideways, -fall, std::cos(bearing) * sideways};
}

inline int snow_flake_count(const WeatherSnapshot& weather) {
    const float s = std::clamp(std::isfinite(weather.snow_strength) ? weather.snow_strength : 0.0f, 0.0f, 1.0f);
    float count = 2200 + 9800 * std::pow(s, 1.5f);
    if (weather.blizzard) count += 8000 * std::clamp(weather.wind, 0.0f, 1.0f);
    return std::min(snow_flakes_max, static_cast<int>(std::lround(count)));
}




inline void snow_haze(const WeatherSnapshot& weather, float gust, float& amount, float& distance) {
    const float s = std::clamp(weather.snow_strength, 0.0f, 1.0f);
    amount = 0.2f + 0.25f * s;
    distance = 90;
    if (!weather.blizzard) return;
    const float wind = std::clamp(weather.wind, 0.0f, 1.0f);
    amount = std::min(0.92f, amount + 0.55f * wind * std::clamp(gust, 0.0f, 1.5f));
    distance = 60 - 42 * wind * std::clamp(gust, 0.0f, 1.2f);
}





inline bool whiten_fog(float amount, float& red, float& green, float& blue) {
    if (!std::isfinite(amount) || amount <= 0.001f) return false;
    if (!std::isfinite(red) || !std::isfinite(green) || !std::isfinite(blue)) return false;
    const float a = std::clamp(amount, 0.0f, 1.0f);
    const float light = 0.2126f * red + 0.7152f * green + 0.0722f * blue;

    red += (light * 0.97f - red) * a;
    green += (light * 0.99f - green) * a;
    blue += (light * 1.06f - blue) * a;
    return true;
}




inline float advance_cover(float cover, bool snowing, float strength, float delta) {
    if (!std::isfinite(cover)) cover = 0;
    if (!std::isfinite(delta) || delta <= 0) return std::clamp(cover, 0.0f, 1.0f);
    const float s = std::clamp(std::isfinite(strength) ? strength : 0.0f, 0.0f, 1.0f);
    if (snowing) cover += delta * (0.4f + 0.6f * s) / 50;
    else cover -= delta / 120;
    return std::clamp(cover, 0.0f, 1.0f);
}
}
