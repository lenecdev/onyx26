#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx {

































enum class SkyboxQuality { Low = 0, Medium = 1, High = 2 };
inline constexpr int skybox_quality_count = 3;









enum class SkyboxStyle { Aurora = 0, Plasma = 1 };
inline constexpr int skybox_style_count = 2;

struct SkyboxQualityScale {
    int divisor = 2;




    int detail = 44;
};









inline SkyboxQualityScale skybox_quality_scale(SkyboxQuality quality, SkyboxStyle style) {




    if (style == SkyboxStyle::Plasma) {
        switch (quality) {
            case SkyboxQuality::Low: return {6, 4};
            case SkyboxQuality::High: return {4, 6};
            default: return {5, 5};
        }
    }
    switch (quality) {
        case SkyboxQuality::Low: return {4, 30};
        case SkyboxQuality::High: return {3, 48};
        default: return {4, 44};
    }
}







inline constexpr float skybox_turn = 6.283185307179586f;
inline constexpr float skybox_phase_period = skybox_turn * 64;


inline constexpr float skybox_base_rate = 0.15f;



inline constexpr float skybox_stall = 0.25f;



inline float skybox_phase(float previous, float delta, float speed) {
    float phase = std::isfinite(previous) ? previous : 0.0f;
    if (!(phase >= 0) || phase > skybox_phase_period) phase = 0.0f;
    if (!std::isfinite(delta) || delta <= 0) return phase;
    if (!std::isfinite(speed) || speed <= 0) return phase;
    const float step = std::min(delta, skybox_stall) * std::clamp(speed, 0.0f, 8.0f) * skybox_base_rate;
    phase += step;
    if (phase >= skybox_phase_period) phase = std::fmod(phase, skybox_phase_period);
    return std::isfinite(phase) ? phase : 0.0f;
}

struct SkyboxSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    int quality = static_cast<int>(SkyboxQuality::Low);
    int style = static_cast<int>(SkyboxStyle::Aurora);




    float sky_red{}, sky_green{}, sky_blue{};


    float red = 1, green = 1, blue = 1, alpha = 1;
    float brightness = 1;
    float speed = 1;
    float coverage = 0.55f;
    bool hide_clouds = true;
    SkyboxQuality kind() const {
        return quality >= 0 && quality < skybox_quality_count
            ? static_cast<SkyboxQuality>(quality) : SkyboxQuality::Medium;
    }


    SkyboxStyle look() const {
        return style >= 0 && style < skybox_style_count
            ? static_cast<SkyboxStyle>(style) : SkyboxStyle::Aurora;
    }



    bool active() const { return enabled; }



    bool hiding_clouds() const { return enabled && hide_clouds; }
};






struct SkyboxFrame {
    float inverse[16]{};
    float phase{};
    float sky_red{}, sky_green{}, sky_blue{};
    float red{}, green{}, blue{}, brightness{};
    float coverage{};
    int style = static_cast<int>(SkyboxStyle::Aurora);

    int detail = 44;
    int divisor = 2;



    bool valid() const {
        for (float value : inverse) if (!std::isfinite(value)) return false;





        for (int column = 0; column < 4; ++column) {
            float magnitude = 0;
            for (int row = 0; row < 4; ++row)
                magnitude += inverse[column * 4 + row] * inverse[column * 4 + row];
            if (!(magnitude > 1e-20f)) return false;
        }
        return std::isfinite(phase) && std::isfinite(brightness) && brightness >= 0 &&
               std::isfinite(coverage) &&
               style >= 0 && style < skybox_style_count &&
               detail > 0 && detail <= 128 && divisor > 0 && divisor <= 8;
    }
};

inline SkyboxFrame skybox_frame(const SkyboxSnapshot& sky, const float* inverse, float phase) {
    SkyboxFrame pass{};
    if (inverse) for (int i = 0; i < 16; ++i) pass.inverse[i] = inverse[i];
    pass.phase = std::isfinite(phase) ? phase : 0.0f;
    const auto channel = [](float value) {
        return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    };
    pass.sky_red = channel(sky.sky_red);
    pass.sky_green = channel(sky.sky_green);
    pass.sky_blue = channel(sky.sky_blue);
    pass.red = channel(sky.red);
    pass.green = channel(sky.green);
    pass.blue = channel(sky.blue);


    const float strength = std::isfinite(sky.brightness) ? std::clamp(sky.brightness, 0.0f, 2.0f) : 1.0f;
    pass.brightness = strength * channel(sky.alpha);
    pass.coverage = std::isfinite(sky.coverage) ? std::clamp(sky.coverage, 0.0f, 1.0f) : 0.55f;
    pass.style = static_cast<int>(sky.look());
    const auto scale = skybox_quality_scale(sky.kind(), sky.look());
    pass.detail = scale.detail;
    pass.divisor = scale.divisor;
    return pass;
}
}
