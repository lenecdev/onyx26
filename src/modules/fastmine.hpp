#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct FastMineSnapshot {
    bool enabled{};
    std::uint32_t epoch{};

    double cooldown = 5;

    double boost = 1;
    bool skipCreative = true, skipShears = false;
    bool operator==(const FastMineSnapshot&) const = default;
};
class FastMineModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    FastMineModule() : Module("fastmine", "FastMine", Category::Player) {

        settings = {
            {"hit_cooldown", "Hit cooldown", NumberSetting{5, 0, 5, 1}},
            {"dig_boost", "Dig boost", NumberSetting{1, 1, 2, 0.02}},
            {"skip_creative", "Skip creative", BooleanSetting{true}},
            {"skip_shears", "Skip shears", BooleanSetting{false}}
        };
    }
    FastMineSnapshot snapshot() const {
        return {enabled(), epoch_, setting<NumberSetting>("hit_cooldown").value(),
            setting<NumberSetting>("dig_boost").value(),
            setting<BooleanSetting>("skip_creative").value,
            setting<BooleanSetting>("skip_shears").value};
    }
};
}
