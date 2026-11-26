#pragma once
#include "module_manager.hpp"
namespace onyx {
struct AimbotSnapshot {
    bool extrapolation{true}, showInTargetHud{true};
    bool enabled{}, aim{true}, straight{true}, players{true}, mobs{}, animals{};
    int items{8191};
    double range{64}, fov{90};
};
class AimbotModule final : public Module {
public:
    AimbotModule() : Module("aimbot", "Aimbot", Category::Combat) {
        settings = {
            {"aim", "Silent aim", BooleanSetting{true}},
            {"extrapolation", "Extrapolation", BooleanSetting{true}},
            {"show_in_target_hud", "Show in Target HUD", BooleanSetting{true}},
            {"straight", "Straight throw (drop compensation)", BooleanSetting{true}},
            {"items", "Items", MultiSelectSetting{{"Snowballs", "Eggs", "Ender pearls (straight only)", "Bow", "Crossbow arrows", "Crossbow fireworks", "Trident", "Splash potions", "Lingering potions", "Experience bottles", "Wind charges", "Fishing rod", "Fireballs"}, {true,true,true,true,true,true,true,true,true,true,true,true,true}}},
            {"players", "Players", BooleanSetting{true}},
            {"mobs", "Mobs", BooleanSetting{false}},
            {"animals", "Animals", BooleanSetting{false}},
            {"range", "Range", NumberSetting{64, 4, 128, 1}},
            {"fov", "Aim FOV", NumberSetting{90, 5, 180, 5}}
        };
    }
    AimbotSnapshot snapshot() const {
        AimbotSnapshot s;
        s.extrapolation=setting<BooleanSetting>("extrapolation").value;
        s.showInTargetHud=setting<BooleanSetting>("show_in_target_hud").value;
        s.enabled=enabled(); s.aim=setting<BooleanSetting>("aim").value;
        s.straight=setting<BooleanSetting>("straight").value;
        s.players=setting<BooleanSetting>("players").value; s.mobs=setting<BooleanSetting>("mobs").value;
        s.animals=setting<BooleanSetting>("animals").value;
        s.range=setting<NumberSetting>("range").value(); s.fov=setting<NumberSetting>("fov").value();
        s.items=0; const auto& items=setting<MultiSelectSetting>("items");
        for(size_t i=0;i<items.options().size();++i) if(items.selected(i)) s.items|=1<<i;
        return s;
    }
};
}
