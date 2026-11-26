#pragma once
#include "block_esp.hpp"
#include "module_manager.hpp"
#include <string>

namespace onyx {

class StorageEspModule final : public Module {
public:
    StorageEspModule() : Module("storageesp", "StorageESP", Category::Visual) {
        settings = {
            {"mode", "Box", SelectSetting{{"2D", "3D"}, 1, true}},

            {"types", "Types", MultiSelectSetting{
                {"Chest", "Trapped chest", "Copper chest", "Ender chest", "Shulker box", "Barrel",
                 "Hopper", "Dispenser", "Furnace", "Brewing stand", "Crafter", "Decorated pot",
                 "Shelf", "Chest minecart", "Hopper minecart", "Chest boat"},
                {true, true, true, true, true, true, false, false, false, false, false, false,
                 false, true, false, true}}},
            {"chest_color", "Chest colour", ColorSetting{0xFFA830}},
            {"trapped_chest_color", "Trapped chest colour", ColorSetting{0xFF4A3D}},
            {"copper_chest_color", "Copper chest colour", ColorSetting{0xE07A4F}},
            {"ender_chest_color", "Ender chest colour", ColorSetting{0xB45CFF}},
            {"shulker_box_color", "Shulker box colour", ColorSetting{0xFF6BD5}},
            {"barrel_color", "Barrel colour", ColorSetting{0xA8733C}},
            {"hopper_color", "Hopper colour", ColorSetting{0x8A9199}},
            {"dispenser_color", "Dispenser colour", ColorSetting{0xC9CED6}},
            {"furnace_color", "Furnace colour", ColorSetting{0x6E7580}},
            {"brewing_stand_color", "Brewing stand colour", ColorSetting{0xF2D35B}},
            {"crafter_color", "Crafter colour", ColorSetting{0xD08A4E}},
            {"decorated_pot_color", "Decorated pot colour", ColorSetting{0xC56A45}},
            {"shelf_color", "Shelf colour", ColorSetting{0x9C7A54}},
            {"chest_minecart_color", "Chest minecart colour", ColorSetting{0xFFD166}},
            {"hopper_minecart_color", "Hopper minecart colour", ColorSetting{0x9AA5B1}},
            {"chest_boat_color", "Chest boat colour", ColorSetting{0x5BC0EB}},
            {"fill_opacity", "Fill opacity", NumberSetting{0.2, 0, 1, 0.05}},
            {"outline_opacity", "Outline opacity", NumberSetting{1, 0, 1, 0.05}},
            {"outline_thickness", "Outline thickness", NumberSetting{1.5, 0, 4, 0.1}},
            {"distance", "Max distance", NumberSetting{0, 0, 256, 4}}
        };
    }


    bool setting_visible(std::string_view id) const override {
        for (size_t i = 0; i < storage_kinds; ++i)
            if (id == color_id(i)) return setting<MultiSelectSetting>("types").selected(i);
        if (id == "outline_thickness") return setting<NumberSetting>("outline_opacity").value() > 0;
        return true;
    }
    BlockEspSnapshot snapshot(unsigned accent) const {
        const auto& types = setting<MultiSelectSetting>("types");
        BlockEspSnapshot out{};
        out.enabled = enabled();
        out.fade = visibility();
        out.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        for (size_t i = 0; i < storage_kinds; ++i) {
            if (i < types.options().size() && types.selected(i)) out.kinds |= 1u << i;
            out.colors[i] = setting<ColorSetting>(color_id(i)).resolve(accent);
        }
        out.fill_opacity = setting<NumberSetting>("fill_opacity").value();
        out.outline_opacity = setting<NumberSetting>("outline_opacity").value();
        out.thickness = setting<NumberSetting>("outline_thickness").value();
        out.distance = setting<NumberSetting>("distance").value();
        return out;
    }
private:
    static const char* color_id(size_t kind) {
        static const char* const ids[storage_kinds]{
            "chest_color", "trapped_chest_color", "copper_chest_color", "ender_chest_color",
            "shulker_box_color", "barrel_color", "hopper_color", "dispenser_color", "furnace_color",
            "brewing_stand_color", "crafter_color", "decorated_pot_color", "shelf_color",
            "chest_minecart_color", "hopper_minecart_color", "chest_boat_color"};
        return ids[kind];
    }
};
}
