#pragma once
#include "modules/module_manager.hpp"
#include "layout.hpp"
#include <algorithm>
#include <cmath>

namespace onyx::ui {


struct Preferences {

    bool blur = true, glass = true, reduced{}, shadows = true, borders = true;
    float dim = 0.28f;



    float blur_strength = 1, glass_strength = 1;


    float panel_opacity = layout::panel_glass;



    unsigned accent = 0x30D163;
    unsigned hud_primary = 0xFFFFFF, hud_secondary = 0x999999;
    unsigned hud_background = 0x111112;
    float hud_rounding = 6;
    bool hud_inherit = true, hud_blur = true;

    bool hud_gradient{};


    bool esp_inherit{};
    float hud_strength = 1, hud_opacity = layout::panel_glass;

    unsigned friend_color = 0x5CFF8A;

    float gui_scale = 1;
};
inline Preferences preferences(ModuleManager& modules) {
    Preferences p;
    if (auto* appearance = modules.find("appearance"); appearance && appearance->enabled()) {
        p.blur = appearance->setting<BooleanSetting>("blur").value;
        p.blur_strength = static_cast<float>(appearance->setting<NumberSetting>("strength").value());
        p.glass = appearance->setting<BooleanSetting>("glass").value;
        p.glass_strength = static_cast<float>(appearance->setting<NumberSetting>("glass_strength").value());
        p.panel_opacity = static_cast<float>(appearance->setting<NumberSetting>("opacity").value());
        p.dim = static_cast<float>(appearance->setting<NumberSetting>("dim").value());
        p.gui_scale = static_cast<float>(appearance->setting<NumberSetting>("gui_scale").value());
        p.reduced = appearance->setting<SelectSetting>("motion").value() == 1;
        const auto& details = appearance->setting<MultiSelectSetting>("details");
        p.shadows = details.selected(0); p.borders = details.selected(1);
        p.accent = appearance->setting<ColorSetting>("accent").rgb();
        p.hud_inherit = appearance->setting<BooleanSetting>("hud_inherit").value;
        p.hud_primary = appearance->setting<ColorSetting>("hud_primary").resolve(p.accent);
        p.hud_secondary = appearance->setting<ColorSetting>("hud_secondary").resolve(p.accent);
        p.hud_background = appearance->setting<ColorSetting>("hud_background").resolve(p.accent);
        p.hud_rounding = static_cast<float>(appearance->setting<NumberSetting>("hud_rounding").value());
        p.hud_blur = appearance->setting<BooleanSetting>("hud_blur").value;
        p.hud_gradient = appearance->setting<BooleanSetting>("hud_gradient").value;
        p.esp_inherit = appearance->setting<BooleanSetting>("esp_inherit").value;
        p.hud_strength = static_cast<float>(appearance->setting<NumberSetting>("hud_strength").value());
        p.hud_opacity = static_cast<float>(appearance->setting<NumberSetting>("hud_opacity").value());
        p.friend_color = appearance->setting<ColorSetting>("friend_color").resolve(p.accent);
    }
    p.esp_inherit = p.esp_inherit && !p.hud_inherit;
    if (p.hud_inherit) {

        p.hud_blur = p.glass;
        p.hud_strength = p.glass_strength;
        p.hud_primary = p.accent;
        p.hud_secondary = 0xF5F5F7;

        p.hud_background = 0x10111A;
        p.hud_opacity = 0.55f;
        if (const auto* esp = modules.find("esp")) {
            p.hud_background = esp->setting<ColorSetting>("background").resolve(p.accent);
            p.hud_opacity = static_cast<float>(esp->setting<NumberSetting>("opacity").value());
        }
    }
    return p;
}







struct BlurScale {
    int levels = 1;
    float spread = 1;
};
inline BlurScale blur_scale(float strength) {
    BlurScale scale{};
    const float wanted = std::isfinite(strength) ? std::clamp(strength, 0.1f, 8.0f) : 1.0f;


    scale.levels = std::clamp(1 + static_cast<int>(std::ceil(std::log2(wanted))), 1, 4);
    scale.spread = wanted / static_cast<float>(1 << (scale.levels - 1));
    return scale;
}


inline bool operator==(const BlurScale& a, const BlurScale& b) {
    return a.levels == b.levels && a.spread == b.spread;
}
}
