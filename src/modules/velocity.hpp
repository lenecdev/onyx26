#pragma once
#include "module_manager.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace onyx {
struct VelocitySnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    int counterHits{2};
    double range{3.0};
    double horizontal{36};
    double vertical{100};
};

class VelocityModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    VelocityModule() : Module("velocity", "Velocity", Category::Combat) {
        settings = {
            {"range", "Target range", NumberSetting{3, 1, 3, .1}},
            {"horizontal", "Horizontal", NumberSetting{36, 36, 100, 1}}
        };
    }
    VelocitySnapshot snapshot() const {
        return {enabled(), epoch_,
            2,
            setting<NumberSetting>("range").value(),
            setting<NumberSetting>("horizontal").value(),
            100};
    }
};
}
