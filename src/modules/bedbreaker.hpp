#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct BedBreakerSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    double range = 4.5;
    int moveFix = 2, swing = 0;
    bool keepRotation{}, ignoreOwnBed = true, prioritizeKillAura{};
    bool operator==(const BedBreakerSnapshot&) const = default;
};
class BedBreakerModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    BedBreakerModule() : Module("bedbreaker", "BedBreaker", Category::Combat) {
        settings = {
            {"range", "Range", NumberSetting{4.5, 1, 6, 0.05}},
            {"move_fix", "Move fix", SelectSetting{{"Off", "Strict", "Silent"}, 2}},
            {"swing", "Swing", SelectSetting{{"Both", "Client", "Server", "Neither"}}},
            {"keep_rotation", "Keep rotation", BooleanSetting{false}},
            {"ignore_own_bed", "Ignore own bed", BooleanSetting{true}},
            {"prioritize_killaura", "Prioritize KillAura", BooleanSetting{false}}
        };
    }
    BedBreakerSnapshot snapshot() const {
        return {enabled(), epoch_, setting<NumberSetting>("range").value(),
            static_cast<int>(setting<SelectSetting>("move_fix").value()),
            static_cast<int>(setting<SelectSetting>("swing").value()),
            setting<BooleanSetting>("keep_rotation").value,
            setting<BooleanSetting>("ignore_own_bed").value,
            setting<BooleanSetting>("prioritize_killaura").value};
    }
};
}
