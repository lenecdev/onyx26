#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct JumpResetSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    int delay{3};
};
class JumpResetModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    JumpResetModule() : Module("jumpreset", "JumpReset", Category::Movement) {
        settings = {{"delay", "Delay (ticks)", NumberSetting{3, 0, 8, 1}}};
    }
    JumpResetSnapshot snapshot() const {
        return {enabled(), epoch_, static_cast<int>(setting<NumberSetting>("delay").value())};
    }
};
}
