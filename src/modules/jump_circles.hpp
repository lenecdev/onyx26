#pragma once
#include "module_manager.hpp"
#include <algorithm>

namespace onyx {
enum class JumpCircleMode { Ring, Text, Branded };

struct JumpCirclesSnapshot {
    bool enabled{};
    float fade{};
    JumpCircleMode mode = JumpCircleMode::Ring;
    unsigned color = 0x64AFFF;
    float opacity = 0.7f;
    float radius = 1.5f;
    float lifetime = 2;
    bool others{};


    bool distortion = true;
    float blur = 0.6f, warp = 0.45f;
    bool active() const { return fade > 0; }
};






class JumpCirclesModule final : public Module {
public:
    JumpCirclesModule() : Module("jumpcircles", "JumpCircles", Category::Visual) {
        ColorSetting color{0x64AFFF};
        color.link(true);
        settings = {
            {"mode", "Mode", SelectSetting{{"Ring", "Text", "Branded"}, 0, true}},
            {"color", "Color", color},
            {"radius", "Radius", NumberSetting{1.5, 0.3, 6, 0.1}},
            {"opacity", "Opacity", NumberSetting{70, 5, 100, 1}},
            {"duration", "Duration", NumberSetting{2, 0.25, 8, 0.25}},
            {"others", "Other players", BooleanSetting{false}},
            {"distortion", "Distortion", BooleanSetting{true}},
            {"blur", "Blur", NumberSetting{60, 0, 100, 1}},
            {"warp", "Warp", NumberSetting{45, 0, 100, 1}}
        };
    }

    bool setting_visible(std::string_view id) const override {
        if (id == "blur" || id == "warp") return setting<BooleanSetting>("distortion").value;
        return true;
    }
    JumpCirclesSnapshot snapshot(unsigned accent) const {
        JumpCirclesSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.mode = static_cast<JumpCircleMode>(std::min<size_t>(setting<SelectSetting>("mode").value(), 2));
        out.color = setting<ColorSetting>("color").resolve(accent);
        out.opacity = static_cast<float>(setting<NumberSetting>("opacity").value() / 100);
        out.radius = static_cast<float>(setting<NumberSetting>("radius").value());
        out.lifetime = static_cast<float>(std::max(0.05, setting<NumberSetting>("duration").value()));
        out.others = setting<BooleanSetting>("others").value;
        out.distortion = setting<BooleanSetting>("distortion").value;
        out.blur = static_cast<float>(setting<NumberSetting>("blur").value() / 100);
        out.warp = static_cast<float>(setting<NumberSetting>("warp").value() / 100);
        return out;
    }
};
}
