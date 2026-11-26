#pragma once
#include "onyx/api.h"
#include "modules/shaders.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace onyx {


inline constexpr int shaders_frame_values = 44;

inline constexpr int shaders_max_lights = 64;


inline constexpr int shaders_glow_values = 7;

inline float shaders_smoothstep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}




inline bool shaders_record(const double* frame, int count, float m22, float m32,
                           const ShadersSnapshot& settings, OnyxShaders& out) {
    if (!frame || count < shaders_frame_values) return false;
    for (int i = 0; i < shaders_frame_values; ++i)
        if (!std::isfinite(frame[i])) return false;
    out = {};
    out.struct_size = sizeof(OnyxShaders);
    out.m00 = static_cast<float>(frame[28]);
    out.m11 = static_cast<float>(frame[29]);
    out.m22 = m22;
    out.m32 = m32;
    const float sun[3]{static_cast<float>(frame[30]), static_cast<float>(frame[31]),
                       static_cast<float>(frame[32])};
    const bool overworld = frame[33] == 1;
    const float clear_sky = std::clamp(static_cast<float>(frame[34]), 0.0f, 1.0f);
    const float rain = std::clamp(static_cast<float>(frame[35]), 0.0f, 1.0f);
    const bool submerged = frame[24] != 0;

    out.daylight = overworld ? shaders_smoothstep(-0.05f, 0.3f, sun[1]) : 0.0f;


    const float high = shaders_smoothstep(0.0f, 0.5f, sun[1]);
    float light[3]{1.0f, 0.5f + 0.43f * high, 0.25f + 0.57f * high};
    const float glow = std::clamp(static_cast<float>(frame[39]), 0.0f, 1.0f) * 0.6f;
    for (int i = 0; i < 3; ++i)
        light[i] += (std::clamp(static_cast<float>(frame[36 + i]), 0.0f, 1.0f) - light[i]) * glow;
    out.sun_red = light[0]; out.sun_green = light[1]; out.sun_blue = light[2];

    float clip[4]{};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 3; ++column)
            clip[row] += static_cast<float>(frame[column * 4 + row]) * sun[column];
    float onscreen = 0;
    if (clip[3] > 1e-4f) {
        out.sun_u = clip[0] / clip[3] * 0.5f + 0.5f;
        out.sun_v = clip[1] / clip[3] * 0.5f + 0.5f;
        const float outside = std::max({-out.sun_u, out.sun_u - 1, -out.sun_v, out.sun_v - 1, 0.0f});
        onscreen = 1 - shaders_smoothstep(0.15f, 0.6f, outside);
    }
    out.rays = overworld && !submerged
        ? settings.rays * out.daylight * clear_sky * (1 - rain) * onscreen : 0.0f;
    out.fog_red = static_cast<float>(std::clamp(frame[25], 0.0, 1.0));
    out.fog_green = static_cast<float>(std::clamp(frame[26], 0.0, 1.0));
    out.fog_blue = static_cast<float>(std::clamp(frame[27], 0.0, 1.0));
    out.submerged = submerged ? 1.0f : 0.0f;
    out.preset = settings.preset;
    out.occlusion = settings.occlusion;
    out.bloom = settings.bloom;
    out.exposure = settings.exposure;
    out.saturation = settings.saturation;
    out.contrast = settings.contrast;
    out.warmth = settings.warmth;
    out.haze = settings.haze;
    out.vignette = settings.vignette;
    out.visibility = std::clamp(settings.visibility, 0.0f, 1.0f);
    out.grade = settings.grade ? 1 : 0;
    for (int i = 0; i < 16; ++i) out.view_projection[i] = static_cast<float>(frame[i]);
    for (int i = 0; i < 3; ++i) out.camera[i] = frame[16 + i];
    out.target_radius = settings.target.radius;
    out.jump_radius = settings.jump.radius;
    out.block_radius = settings.block.radius;
    out.light_tint = std::clamp(settings.light_tint, 0.0f, 1.0f);
    return true;
}





class ShaderLightFader {
public:
    static constexpr float fade_seconds = 0.3f;
private:
    struct Glowing {
        int64_t id{};
        double x{}, y{}, z{};
        float red{}, green{}, blue{};
        float width{}, height{};
        float fade{};
        bool seen{};
    };
    std::vector<Glowing> glowing_;
    float target_{}, glow_{}, jump_{}, self_{}, block_{}, detached_{};

    static float approach(float value, float goal, float delta) {
        const float step = delta / fade_seconds;
        return goal > value ? std::min(goal, value + step) : std::max(goal, value - step);
    }
    static float eased(float value) {
        const float t = std::clamp(value, 0.0f, 1.0f);
        return t * t * (3 - 2 * t);
    }
public:
    void forget() { *this = {}; }



    void advance(const double* frame, const double* glow, int glow_count, const ShadersSnapshot& settings,
                 float delta, OnyxShaders& out, std::vector<OnyxShaderLight>& lights) {
        delta = std::isfinite(delta) ? std::clamp(delta, 0.0f, 0.25f) : 0.0f;
        target_ = approach(target_, settings.target.on ? 1.0f : 0.0f, delta);
        glow_ = approach(glow_, settings.glow.on ? 1.0f : 0.0f, delta);
        jump_ = approach(jump_, settings.jump.on ? 1.0f : 0.0f, delta);
        self_ = approach(self_, settings.self.on ? 1.0f : 0.0f, delta);
        block_ = approach(block_, settings.block.on ? 1.0f : 0.0f, delta);
        detached_ = approach(detached_, frame[43] != 0 ? 1.0f : 0.0f, delta);

        out.target_intensity = settings.target.strength * eased(target_);
        out.jump_intensity = settings.jump.strength * eased(jump_);
        out.block_intensity = settings.block.strength * eased(block_);
        const double camera[3]{frame[16], frame[17], frame[18]};
        const auto room = [&] { return static_cast<int>(lights.size()) < shaders_max_lights; };


        if (self_ > 0 && room()) {
            const float blend = eased(detached_);
            OnyxShaderLight self{};
            self.x = static_cast<float>(frame[40]) * blend;
            self.y = -0.35f + (static_cast<float>(frame[41]) + 0.35f) * blend;
            self.z = static_cast<float>(frame[42]) * blend;
            self.radius = settings.self.radius;
            self.red = settings.self_red; self.green = settings.self_green; self.blue = settings.self_blue;
            self.intensity = settings.self.strength * eased(self_);
            lights.push_back(self);
        }


        for (auto& entity : glowing_) entity.seen = false;
        for (int i = 0; i < glow_count; ++i) {
            const double* at = glow + i * shaders_glow_values;
            bool finite = true;
            for (int k = 0; k < shaders_glow_values; ++k) finite = finite && std::isfinite(at[k]);
            if (!finite) continue;
            const auto id = static_cast<int64_t>(at[4]);
            auto found = std::find_if(glowing_.begin(), glowing_.end(),
                                      [&](const Glowing& entity) { return entity.id == id; });
            if (found == glowing_.end()) {
                glowing_.push_back({});
                found = glowing_.end() - 1;
                found->id = id;
            }
            const auto rgb = static_cast<unsigned>(at[3]);
            found->x = at[0]; found->y = at[1]; found->z = at[2];
            found->red = static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f;
            found->green = static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f;
            found->blue = static_cast<float>(rgb & 0xFFu) / 255.0f;
            found->width = std::clamp(static_cast<float>(at[5]), 0.1f, 8.0f);
            found->height = std::clamp(static_cast<float>(at[6]), 0.1f, 16.0f);
            found->seen = true;
        }
        for (auto& entity : glowing_) entity.fade = approach(entity.fade, entity.seen ? 1.0f : 0.0f, delta);
        std::erase_if(glowing_, [](const Glowing& entity) { return !entity.seen && entity.fade <= 0; });
        const float glow_strength = settings.glow.strength * settings.glow_gain * eased(glow_);
        if (!(glow_strength > 0)) return;
        for (const auto& entity : glowing_) {
            if (!room()) break;
            OnyxShaderLight light{};


            light.body = entity.width * 0.5f;
            light.span = std::max(entity.height * 0.5f - light.body, 0.0f);
            light.x = static_cast<float>(entity.x - camera[0]);
            light.y = static_cast<float>(entity.y + entity.height * 0.5 - camera[1]);
            light.z = static_cast<float>(entity.z - camera[2]);

            if (light.x * light.x + light.y * light.y + light.z * light.z > 128.0f * 128.0f) continue;
            light.radius = settings.glow_spread;
            light.red = entity.red; light.green = entity.green; light.blue = entity.blue;
            light.intensity = glow_strength * eased(entity.fade);
            if (light.intensity > 0) lights.push_back(light);
        }
    }
};
}
