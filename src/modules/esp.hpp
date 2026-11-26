#pragma once
#include "boxes.hpp"

namespace onyx {

enum class EspHealth { Off, Number, Bar };

enum class EspSide { Right, Left, Top, Bottom };




enum class EspSight { All, Visible, Hidden };



inline constexpr double esp_unlimited_range = 4096;




inline constexpr int esp_initial_capacity = 128;




inline constexpr BoxKind esp_target_kinds[]{
    BoxKind::Player, BoxKind::Hostile, BoxKind::Passive, BoxKind::Other};





struct EspInheritedStyle {
    bool on{};
    unsigned background{};
    double opacity{};
};

struct EspSnapshot {
    bool enabled{};



    float fade{};
    unsigned targets = 1;
    bool name = true;
    float text = 14;
    double scale = 1;
    EspHealth health = EspHealth::Number;
    bool material = true;
    bool armour = true;
    bool icon{};



    bool highlight{};
    EspSight sight = EspSight::All;
    EspSide side = EspSide::Right;
    unsigned background{};
    double opacity = 0.55;
    bool blur = true;
    double distance{};
    bool wants(BoxKind kind) const { return (targets & (1u << static_cast<unsigned>(kind))) != 0; }



    bool wants_sight(unsigned flags) const {
        const bool seen = (flags & ONYX_BOX_VISIBLE) != 0;
        return sight == EspSight::All || (sight == EspSight::Visible) == seen;
    }

    bool needs_sight() const { return active() && sight != EspSight::All; }


    bool draws() const { return name || health != EspHealth::Off || armour || icon; }


    bool active() const { return fade > 0 && draws(); }

    bool frosted() const { return blur && active(); }
    bool limited() const { return distance > 0; }
    double reach() const { return limited() ? distance : esp_unlimited_range; }
};

class EspModule final : public Module {
public:
    EspModule() : Module("esp", "ESP", Category::Visual) {
        settings = {
            {"targets", "Targets", MultiSelectSetting{
                {"Players", "Hostile mobs", "Passive mobs", "Other"},
                {true, false, false, false}}},
            {"name", "Name", BooleanSetting{true}},





            {"text", "Text size", SelectSetting{{"Small", "Normal", "Large"}, 1, true}},



            {"scale", "Scale", NumberSetting{1, 0.5, 3, 0.05}},
            {"health", "Health", SelectSetting{{"Off", "Number", "Bar"}, 1, true}},
            {"material", "Material icon", BooleanSetting{true}},
            {"armour", "Equipment", BooleanSetting{true}},
            {"armour_side", "Equipment position", SelectSetting{{"Right", "Left", "Top", "Bottom"}, 0}},
            {"background", "Background", ColorSetting{0x10111A, AccentUse::Backdrop}},
            {"opacity", "Background opacity", NumberSetting{0.55, 0, 1, 0.05}},
            {"distance", "Max distance", NumberSetting{0, 0, 512, 4}}
        };
    }



    bool setting_visible(std::string_view id) const override {
        if (id == "armour_side") return setting<BooleanSetting>("armour").value;



        if (id == "background") return inherits_style() ? false : setting<NumberSetting>("opacity").value() > 0;
        if (id == "opacity") return !inherits_style();
        return true;
    }


    bool inherits_style() const {
        const auto* manager = owner();
        if (!manager) return false;
        const auto* appearance = manager->find("appearance");
        return appearance && appearance->enabled()
            && !appearance->setting<BooleanSetting>("hud_inherit").value
            && appearance->setting<BooleanSetting>("esp_inherit").value;
    }
    EspSnapshot snapshot(unsigned accent, EspInheritedStyle inherited = {}) const {
        const auto& targets = setting<MultiSelectSetting>("targets");
        unsigned mask = 0;
        for (size_t i = 0; i < targets.options().size() && i < std::size(esp_target_kinds); ++i)
            if (targets.selected(i)) mask |= 1u << static_cast<unsigned>(esp_target_kinds[i]);


        constexpr float sizes[]{10, 14, 16};
        const size_t choice = std::min<size_t>(setting<SelectSetting>("text").value(), 2);
        EspSnapshot esp{};
        esp.enabled = enabled();
        esp.fade = visibility();
        esp.targets = mask;
        esp.name = setting<BooleanSetting>("name").value;
        esp.text = sizes[choice];
        esp.scale = setting<NumberSetting>("scale").value();
        esp.health = static_cast<EspHealth>(std::min<size_t>(setting<SelectSetting>("health").value(), 2));
        esp.material = setting<BooleanSetting>("material").value;
        esp.armour = setting<BooleanSetting>("armour").value;



        esp.icon = false;
        esp.highlight = false;
        esp.side = static_cast<EspSide>(std::min<size_t>(setting<SelectSetting>("armour_side").value(), 3));
        esp.background = inherited.on ? inherited.background
                                      : setting<ColorSetting>("background").resolve(accent);
        esp.opacity = inherited.on ? inherited.opacity : setting<NumberSetting>("opacity").value();

        esp.distance = setting<NumberSetting>("distance").value();
        return esp;
    }
};
}
