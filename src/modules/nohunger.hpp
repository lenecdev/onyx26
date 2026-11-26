#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct NoHungerSnapshot {
    bool enabled{};
    std::uint32_t epoch{};
    bool sprint{true};
    bool sprintHits{true};
    bool ground{true};
};



class NoHungerModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
public:
    NoHungerModule() : Module("nohunger", "NoHunger", Category::Player) {
        settings = {
            {"sprint", "Hide sprint", BooleanSetting{true}},
            {"sprint_hits", "Sprint hits", BooleanSetting{true}},
            {"ground", "Hide jumps", BooleanSetting{true}}};
    }
    bool setting_visible(std::string_view id) const override {
        return id != "sprint_hits" || setting<BooleanSetting>("sprint").value;
    }
    NoHungerSnapshot snapshot() const {
        return {enabled(), epoch_, setting<BooleanSetting>("sprint").value,
            setting<BooleanSetting>("sprint_hits").value, setting<BooleanSetting>("ground").value};
    }
};
}
