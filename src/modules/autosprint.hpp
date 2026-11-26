#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct AutoSprintSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
};


class AutoSprintModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    AutoSprintModule() : Module("autosprint", "AutoSprint", Category::Movement) {}
    AutoSprintSnapshot snapshot() const { return {enabled(), epoch_}; }
};
}
