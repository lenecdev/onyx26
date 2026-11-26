#pragma once
#include "module_manager.hpp"
#include "../skybox_policy.hpp"

namespace onyx {












class SkyboxModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
    SkyboxStyle style() const {
        const auto chosen = setting<SelectSetting>("type").value();
        return chosen < static_cast<size_t>(skybox_style_count)
            ? static_cast<SkyboxStyle>(chosen) : SkyboxStyle::Aurora;
    }
public:
    SkyboxModule() : Module("skybox", "Skybox", Category::Visual) {
        settings = {
            {"type", "Type", SelectSetting{{"Aurora", "Plasma"}, 0, true}},
            {"quality", "Quality", SelectSetting{{"Low", "Medium", "High"}, 0, true}},
            {"sky", "Background", ColorSetting{0x06050F, AccentUse::Backdrop}},
            {"accent", "Accent", ColorSetting{0xA98BFF}},








            {"plasma_sky", "Background", ColorSetting{0x1C1420, AccentUse::Backdrop}},
            {"plasma_accent", "Accent", ColorSetting{0xB48BE0}},
            {"brightness", "Brightness", NumberSetting{1, 0, 2, 0.05}},
            {"speed", "Speed", NumberSetting{1, 0, 3, 0.05}},
            {"coverage", "Coverage", NumberSetting{0.55, 0, 1, 0.05}},
            {"hide_clouds", "Hide clouds", BooleanSetting{true}}
        };
    }



    bool setting_visible(std::string_view id) const override {
        const bool plasma = style() == SkyboxStyle::Plasma;
        if (id == "sky" || id == "accent") return !plasma;
        if (id == "plasma_sky" || id == "plasma_accent") return plasma;
        return true;
    }
    static float channel(unsigned packed, int shift) {
        return static_cast<float>((packed >> shift) & 0xFFu) / 255.0f;
    }








    SkyboxSnapshot snapshot(unsigned client_accent) const {
        const bool plasma = style() == SkyboxStyle::Plasma;
        const unsigned background =
            setting<ColorSetting>(plasma ? "plasma_sky" : "sky").resolve(client_accent);
        const unsigned accent =
            setting<ColorSetting>(plasma ? "plasma_accent" : "accent").resolve(client_accent);
        SkyboxSnapshot sky{};
        sky.enabled = enabled();
        sky.epoch = epoch_;
        sky.style = static_cast<int>(style());
        sky.quality = static_cast<int>(setting<SelectSetting>("quality").value());
        sky.sky_red = channel(background, 16); sky.sky_green = channel(background, 8);
        sky.sky_blue = channel(background, 0);
        sky.red = channel(accent, 16); sky.green = channel(accent, 8);
        sky.blue = channel(accent, 0);


        sky.alpha = 1.0f;
        sky.brightness = static_cast<float>(setting<NumberSetting>("brightness").value());
        sky.speed = static_cast<float>(setting<NumberSetting>("speed").value());
        sky.coverage = static_cast<float>(setting<NumberSetting>("coverage").value());
        sky.hide_clouds = setting<BooleanSetting>("hide_clouds").value;
        return sky;
    }
};
}
