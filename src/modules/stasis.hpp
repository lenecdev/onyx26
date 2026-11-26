#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct StasisSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    int pulse{65};
};
class StasisModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    StasisModule() : Module("stasis", "Stasis", Category::Movement) {
        settings = {{"pulse", "Pulse (ticks)", NumberSetting{19, 2, 19, 1, "Disabled"}}};
    }
    StasisSnapshot snapshot() const {
        return {enabled(), epoch_, static_cast<int>(setting<NumberSetting>("pulse").value())};
    }
};
}
