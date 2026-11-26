#pragma once
#include "module_manager.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {



inline constexpr double bed_plates_unlimited_range = 512;

struct BedPlatesSnapshot {
    bool enabled{};
    float fade{};
    bool own = true, enemy = true;
    bool bedwars_only = true;
    int radius = 3;
    double scale = 1;
    double falloff = 1;
    int refresh_ms = 500;
    double distance{};


    unsigned background = 0x10111A;
    float opacity = 0.55f;
    float rounding = 6;
    bool border = true;
    bool blur{};
    bool draws() const { return own || enemy; }
    bool active() const { return fade > 0 && draws(); }
    bool limited() const { return distance > 0; }
    double reach() const { return limited() ? distance : bed_plates_unlimited_range; }
    bool frosted() const { return blur; }
};





inline float bed_plate_scale(float distance, double scale, double falloff) {
    constexpr float reference = 12, smallest = 0.45f, largest = 1.4f;
    float depth = reference / std::max(1.0f, std::isfinite(distance) ? distance : reference);
    if (falloff != 1) depth = std::pow(depth, static_cast<float>(falloff));
    return static_cast<float>(scale) * std::clamp(depth, smallest, largest);
}




class BedPlatesModule final : public Module {
public:
    BedPlatesModule() : Module("bedplates", "BedPlates", Category::Visual) {
        settings = {
            {"own", "Own bed", BooleanSetting{true}},
            {"enemy", "Enemy beds", BooleanSetting{true}},
            {"bedwars_only", "Only in Bed Wars", BooleanSetting{true}},
            {"radius", "Defense radius", NumberSetting{3, 1, 6, 1}},
            {"scale", "Tag scale", NumberSetting{1, 0.5, 2, 0.05}},
            {"falloff", "Tag falloff", NumberSetting{1, 0, 2, 0.05}},
            {"refresh", "Refresh", NumberSetting{500, 100, 2000, 50}},
            {"distance", "Max distance", NumberSetting{0, 0, 256, 4}}
        };
    }
    BedPlatesSnapshot snapshot(unsigned) const {
        BedPlatesSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.own = setting<BooleanSetting>("own").value;
        out.enemy = setting<BooleanSetting>("enemy").value;
        out.bedwars_only = setting<BooleanSetting>("bedwars_only").value;
        out.radius = static_cast<int>(std::lround(setting<NumberSetting>("radius").value()));
        out.scale = setting<NumberSetting>("scale").value();
        out.falloff = setting<NumberSetting>("falloff").value();
        out.refresh_ms = static_cast<int>(std::lround(setting<NumberSetting>("refresh").value()));
        out.distance = setting<NumberSetting>("distance").value();
        return out;
    }
};
}
