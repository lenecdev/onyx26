#pragma once
#include "module_manager.hpp"

namespace onyx {
enum class ShaderPreset { Realistic, Cinematic, Vibrant };



struct ShaderLightSetting {
    bool on{};
    float strength{}, radius{};
    float intensity() const { return on ? strength : 0.0f; }
};



struct ShadersSnapshot {
    bool enabled{};
    float visibility{};
    bool grade = true;
    int preset{};
    float occlusion{}, rays{}, bloom{}, exposure{}, saturation{}, contrast{};
    float warmth{}, haze{}, vignette{};
    ShaderLightSetting target, glow, jump, self, block;
    float self_red = 1, self_green = .7f, self_blue = .4f;


    float glow_spread = 2, glow_gain = 1;


    float light_tint = 0.3f;
    bool drawing() const { return visibility > 0; }
};








class ShadersModule final : public Module {
    static constexpr int lighting_tab = 0, lights_tab = 1;
public:
    ShadersModule() : Module("shaders", "Shaders", Category::Visual) {
        settings = {
            {"section", "Section", SelectSetting{{"Lighting", "Lights"}, 0, true}},
            {"grade", "Scene effects", BooleanSetting{true}},
            {"preset", "Preset", SelectSetting{{"Realistic", "Cinematic", "Vibrant"}, 0}},
            {"occlusion", "Ambient Occlusion", NumberSetting{1, 0, 2, 0.05}},
            {"rays", "God Rays", NumberSetting{1, 0, 2, 0.05}},
            {"bloom", "Bloom", NumberSetting{1, 0, 2, 0.05}},
            {"exposure", "Exposure", NumberSetting{1, 0.5, 2, 0.05}},
            {"saturation", "Saturation", NumberSetting{1, 0, 2, 0.05}},
            {"contrast", "Contrast", NumberSetting{1, 0.5, 1.5, 0.05}},
            {"warmth", "Warmth", NumberSetting{0.5, 0, 1, 0.05}},
            {"haze", "Haze", NumberSetting{0.5, 0, 1, 0.05}},
            {"vignette", "Vignette", NumberSetting{0.35, 0, 1, 0.05}},
            {"light_tint", "Light tint", NumberSetting{0.3, 0, 1, 0.05}},
            {"target_light", "Target ESP light", BooleanSetting{true}},
            {"target_strength", "Strength", NumberSetting{1.5, 0, 4, 0.05}},
            {"target_radius", "Radius", NumberSetting{5, 1, 16, 0.5}},
            {"glow_light", "Glow ESP light", BooleanSetting{true}},
            {"glow_strength", "Strength", NumberSetting{1, 0, 4, 0.05}},
            {"jump_light", "Jump Circles light", BooleanSetting{true}},
            {"jump_strength", "Strength", NumberSetting{1.5, 0, 4, 0.05}},


            {"jump_radius", "Spread", NumberSetting{1.5, 0.5, 6, 0.25}},
            {"block_light", "Block Overlay light", BooleanSetting{true}},
            {"block_strength", "Strength", NumberSetting{1, 0, 4, 0.05}},

            {"block_radius", "Spread", NumberSetting{2, 0.5, 6, 0.25}},
            {"self_light", "Self light", BooleanSetting{false}},
            {"self_color", "Color", ColorSetting{0xFFB266}},
            {"self_strength", "Strength", NumberSetting{1, 0, 4, 0.05}},
            {"self_radius", "Radius", NumberSetting{8, 1, 16, 0.5}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "section") return true;
        const bool lights = setting<SelectSetting>("section").value() == lights_tab;
        const bool light_row = id == "light_tint" || id.starts_with("target_") || id.starts_with("glow_") ||
            id.starts_with("jump_") || id.starts_with("self_") || id.starts_with("block_");
        if (!lights) {
            if (light_row) return false;

            return id == "grade" || setting<BooleanSetting>("grade").value;
        }
        if (!light_row) return false;

        const auto prefix = id.substr(0, id.find('_'));
        if (id == "light_tint" || id.ends_with("_light")) return true;
        return setting<BooleanSetting>(std::string(prefix) + "_light").value;
    }
    static float channel(unsigned packed, int shift) {
        return static_cast<float>((packed >> shift) & 0xFFu) / 255.0f;
    }
    ShadersSnapshot snapshot(unsigned accent) const {
        const auto number = [&](std::string_view id) {
            return static_cast<float>(setting<NumberSetting>(id).value());
        };
        const auto light = [&](const std::string& name) {
            const std::string radius = name + "_radius";

            const bool reaches = std::any_of(settings.begin(), settings.end(),
                                             [&](const Setting& row) { return row.id == radius; });
            return ShaderLightSetting{setting<BooleanSetting>(name + "_light").value,
                                      number(name + "_strength"), reaches ? number(radius) : 0.0f};
        };
        ShadersSnapshot values{};
        values.enabled = enabled();
        values.visibility = visibility();
        values.grade = setting<BooleanSetting>("grade").value;
        values.preset = static_cast<int>(setting<SelectSetting>("preset").value());
        values.occlusion = number("occlusion");
        values.rays = number("rays");
        values.bloom = number("bloom");
        values.exposure = number("exposure");
        values.saturation = number("saturation");
        values.contrast = number("contrast");
        values.warmth = number("warmth");
        values.haze = number("haze");
        values.vignette = number("vignette");
        values.target = light("target");
        values.glow = light("glow");
        values.jump = light("jump");
        values.self = light("self");
        values.block = light("block");
        values.light_tint = number("light_tint");
        const unsigned self = setting<ColorSetting>("self_color").resolve(accent);
        values.self_red = channel(self, 16);
        values.self_green = channel(self, 8);
        values.self_blue = channel(self, 0);
        return values;
    }
};
}
