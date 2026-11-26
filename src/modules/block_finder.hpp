#pragma once
#include "block_esp.hpp"
#include "module_manager.hpp"
#include <string>
#include <vector>

namespace onyx {


class BlockFinderModule final : public Module {
public:
    BlockFinderModule() : Module("blockesp", "BlockESP", Category::Visual) {
        settings = {
            {"blocks", "Blocks", BlockColorListSetting{{
                {"minecraft:diamond_ore", 0x4DE8E0},
                {"minecraft:deepslate_diamond_ore", 0x4DE8E0},
                {"minecraft:ancient_debris", 0xB0703C}}}},
            {"mode", "Box", SelectSetting{{"2D", "3D"}, 1, true}},
            {"fill_opacity", "Fill opacity", NumberSetting{0.2, 0, 1, 0.05}},
            {"outline_opacity", "Outline opacity", NumberSetting{1, 0, 1, 0.05}},
            {"outline_thickness", "Outline thickness", NumberSetting{1.5, 0, 4, 0.1}},
            {"distance", "Max distance", NumberSetting{64, 16, 256, 8}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "outline_thickness") return setting<NumberSetting>("outline_opacity").value() > 0;
        return true;
    }

    void block_catalogue(const std::vector<std::string>& names) {
        setting<BlockColorListSetting>("blocks").catalogue(names);
    }

    std::vector<std::string> ids() const { return setting<BlockColorListSetting>("blocks").ids(); }
    BlockEspSnapshot snapshot(unsigned) const {
        BlockEspSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        for (const auto& entry : setting<BlockColorListSetting>("blocks").entries()) out.found.push_back(entry.rgb);
        out.fill_opacity = setting<NumberSetting>("fill_opacity").value();
        out.outline_opacity = setting<NumberSetting>("outline_opacity").value();
        out.thickness = setting<NumberSetting>("outline_thickness").value();
        out.distance = setting<NumberSetting>("distance").value();
        return out;
    }
};
}
