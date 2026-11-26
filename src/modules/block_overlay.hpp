#pragma once
#include "module_manager.hpp"
#include <algorithm>

namespace onyx {
enum class BlockOverlayStyle { Outline, Fill };

enum class BlockOverlayMotion { None, Slide, Fade, Pop };
enum class BlockOverlayEasing { Smooth, Linear, Overshoot };


enum class BlockOverlayBreak { Off, Center, TopDown, BottomUp };

struct BlockOverlaySnapshot {
    bool enabled{};
    float fade{};
    BlockOverlayStyle style = BlockOverlayStyle::Outline;
    unsigned rgb = 0xFFFFFF;
    float fill_opacity = 0.25f;
    float thickness = 1.5f;
    BlockOverlayMotion motion = BlockOverlayMotion::Slide;
    float duration = 0.12f;
    BlockOverlayEasing easing = BlockOverlayEasing::Smooth;
    BlockOverlayBreak breaking = BlockOverlayBreak::Center;
    float break_opacity = 0.35f;
    bool active() const { return fade > 0; }
};




class BlockOverlayModule final : public Module {
public:
    BlockOverlayModule() : Module("blockoverlay", "BlockOverlay", Category::Visual) {
        ColorSetting color{0xFFFFFF};
        color.link(true);
        settings = {
            {"mode", "Mode", SelectSetting{{"Outline", "Fill"}, 0, true}},
            {"color", "Color", color},
            {"fill_opacity", "Fill opacity", NumberSetting{0.25, 0.05, 1, 0.05}},
            {"thickness", "Outline thickness", NumberSetting{1.5, 0.5, 4, 0.1}},
            {"animation", "Animation", SelectSetting{{"None", "Slide", "Fade", "Pop"}, 1, true}},
            {"animation_time", "Animation time", NumberSetting{0.12, 0.02, 0.6, 0.01}},
            {"easing", "Easing", SelectSetting{{"Smooth", "Linear", "Overshoot"}, 0, true}},
            {"breaking", "Breaking", SelectSetting{{"Off", "Center", "Top down", "Bottom up"}, 1, true}},
            {"break_opacity", "Break opacity", NumberSetting{0.35, 0.05, 1, 0.05}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "fill_opacity") return setting<SelectSetting>("mode").value() == 1;
        if (id == "animation_time" || id == "easing") return setting<SelectSetting>("animation").value() != 0;
        if (id == "break_opacity") return setting<SelectSetting>("breaking").value() != 0;
        return true;
    }
    BlockOverlaySnapshot snapshot(unsigned accent) const {
        BlockOverlaySnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.style = static_cast<BlockOverlayStyle>(std::min<size_t>(setting<SelectSetting>("mode").value(), 1));
        out.rgb = setting<ColorSetting>("color").resolve(accent);
        out.fill_opacity = static_cast<float>(setting<NumberSetting>("fill_opacity").value());
        out.thickness = static_cast<float>(setting<NumberSetting>("thickness").value());
        out.motion = static_cast<BlockOverlayMotion>(std::min<size_t>(setting<SelectSetting>("animation").value(), 3));
        out.duration = static_cast<float>(setting<NumberSetting>("animation_time").value());
        out.easing = static_cast<BlockOverlayEasing>(std::min<size_t>(setting<SelectSetting>("easing").value(), 2));
        out.breaking = static_cast<BlockOverlayBreak>(std::min<size_t>(setting<SelectSetting>("breaking").value(), 3));
        out.break_opacity = static_cast<float>(setting<NumberSetting>("break_opacity").value());
        return out;
    }
};
}
