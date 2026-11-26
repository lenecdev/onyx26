#pragma once
#include "esp.hpp"

namespace onyx {






class ItemEspModule final : public Module {
public:
    ItemEspModule() : Module("itemesp", "ItemESP", Category::Visual) {
        settings = {
            {"icon", "Item icon", BooleanSetting{true}},
            {"name", "Name", BooleanSetting{true}},


            {"text", "Text size", SelectSetting{{"Small", "Normal", "Large"}, 1, true}},
            {"scale", "Scale", NumberSetting{1, 0.5, 3, 0.05}},





            {"highlight", "Highlight special", BooleanSetting{false}},



            {"sight", "Visibility", SelectSetting{{"All", "Only visible", "Only invisible"}, 0, true}},
            {"background", "Background", ColorSetting{0x10111A, AccentUse::Backdrop}},
            {"opacity", "Background opacity", NumberSetting{0.55, 0, 1, 0.05}},
            {"distance", "Max distance", NumberSetting{0, 0, 512, 4}}
        };
    }


    bool setting_visible(std::string_view id) const override {
        if (id == "background") return setting<NumberSetting>("opacity").value() > 0;
        return true;
    }
    EspSnapshot snapshot(unsigned accent) const {
        constexpr float sizes[]{10, 14, 16};
        const size_t choice = std::min<size_t>(setting<SelectSetting>("text").value(), 2);
        EspSnapshot esp{};
        esp.enabled = enabled();
        esp.fade = visibility();


        esp.targets = 1u << static_cast<unsigned>(BoxKind::Item);
        esp.name = setting<BooleanSetting>("name").value;
        esp.icon = setting<BooleanSetting>("icon").value;
        esp.highlight = setting<BooleanSetting>("highlight").value;
        esp.sight = static_cast<EspSight>(
            std::min<size_t>(setting<SelectSetting>("sight").value(), 2));
        esp.text = sizes[choice];
        esp.scale = setting<NumberSetting>("scale").value();

        esp.health = EspHealth::Off;
        esp.material = false;
        esp.armour = false;
        esp.background = setting<ColorSetting>("background").resolve(accent);
        esp.opacity = setting<NumberSetting>("opacity").value();

        esp.distance = setting<NumberSetting>("distance").value();
        return esp;
    }
};
}
