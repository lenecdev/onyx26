#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct NoDelaySnapshot {
    bool enabled{}, jump{}, use{}, drop{};
    float cpsMin = 10, cpsMax = 14;
    std::uint32_t epoch{};
};


class NoDelayModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    NoDelayModule() : Module("nodelay", "NoDelay", Category::Player) {
        settings = {
            {"jump", "Jump", BooleanSetting{true}},
            {"use", "Place/Use", BooleanSetting{true}},
            {"drop", "Drop", BooleanSetting{false}},
            {"cps_min", "CPS min", NumberSetting{10, 1, 20, 1}},
            {"cps_max", "CPS max", NumberSetting{14, 1, 20, 1}},
        };
    }
    NoDelaySnapshot snapshot() const {
        return {enabled(), setting<BooleanSetting>("jump").value,
            setting<BooleanSetting>("use").value, setting<BooleanSetting>("drop").value,
            static_cast<float>(setting<NumberSetting>("cps_min").value()),
            static_cast<float>(setting<NumberSetting>("cps_max").value()), epoch_};
    }
};
}
