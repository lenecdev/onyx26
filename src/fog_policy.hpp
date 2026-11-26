#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx {



enum class FogMode { Vanilla = 0, Blur = 1, Disabled = 2 };
inline constexpr int fog_mode_count = 3;



inline constexpr float fog_blur_fade = 256;

struct FogSnapshot {
    bool enabled{};
    std::uint32_t epoch{};




    bool disable_on_zoom{};
    float zoom{};
    int mode{};
    float distance = 192;
    float red = 1, green = 1, blue = 1, alpha = 1;
    float blur_distance = 64;
    float blur_fade = fog_blur_fade;
    float blur_strength = 1;
    float tint_red{}, tint_green{}, tint_blue{};
    float tint_alpha{};
    FogMode kind() const {
        return mode >= 0 && mode < fog_mode_count ? static_cast<FogMode>(mode) : FogMode::Vanilla;
    }



    float visibility() const {
        if (!disable_on_zoom) return 1;
        const float travel = std::isfinite(zoom) ? std::clamp(zoom, 0.0f, 1.0f) : 0.0f;
        return 1 - travel;
    }


    bool blurring() const { return enabled && kind() == FogMode::Blur && visibility() > 0; }
};


struct FogValues {
    float environmental_start{}, environmental_end{};
    float render_distance_start{}, render_distance_end{};
    float sky_end{}, cloud_end{};
    float red{}, green{}, blue{}, alpha{};
};












inline bool apply_fog(const FogSnapshot& fog, FogValues& values) {
    if (!fog.enabled) return false;
    if (fog.kind() != FogMode::Vanilla) {
        values.alpha = 0;
        return true;
    }


    const float stock = values.render_distance_end;
    if (std::isfinite(stock) && stock > 0.0001f && std::isfinite(fog.distance) && fog.distance > 0) {
        const float ratio = fog.distance / stock;
        if (std::isfinite(ratio) && ratio > 0) {
            for (float* band : {&values.environmental_start, &values.environmental_end,
                                &values.render_distance_start, &values.render_distance_end,
                                &values.sky_end, &values.cloud_end})
                if (std::isfinite(*band)) *band *= ratio;
        }
    }


    const float mix = std::isfinite(fog.alpha) ? std::clamp(fog.alpha, 0.0f, 1.0f) : 0.0f;
    const auto blend = [mix](float stock_part, float chosen) {
        return std::isfinite(stock_part) && std::isfinite(chosen)
            ? stock_part + (chosen - stock_part) * mix : stock_part;
    };
    values.red = blend(values.red, fog.red);
    values.green = blend(values.green, fog.green);
    values.blue = blend(values.blue, fog.blue);


    const float shown = std::clamp(fog.visibility(), 0.0f, 1.0f);
    if (std::isfinite(values.alpha)) values.alpha *= shown;
    return true;
}



















struct FogBlurScale {
    int levels = 1;
    float spread = 1;
};
inline FogBlurScale fog_blur_scale(float strength) {
    FogBlurScale scale{};
    const float wanted = std::isfinite(strength) ? std::clamp(strength, 0.1f, 4.0f) : 1.0f;
    scale.levels = std::clamp(2 + static_cast<int>(std::floor(std::log2(wanted))), 1, 3);
    scale.spread = wanted / static_cast<float>(1 << (scale.levels - 1));
    return scale;
}

struct FogBlurPass {



    float start{}, full{};
    FogBlurScale scale{};
    float visibility = 1;
    float red{}, green{}, blue{}, alpha{};


    float depth_scale{}, depth_offset{};
    float near_plane{}, far_plane{};



    bool valid() const {
        return std::isfinite(start) && std::isfinite(full) && full > start &&
               std::isfinite(visibility) && visibility > 0 && visibility <= 1 &&
               std::isfinite(depth_scale) && std::isfinite(depth_offset) &&
               std::isfinite(near_plane) && std::isfinite(far_plane) &&
               near_plane > 0 && near_plane < 1 && far_plane > near_plane * 4 && far_plane < 100000;
    }
};












inline FogBlurPass fog_blur_pass(const FogSnapshot& fog, float m22, float m32) {
    FogBlurPass pass{};



    pass.full = std::max(0.5f, std::isfinite(fog.blur_distance) ? fog.blur_distance : 0.0f);
    const float fade = std::max(0.5f, std::isfinite(fog.blur_fade) ? fog.blur_fade : 0.5f);
    pass.start = std::max(0.0f, pass.full - fade);
    if (pass.start >= pass.full - 0.25f) pass.start = std::max(0.0f, pass.full - 0.25f);
    if (pass.start >= pass.full) pass.full = pass.start + 0.25f;
    pass.scale = fog_blur_scale(fog.blur_strength);
    pass.visibility = std::clamp(fog.visibility(), 0.0f, 1.0f);
    pass.red = fog.tint_red; pass.green = fog.tint_green; pass.blue = fog.tint_blue;
    pass.alpha = std::clamp(fog.tint_alpha, 0.0f, 1.0f);
    pass.depth_scale = m32;
    pass.depth_offset = m22;
    const float at_zero = m22 != 0 ? m32 / m22 : 0;
    const float at_one = m22 != -1 ? m32 / (1 + m22) : 0;
    pass.near_plane = std::min(at_zero, at_one);
    pass.far_plane = std::max(at_zero, at_one);
    return pass;
}
}
