#pragma once
#include "block_esp.hpp"
#include "module_manager.hpp"

namespace onyx {



class BedEspModule final : public Module {
public:
    BedEspModule() : Module("bedesp", "BedESP", Category::Visual) {
        settings = {
            {"mode", "Box", SelectSetting{{"2D", "3D"}, 1, true}},
            {"bedwars_only", "Only in Bed Wars", BooleanSetting{true}},
            {"color", "Bed colour", ColorSetting{0xFF4A5A}},
            {"own_bed", "Own bed", SelectSetting{{"Colour", "Hide"}, 0, true}},
            {"own_color", "Own bed colour", ColorSetting{0x5CFF8A}},
            {"fill_opacity", "Fill opacity", NumberSetting{0.25, 0, 1, 0.05}},
            {"outline_opacity", "Outline opacity", NumberSetting{1, 0, 1, 0.05}},
            {"outline_thickness", "Outline thickness", NumberSetting{1.5, 0, 4, 0.1}},
            {"distance", "Max distance", NumberSetting{0, 0, 256, 4}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "own_color") return setting<SelectSetting>("own_bed").value() == 0;
        if (id == "outline_thickness") return setting<NumberSetting>("outline_opacity").value() > 0;
        return true;
    }
    BlockEspSnapshot snapshot(unsigned accent) const {
        BlockEspSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        out.kinds = 1u << ONYX_BLOCK_BED;
        out.colors[ONYX_BLOCK_BED] = setting<ColorSetting>("color").resolve(accent);
        out.hide_own = setting<SelectSetting>("own_bed").value() == 1;
        out.own_rgb = setting<ColorSetting>("own_color").resolve(accent);
        out.beds_anywhere = !setting<BooleanSetting>("bedwars_only").value;
        out.fill_opacity = setting<NumberSetting>("fill_opacity").value();
        out.outline_opacity = setting<NumberSetting>("outline_opacity").value();
        out.thickness = setting<NumberSetting>("outline_thickness").value();
        out.distance = setting<NumberSetting>("distance").value();
        return out;
    }
};
}
