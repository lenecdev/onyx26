#pragma once
#include "module_manager.hpp"
#include <algorithm>

namespace onyx {



struct HypixelGuiSnapshot {
    bool enabled{};
    bool everywhere{};
    bool resources{};
    bool hotkeys_only{};
    int vanilla_key = 342;
    float scale = 1;
};

class HypixelGuiModule final : public Module {
public:
    HypixelGuiModule() : Module("hypixelgui", "Hypixel Helper (GUI)", Category::Player) {
        settings = {

            {"mode", "Mode", SelectSetting{{"Custom shop", "Hotkeys only"}}},
            {"resources", "Resource summary", BooleanSetting{true}},
            {"scale", "Scale", NumberSetting{1, 0.75, 1.5, 0.05}},

            {"vanilla_key", "Vanilla key", SelectSetting{{"Left Alt", "Tab", "Left Ctrl", "None"}}},
            {"everywhere", "Every server", BooleanSetting{false}},
        };
    }
    HypixelGuiSnapshot snapshot() const {
        HypixelGuiSnapshot out;
        out.enabled = enabled();
        out.everywhere = setting<BooleanSetting>("everywhere").value;
        out.resources = setting<BooleanSetting>("resources").value;
        out.hotkeys_only = setting<SelectSetting>("mode").value() == 1;
        out.scale = static_cast<float>(setting<NumberSetting>("scale").value());
        constexpr int keys[]{342, 258, 341, -1};
        out.vanilla_key = keys[std::min<size_t>(setting<SelectSetting>("vanilla_key").value(), 3)];
        return out;
    }
};
}
