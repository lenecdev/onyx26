#pragma once
#include "module_manager.hpp"
#include <cstdint>

namespace onyx {
struct NoSlowSnapshot {
    bool enabled{};
    std::uint32_t mask{};
};





class NoSlowModule final : public Module {
public:
    enum Source : std::uint32_t {
        Water = 1u << 0, Lava = 1u << 1, Cobweb = 1u << 2, Berry = 1u << 3, PowderSnow = 1u << 4,
        SoulSand = 1u << 5, Honey = 1u << 6, Slime = 1u << 7, Currents = 1u << 8, Bubbles = 1u << 9
    };
    NoSlowModule() : Module("noslow", "NoSlow", Category::Movement) {
        settings = {
            {"ignore", "Ignore", MultiSelectSetting{
                {"Water", "Lava", "Cobwebs", "Berry bushes", "Powder snow", "Soul sand", "Honey", "Slime",
                 "Currents", "Bubble columns"},
                {true, true, true, true, true, true, true, true, true, true}}}};
    }
    NoSlowSnapshot snapshot() const {
        NoSlowSnapshot out{enabled(), 0};
        const auto& ignore = setting<MultiSelectSetting>("ignore");
        for (std::size_t i = 0; i < ignore.options().size() && i < 32; ++i)
            if (ignore.selected(i)) out.mask |= 1u << i;
        return out;
    }
};
}
