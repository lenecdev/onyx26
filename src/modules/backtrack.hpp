#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct BacktrackSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    double delay = 150;
    double distanceMin = 2.7;
    double distanceMax = 5;
    double cooldown = 0;
    double fov = 360;
    bool disableAdventure = true, disableWhileChasing{}, flushOnDamage = true,
         ignoreTeammates = true, onlyHittable{}, onlyMovement{}, weaponOnly{};
    bool operator==(const BacktrackSnapshot&) const = default;
};
class BacktrackModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    BacktrackModule() : Module("backtrack", "Backtrack", Category::Player) {

        settings = {
            {"delay", "Delay (ms)", NumberSetting{150, 50, 1500, 50}},
            {"distance_min", "Distance (min)", NumberSetting{2.7, 0, 8, 0.1}},
            {"distance_max", "Distance (max)", NumberSetting{5, 2, 8, 0.1}},
            {"cooldown", "Cooldown (s)", NumberSetting{0, 0, 8, 0.1}},
            {"fov", "FOV", NumberSetting{360, 20, 360, 5}},
            {"disable_adventure", "Disable adventure", BooleanSetting{true}},
            {"disable_while_chasing", "Disable while chasing", BooleanSetting{false}},
            {"flush_on_damage", "Flush on damage", BooleanSetting{true}},
            {"ignore_teammates", "Ignore teammates", BooleanSetting{true}},
            {"only_hittable", "Only hittable", BooleanSetting{false}},
            {"only_movement", "Only movement", BooleanSetting{false}},
            {"weapon_only", "Weapon only", BooleanSetting{false}}
        };
    }
    BacktrackSnapshot snapshot() const {
        return {enabled(), epoch_, setting<NumberSetting>("delay").value(),
            setting<NumberSetting>("distance_min").value(), setting<NumberSetting>("distance_max").value(),
            setting<NumberSetting>("cooldown").value(), setting<NumberSetting>("fov").value(),
            setting<BooleanSetting>("disable_adventure").value, setting<BooleanSetting>("disable_while_chasing").value,
            setting<BooleanSetting>("flush_on_damage").value, setting<BooleanSetting>("ignore_teammates").value,
            setting<BooleanSetting>("only_hittable").value, setting<BooleanSetting>("only_movement").value,
            setting<BooleanSetting>("weapon_only").value};
    }
};
}
