#pragma once
#include "../ambience_policy.hpp"
#include "heightfield.hpp"
#include "lightning.hpp"
#include "onyx/api.h"
#include "rain.hpp"
#include "snow.hpp"
#include "weather_policy.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace onyx::weather {

struct Camera {
    std::array<float, 16> view_projection{};
    double x{}, y{}, z{};
    double feet_x{}, feet_y{}, feet_z{};
    bool on_ground{};
    std::uint64_t world{};
    bool submerged{};
    float horizon[3]{0.7f, 0.8f, 1.0f};
};
inline constexpr int camera_values = 28;

inline bool read_camera(const double* values, int count, Camera& camera) {
    if (!values || count < camera_values) return false;
    for (int i = 0; i < camera_values; ++i)
        if (!std::isfinite(values[i])) return false;
    for (int i = 0; i < 16; ++i) camera.view_projection[i] = static_cast<float>(values[i]);
    camera.x = values[16]; camera.y = values[17]; camera.z = values[18];
    camera.feet_x = values[19]; camera.feet_y = values[20]; camera.feet_z = values[21];
    camera.on_ground = values[22] != 0;
    camera.world = static_cast<std::uint64_t>(static_cast<std::int64_t>(values[23]));
    camera.submerged = values[24] != 0;
    for (int i = 0; i < 3; ++i) camera.horizon[i] = std::clamp(static_cast<float>(values[25 + i]), 0.0f, 1.0f);
    return true;
}


inline bool invert(const std::array<float, 16>& m, float (&out)[16]) {
    double inv[16];
    const double a[16]{m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7],
                       m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]};
    inv[0] = a[5]*a[10]*a[15] - a[5]*a[11]*a[14] - a[9]*a[6]*a[15] + a[9]*a[7]*a[14] + a[13]*a[6]*a[11] - a[13]*a[7]*a[10];
    inv[4] = -a[4]*a[10]*a[15] + a[4]*a[11]*a[14] + a[8]*a[6]*a[15] - a[8]*a[7]*a[14] - a[12]*a[6]*a[11] + a[12]*a[7]*a[10];
    inv[8] = a[4]*a[9]*a[15] - a[4]*a[11]*a[13] - a[8]*a[5]*a[15] + a[8]*a[7]*a[13] + a[12]*a[5]*a[11] - a[12]*a[7]*a[9];
    inv[12] = -a[4]*a[9]*a[14] + a[4]*a[10]*a[13] + a[8]*a[5]*a[14] - a[8]*a[6]*a[13] - a[12]*a[5]*a[10] + a[12]*a[6]*a[9];
    inv[1] = -a[1]*a[10]*a[15] + a[1]*a[11]*a[14] + a[9]*a[2]*a[15] - a[9]*a[3]*a[14] - a[13]*a[2]*a[11] + a[13]*a[3]*a[10];
    inv[5] = a[0]*a[10]*a[15] - a[0]*a[11]*a[14] - a[8]*a[2]*a[15] + a[8]*a[3]*a[14] + a[12]*a[2]*a[11] - a[12]*a[3]*a[10];
    inv[9] = -a[0]*a[9]*a[15] + a[0]*a[11]*a[13] + a[8]*a[1]*a[15] - a[8]*a[3]*a[13] - a[12]*a[1]*a[11] + a[12]*a[3]*a[9];
    inv[13] = a[0]*a[9]*a[14] - a[0]*a[10]*a[13] - a[8]*a[1]*a[14] + a[8]*a[2]*a[13] + a[12]*a[1]*a[10] - a[12]*a[2]*a[9];
    inv[2] = a[1]*a[6]*a[15] - a[1]*a[7]*a[14] - a[5]*a[2]*a[15] + a[5]*a[3]*a[14] + a[13]*a[2]*a[7] - a[13]*a[3]*a[6];
    inv[6] = -a[0]*a[6]*a[15] + a[0]*a[7]*a[14] + a[4]*a[2]*a[15] - a[4]*a[3]*a[14] - a[12]*a[2]*a[7] + a[12]*a[3]*a[6];
    inv[10] = a[0]*a[5]*a[15] - a[0]*a[7]*a[13] - a[4]*a[1]*a[15] + a[4]*a[3]*a[13] + a[12]*a[1]*a[7] - a[12]*a[3]*a[5];
    inv[14] = -a[0]*a[5]*a[14] + a[0]*a[6]*a[13] + a[4]*a[1]*a[14] - a[4]*a[2]*a[13] - a[12]*a[1]*a[6] + a[12]*a[2]*a[5];
    inv[3] = -a[1]*a[6]*a[11] + a[1]*a[7]*a[10] + a[5]*a[2]*a[11] - a[5]*a[3]*a[10] - a[9]*a[2]*a[7] + a[9]*a[3]*a[6];
    inv[7] = a[0]*a[6]*a[11] - a[0]*a[7]*a[10] - a[4]*a[2]*a[11] + a[4]*a[3]*a[10] + a[8]*a[2]*a[7] - a[8]*a[3]*a[6];
    inv[11] = -a[0]*a[5]*a[11] + a[0]*a[7]*a[9] + a[4]*a[1]*a[11] - a[4]*a[3]*a[9] - a[8]*a[1]*a[7] + a[8]*a[3]*a[5];
    inv[15] = a[0]*a[5]*a[10] - a[0]*a[6]*a[9] - a[4]*a[1]*a[10] + a[4]*a[2]*a[9] + a[8]*a[1]*a[6] - a[8]*a[2]*a[5];
    const double determinant = a[0]*inv[0] + a[1]*inv[4] + a[2]*inv[8] + a[3]*inv[12];
    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-30) return false;
    for (int i = 0; i < 16; ++i) out[i] = static_cast<float>(inv[i] / determinant);
    return true;
}


inline double wrap(double value, double period) {
    const double r = std::fmod(value, period);
    return r < 0 ? r + period : r;
}


inline constexpr double camera_period = 4096;
inline constexpr double seconds_period = 3600;
inline constexpr float splash_life = 0.3f;

inline constexpr int item_capacity = 8192;



inline float overcast_target(const WeatherSnapshot& weather) {
    const auto unit = [](float v) { return std::clamp(std::isfinite(v) ? v : 0.0f, 0.0f, 1.0f); };
    switch (weather.active()) {
        case WeatherKind::Rain: return 0.3f + 0.35f * unit(weather.rain_strength);
        case WeatherKind::Thunder: return 0.45f + 0.35f * unit(weather.rain_strength);
        case WeatherKind::Snow: return 0.25f + 0.3f * unit(weather.snow_strength) + (weather.blizzard ? 0.15f : 0.0f);
        case WeatherKind::Fog: return 0.2f * unit(weather.fog_density);
        default: return 0;
    }
}








inline bool apply_weather_light(float overcast, float flash, AmbienceLight& light) {
    const bool clouded = std::isfinite(overcast) && overcast > 0.001f;
    const bool flashing = std::isfinite(flash) && flash > 0.001f;
    if (!clouded && !flashing) return false;
    if (clouded) {
        const float o = std::clamp(overcast, 0.0f, 1.0f);
        if (std::isfinite(light.sky_factor)) light.sky_factor *= 1 - 0.45f * o;
        const float grey = (light.sky_red + light.sky_green + light.sky_blue) / 3;
        const auto drain = [&](float& channel) {
            if (std::isfinite(channel) && std::isfinite(grey)) channel += (grey - channel) * 0.5f * o;
        };
        drain(light.sky_red); drain(light.sky_green); drain(light.sky_blue);
    }
    if (flashing) {
        const float f = std::clamp(flash, 0.0f, 1.0f);
        const auto toward = [f](float& channel, float white) {
            channel = std::isfinite(channel) ? channel + (white - channel) * f : white;
        };
        toward(light.sky_red, 0.85f); toward(light.sky_green, 0.88f); toward(light.sky_blue, 1.0f);
        light.sky_factor = std::max(std::isfinite(light.sky_factor) ? light.sky_factor : 0.0f, f);
        const float floor = 0.3f * f;
        light.ambient_red = std::max(std::isfinite(light.ambient_red) ? light.ambient_red : 0.0f, floor);
        light.ambient_green = std::max(std::isfinite(light.ambient_green) ? light.ambient_green : 0.0f, floor);
        light.ambient_blue = std::max(std::isfinite(light.ambient_blue) ? light.ambient_blue : 0.0f, floor * 1.1f);
    }
    return true;
}


struct GameSound { int id{}; double x{}, y{}, z{}; float volume{}, pitch{}; };



class Runtime {
    Heightfield field_;
    RainVoice rain_voice_;
    Storm storm_;
    Gusts gusts_;
    Random random_;
    float wetness_{}, overcast_{}, flash_{}, cover_{}, fog_{}, snowfall_{};
    std::vector<float> items_;
    std::vector<Thunder> thunder_;
    double drift_[3]{};
    double seconds_{};
    WeatherKind previous_kind_=WeatherKind::None;
public:
    const Heightfield& field() const { return field_; }
    float wetness() const { return wetness_; }
    float overcast() const { return overcast_; }
    float flash() const { return flash_; }
    float gust() const { return gusts_.value(); }
    float cover() const { return cover_; }

    float snowfall() const { return snowfall_; }
    const std::vector<float>& items() const { return items_; }
    void forget() {
        field_.forget();
        previous_kind_=WeatherKind::None;
        clear_effects();
    }
    void clear_effects() {
        rain_voice_.forget();
        storm_.forget();
        items_.clear();
        thunder_.clear();
        gusts_.forget();
        wetness_ = overcast_ = flash_ = cover_ = fog_ = snowfall_ = 0;
        drift_[0] = drift_[1] = drift_[2] = 0;
    }


    bool busy(const WeatherSnapshot& weather) const {
        return weather.active() != WeatherKind::None || wetness_ > 0.001f || overcast_ > 0.001f
            || cover_ > 0.001f || fog_ > 0.001f || snowfall_ > 0.001f
            || !storm_.quiet();
    }

    FieldRequest place(const Camera& camera) { return field_.advance(camera.feet_x, camera.feet_z, camera.world); }
    void store(const FieldRequest& request, const int* values) { field_.store(request, values); }



    bool advance(const WeatherSnapshot& weather, const Camera& camera, float delta,
                 std::uint32_t width, std::uint32_t height, float m22, float m32, OnyxWeatherFrame& out) {
        const auto kind=weather.active();
        if(weather.instant_clear && kind!=previous_kind_)clear_effects();
        previous_kind_=kind;
        if (!std::isfinite(delta) || delta < 0) delta = 0;
        delta = std::min(delta, ambience_stall);
        seconds_ = wrap(seconds_ + delta, seconds_period);
        const bool raining = weather.raining();
        const float strength = std::clamp(weather.rain_strength, 0.0f, 1.0f);
        wetness_ = advance_wetness(wetness_, raining, strength, delta);
        const float cloud = overcast_target(weather);
        const float clearing = 1.0f / 6.0f;
        overcast_ = cloud > overcast_ ? std::min(cloud, overcast_ + clearing * delta)
                                      : std::max(cloud, overcast_ - clearing * delta);
        const bool snowing = weather.active() == WeatherKind::Snow;

        const bool fogging = weather.active() == WeatherKind::Fog;
        fog_ = std::clamp(fog_ + (fogging ? delta / 4 : -delta / 5), 0.0f, 1.0f);
        snowfall_ = std::clamp(snowfall_ + (snowing ? delta / 4 : -delta / 4), 0.0f, 1.0f);
        const float gust = gusts_.advance(delta, random_);
        cover_ = advance_cover(cover_, snowing, std::clamp(weather.snow_strength, 0.0f, 1.0f), delta);
        const RainMotion motion = snowing ? snow_motion(weather, gust) : rain_motion(weather);
        drift_[0] = wrap(drift_[0] + motion.x * delta, rain_box);
        drift_[1] = wrap(drift_[1] + motion.y * delta, rain_box_height);
        drift_[2] = wrap(drift_[2] + motion.z * delta, rain_box);
        storm_.advance(weather, delta, random_, [this](const Thunder& thunder) { thunder_.push_back(thunder); });
        float bearing = 0, distance = 0;
        flash_ = storm_.flash(bearing, distance);
        items_.clear();
        const int bolts = storm_.segments(items_);
        if (!busy(weather)) return false;

        out = {};
        for (int i = 0; i < 16; ++i) out.view_projection[i] = camera.view_projection[i];
        if (!invert(camera.view_projection, out.inverse)) return false;
        out.camera[0] = static_cast<float>(wrap(camera.x, camera_period));
        out.camera[1] = static_cast<float>(camera.y);
        out.camera[2] = static_cast<float>(wrap(camera.z, camera_period));
        out.camera[3] = static_cast<float>(seconds_);
        out.screen[0] = static_cast<float>(width);
        out.screen[1] = static_cast<float>(height);
        out.screen[2] = width ? 1.0f / static_cast<float>(width) : 0.0f;
        out.screen[3] = height ? 1.0f / static_cast<float>(height) : 0.0f;
        out.rain[0] = raining ? strength : 0.0f;
        out.rain[1] = wetness_;
        out.rain[2] = weather.puddles ? std::clamp(weather.puddle_amount, 0.0f, 1.0f) : 0.0f;
        out.rain[3] = std::clamp(weather.reflections, 0.0f, 1.0f);
        out.motion[0] = motion.x; out.motion[1] = motion.y; out.motion[2] = motion.z;


        out.motion[3] = snowing ? 0.0f
            : std::sqrt(motion.x * motion.x + motion.y * motion.y + motion.z * motion.z) * 0.1f;
        out.phase[0] = static_cast<float>(wrap(drift_[0] - camera.x, rain_box));
        out.phase[1] = static_cast<float>(wrap(drift_[1] - camera.y, rain_box_height));
        out.phase[2] = static_cast<float>(wrap(drift_[2] - camera.z, rain_box));
        out.phase[3] = splash_life;
        out.depth[0] = m22;
        out.depth[1] = m32;

        const bool falling = raining && !camera.submerged;
        out.depth[2] = falling ? static_cast<float>(rain_drop_count(strength)) : 0.0f;
        out.depth[3] = falling ? static_cast<float>(rain_splash_count(strength)) : 0.0f;
        out.field[0] = field_.origin_x() - static_cast<std::int32_t>(std::floor(camera.x));
        out.field[1] = field_.origin_z() - static_cast<std::int32_t>(std::floor(camera.z));
        out.field[2] = field_size;
        out.field[3] = field_.placed() ? 1 : 0;
        out.sky[0] = camera.horizon[0]; out.sky[1] = camera.horizon[1]; out.sky[2] = camera.horizon[2];
        out.sky[3] = overcast_;
        out.extra[0] = static_cast<float>(weather.active());
        out.extra[1] = std::clamp(flash_, 0.0f, 1.0f);
        out.extra[2] = bearing;
        out.extra[3] = distance;
        out.counts[0] = static_cast<float>(bolts);
        out.counts[1] = snowing && !camera.submerged ? static_cast<float>(snow_flake_count(weather)) : 0.0f;
        out.counts[2] = 0;
        out.counts[3] = cover_;
        out.fog[0] = std::clamp(weather.fog_density, 0.0f, 1.0f);
        out.fog[1] = std::clamp(weather.fog_height, 1.0f, 64.0f);
        out.fog[2] = 0.3f + 4.5f * std::clamp(weather.fog_speed, 0.0f, 1.0f);
        out.fog[3] = std::clamp(weather.fog_scale, 0.25f, 4.0f);
        out.fog_color[0] = weather.fog_red; out.fog_color[1] = weather.fog_green;
        out.fog_color[2] = weather.fog_blue;
        out.fog_color[3] = fog_;
        if (raining) {
            out.haze[0] = strength * 0.6f;
            out.haze[1] = 70;
        } else if (snowing) {
            snow_haze(weather, gust, out.haze[0], out.haze[1]);
        }
        return true;
    }

    static bool falling(const OnyxWeatherFrame& frame) {
        return frame.depth[2] > 0 || frame.depth[3] > 0 || frame.counts[0] > 0 || frame.counts[1] > 0
            || frame.extra[1] > 0.001f;
    }








    void thunder(const WeatherSnapshot& weather, const Camera& camera, std::vector<GameSound>& out) {
        const float volume = std::clamp(weather.thunder_volume, 0.0f, 1.0f);
        for (const auto& thunder : thunder_) {
            if (volume <= 0) continue;
            const double x = camera.feet_x - std::sin(thunder.azimuth) * 2;
            const double z = camera.feet_z + std::cos(thunder.azimuth) * 2;
            const double y = camera.feet_y + 1.6;
            const float far = std::clamp(thunder.distance / 1200.0f, 0.0f, 1.0f);
            if (thunder.impact)
                out.push_back({3, x, y, z, volume * 0.9f, random_.range(0.5f, 0.7f)});
            else
                out.push_back({2, x, y, z, volume * (1.0f - 0.6f * far),
                               random_.range(0.92f, 1.05f) * (1.0f - 0.35f * far)});
        }
        thunder_.clear();
    }

    std::optional<RainSound> rain_sound(const WeatherSnapshot& weather, const Camera& camera, float delta) {
        return rain_voice_.advance(weather, field_, camera.feet_x, camera.feet_y + 1.62, camera.feet_z,
                                   delta, random_);
    }
};
}
