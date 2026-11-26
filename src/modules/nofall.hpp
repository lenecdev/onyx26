#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct NoFallSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    int mode{};
    double minDamage{2};
    double height{1};
    int hold{60};
};






class NoFallModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    NoFallModule() : Module("nofall", "NoFall", Category::Player) {
        settings = {
            {"mode", "Mode", SelectSetting{{"6b6t"}, 0, true}},
            {"min_damage", "Min damage (hearts)", NumberSetting{1, .5, 10, .5}},
            {"height", "Trigger height", NumberSetting{1, .25, 3, .25}},
            {"hold", "Hold limit (ticks)", NumberSetting{60, 10, 200, 5}}};
    }
    NoFallSnapshot snapshot() const {
        return {enabled(), epoch_, static_cast<int>(setting<SelectSetting>("mode").value()),
            setting<NumberSetting>("min_damage").value() * 2, setting<NumberSetting>("height").value(),
            static_cast<int>(setting<NumberSetting>("hold").value())};
    }
};
}
