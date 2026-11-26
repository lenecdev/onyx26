#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct SafeWalkSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    bool predict{true};
    double fallDistance{3};
    int horizon{20};
};









class SafeWalkModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    SafeWalkModule() : Module("safewalk", "SafeWalk", Category::Movement) {
        settings = {
            {"mode", "Mode", SelectSetting{{"Classic", "Predict"}, 1, true}},
            {"fall_distance", "Min drop", NumberSetting{3, 3, 10, .5}},
            {"horizon", "Look ahead (ticks)", NumberSetting{20, 10, 40, 1}}};
    }
    bool setting_visible(std::string_view id) const override {
        return id != "horizon" || setting<SelectSetting>("mode").value() == 1;
    }
    SafeWalkSnapshot snapshot() const {
        return {enabled(), epoch_, setting<SelectSetting>("mode").value() == 1,
            setting<NumberSetting>("fall_distance").value(),
            static_cast<int>(setting<NumberSetting>("horizon").value())};
    }
};
}
