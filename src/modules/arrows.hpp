#pragma once
#include "module_manager.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
enum class ArrowDesign { Outline, Solid, Chevron };

struct ArrowsSnapshot {
    bool enabled{};
    float fade{};
    ArrowDesign design = ArrowDesign::Outline;
    float distance = 60;
    float size = 18;
    unsigned first = 0x78D7FF, second = 0xB58CFF;


    unsigned friend_color = 0x5CFF8A;
    float opacity = 0.49f;
    float glow = 1;
    double range = 128;
    bool active() const { return fade > 0; }
};




inline unsigned hue_shift(unsigned rgb, float degrees) {
    const float r = ((rgb >> 16) & 0xFFu) / 255.0f, g = ((rgb >> 8) & 0xFFu) / 255.0f,
                b = (rgb & 0xFFu) / 255.0f;
    const float high = std::max({r, g, b}), low = std::min({r, g, b}), chroma = high - low;
    if (chroma <= 0) return rgb & 0xFFFFFFu;
    float hue = high == r ? std::fmod((g - b) / chroma, 6.0f) : high == g ? (b - r) / chroma + 2 : (r - g) / chroma + 4;
    hue = std::fmod(hue * 60 + degrees + 720, 360.0f) / 60;
    const float x = chroma * (1 - std::abs(std::fmod(hue, 2.0f) - 1));
    float out[3]{};
    switch (static_cast<int>(hue) % 6) {
        case 0: out[0] = chroma; out[1] = x; break;
        case 1: out[0] = x; out[1] = chroma; break;
        case 2: out[1] = chroma; out[2] = x; break;
        case 3: out[1] = x; out[2] = chroma; break;
        case 4: out[0] = x; out[2] = chroma; break;
        default: out[0] = chroma; out[2] = x; break;
    }
    const auto channel = [&](float value) {
        return static_cast<unsigned>(std::clamp(value + low, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return channel(out[0]) << 16 | channel(out[1]) << 8 | channel(out[2]);
}




class ArrowsModule final : public Module {
public:
    ArrowsModule() : Module("arrows", "Arrows", Category::Visual) {
        ColorSetting first{0x78D7FF}, second{0xB58CFF};
        first.link(true);
        second.link(true);
        settings = {
            {"design", "Design", SelectSetting{{"Outline", "Solid", "Chevron"}, 0, true}},
            {"distance", "Distance", NumberSetting{60, 20, 150, 1}},
            {"size", "Size", NumberSetting{18, 8, 40, 1}},
            {"color", "Color", first},
            {"second", "Second color", second},
            {"opacity", "Opacity", NumberSetting{49, 5, 100, 1}},
            {"glow", "Glow", NumberSetting{100, 0, 250, 5}},
            {"range", "Range", NumberSetting{128, 8, 256, 8}}
        };
    }
    ArrowsSnapshot snapshot(unsigned accent) const {
        ArrowsSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.design = static_cast<ArrowDesign>(std::min<size_t>(setting<SelectSetting>("design").value(), 2));
        out.distance = static_cast<float>(setting<NumberSetting>("distance").value());
        out.size = static_cast<float>(setting<NumberSetting>("size").value());
        out.first = setting<ColorSetting>("color").resolve(accent);
        const auto& second = setting<ColorSetting>("second");
        out.second = second.linked() ? hue_shift(accent, 60) : second.rgb();
        out.opacity = static_cast<float>(setting<NumberSetting>("opacity").value() / 100);
        out.glow = static_cast<float>(setting<NumberSetting>("glow").value() / 100);
        out.range = setting<NumberSetting>("range").value();
        return out;
    }
};
}
