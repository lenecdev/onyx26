#pragma once
#include "module_manager.hpp"
#include "onyx/api.h"

namespace onyx {


enum class BoxKind { Player, Hostile, Passive, Item, Other };
inline constexpr size_t box_kinds = 5;




inline BoxKind box_kind(unsigned flags) {
    if (flags & ONYX_BOX_PLAYER) return BoxKind::Player;
    if (flags & ONYX_BOX_ITEM) return BoxKind::Item;
    if (flags & ONYX_BOX_HOSTILE) return BoxKind::Hostile;
    if (flags & ONYX_BOX_LIVING) return BoxKind::Passive;
    return BoxKind::Other;
}






inline constexpr double boxes_unlimited_range = 4096;

struct BoxesSnapshot {
    bool enabled{};



    float fade{};
    int mode{};
    unsigned targets = 3;
    double distance{};
    unsigned fill_rgb{};
    double fill_opacity{};
    unsigned outline_rgb{};
    double outline_opacity = 1;
    double thickness = 1.5;
    bool wants(BoxKind kind) const { return (targets & (1u << static_cast<unsigned>(kind))) != 0; }


    bool outlined() const { return thickness > 0 && outline_opacity > 0; }
    bool filled() const { return fill_opacity > 0; }
    bool draws() const { return outlined() || filled(); }


    bool active() const { return fade > 0 && draws(); }

    bool limited() const { return distance > 0; }

    double reach() const { return limited() ? distance : boxes_unlimited_range; }
};

class BoxesModule final : public Module {
public:
    BoxesModule() : Module("boxes", "Boxes", Category::Visual) {
        settings = {
            {"mode", "Box", SelectSetting{{"2D", "3D"}, 0, true}},
            {"targets", "Targets", MultiSelectSetting{
                {"Players", "Hostile mobs", "Passive mobs", "Items", "Other"},
                {true, true, false, false, false}}},
            {"fill_color", "Fill colour", ColorSetting{0x4DA3FF}},
            {"fill_opacity", "Fill opacity", NumberSetting{0.25, 0, 1, 0.05}},
            {"outline_color", "Outline colour", ColorSetting{0x4DA3FF}},
            {"outline_opacity", "Outline opacity", NumberSetting{1, 0, 1, 0.05}},
            {"outline_thickness", "Outline thickness", NumberSetting{1.5, 0, 4, 0.1}},



            {"distance", "Max distance", NumberSetting{0, 0, 512, 4}}
        };
    }




    bool setting_visible(std::string_view id) const override {
        if (id == "fill_color") return setting<NumberSetting>("fill_opacity").value() > 0;
        if (id == "outline_color" || id == "outline_thickness")
            return setting<NumberSetting>("outline_opacity").value() > 0;
        return true;
    }
    BoxesSnapshot snapshot(unsigned accent) const {
        const auto& targets = setting<MultiSelectSetting>("targets");
        unsigned mask = 0;
        for (size_t i = 0; i < targets.options().size() && i < box_kinds; ++i)
            if (targets.selected(i)) mask |= 1u << i;
        BoxesSnapshot boxes{};
        boxes.enabled = enabled();
        boxes.fade = visibility();
        boxes.mode = static_cast<int>(setting<SelectSetting>("mode").value());
        boxes.targets = mask;
        boxes.distance = setting<NumberSetting>("distance").value();
        boxes.fill_rgb = setting<ColorSetting>("fill_color").resolve(accent);
        boxes.fill_opacity = setting<NumberSetting>("fill_opacity").value();
        boxes.outline_rgb = setting<ColorSetting>("outline_color").resolve(accent);
        boxes.outline_opacity = setting<NumberSetting>("outline_opacity").value();
        boxes.thickness = setting<NumberSetting>("outline_thickness").value();
        return boxes;
    }
};
}
