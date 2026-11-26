#pragma once
#include "module_manager.hpp"
#include "../fog_policy.hpp"

namespace onyx {



class FogModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    FogModule() : Module("fog", "Fog", Category::Visual) {
        settings = {
            {"mode", "Mode", SelectSetting{{"Vanilla", "Blur", "Disabled"}, 0, true}},
            {"disable_on_zoom", "Disable on zoom", BooleanSetting{true}},
            {"distance", "Distance", NumberSetting{192, 16, 1024, 8}},
            {"color", "Color", ColorSetting{0x9AC4FF}},
            {"tint", "Tint", NumberSetting{1, 0, 1, 0.05}},
            {"blur_distance", "Distance", NumberSetting{64, 0, 512, 4}},
            {"blur_strength", "Strength", NumberSetting{1, 0.1, 4, 0.05}},
            {"blur_color", "Color", ColorSetting{0x0B1622}},
            {"blur_tint", "Tint", NumberSetting{0.25, 0, 1, 0.05}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "mode") return true;
        const auto mode = static_cast<FogMode>(setting<SelectSetting>("mode").value());


        if (id == "disable_on_zoom") return mode != FogMode::Disabled;
        if (id == "distance" || id == "color" || id == "tint") return mode == FogMode::Vanilla;
        return mode == FogMode::Blur;
    }


    static float channel(unsigned packed, int shift) {
        return static_cast<float>((packed >> shift) & 0xFFu) / 255.0f;
    }



    FogSnapshot snapshot(unsigned accent) const {
        const unsigned tint = setting<ColorSetting>("color").resolve(accent);
        const unsigned blur_tint = setting<ColorSetting>("blur_color").resolve(accent);
        FogSnapshot fog{};
        fog.enabled = enabled();
        fog.epoch = epoch_;
        fog.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        fog.disable_on_zoom = setting<BooleanSetting>("disable_on_zoom").value;
        fog.distance = static_cast<float>(setting<NumberSetting>("distance").value());
        fog.red = channel(tint, 16); fog.green = channel(tint, 8); fog.blue = channel(tint, 0);
        fog.alpha = static_cast<float>(setting<NumberSetting>("tint").value());
        fog.blur_distance = static_cast<float>(setting<NumberSetting>("blur_distance").value());
        fog.blur_fade = fog_blur_fade;
        fog.blur_strength = static_cast<float>(setting<NumberSetting>("blur_strength").value());
        fog.tint_red = channel(blur_tint, 16); fog.tint_green = channel(blur_tint, 8);
        fog.tint_blue = channel(blur_tint, 0);
        fog.tint_alpha = static_cast<float>(setting<NumberSetting>("blur_tint").value());
        return fog;
    }
};
}
