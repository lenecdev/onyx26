#pragma once
#include "module_manager.hpp"

namespace onyx {
struct TrajectorySnapshot {
    float fade{}, width{2};
    unsigned color{0x78D7FF}, hit_color{0xFF846B};
    bool held{true}, flying{true};
    int ticks{120};
    double range{128};
    bool active() const { return fade > 0; }
};
class TrajectoryModule final : public Module {
public:
    TrajectoryModule() : Module("trajectory", "Trajectory", Category::Visual) {
        ColorSetting color{0x78D7FF}; color.link(true);
        settings = {
            {"held", "Held items", BooleanSetting{true}},
            {"flying", "Flying projectiles", BooleanSetting{true}},
            {"color", "Color", color},
            {"hit_color", "Entity hit color", ColorSetting{0xFF846B}},
            {"width", "Line width", NumberSetting{2, 1, 5, 0.25}},
            {"ticks", "Prediction ticks", NumberSetting{120, 20, 240, 10}},
            {"range", "Range", NumberSetting{128, 16, 256, 16}}
        };
    }
    TrajectorySnapshot snapshot(unsigned accent) const {
        TrajectorySnapshot out;
        out.fade = visibility();
        out.held = setting<BooleanSetting>("held").value;
        out.flying = setting<BooleanSetting>("flying").value;
        out.color = setting<ColorSetting>("color").resolve(accent);
        out.hit_color = setting<ColorSetting>("hit_color").resolve(accent);
        out.width = static_cast<float>(setting<NumberSetting>("width").value());
        out.ticks = static_cast<int>(setting<NumberSetting>("ticks").value());
        out.range = setting<NumberSetting>("range").value();
        return out;
    }
};
}
