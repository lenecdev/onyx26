#pragma once
#include "modules/noslow.hpp"
#include <algorithm>

namespace onyx::gameplay {













struct NoSlow {
    using Source = NoSlowModule::Source;
    NoSlowSnapshot config;
    void configure(NoSlowSnapshot next) { config = next; }
    void reset() { config = {}; }
    bool on(std::uint32_t source) const { return config.enabled && (config.mask & source) != 0; }

    static double waterEfficiency(double original, bool grounded) { return std::max(original, grounded ? 1.0 : 2.0); }
    static float lavaSpeed(float original, float speed) { return std::max(original, speed); }

    bool skipsStuck(int kind) const {
        return (kind == 1 && on(Source::Cobweb)) || (kind == 2 && on(Source::Berry)) || (kind == 3 && on(Source::PowderSnow));
    }

    bool skipsSpeed(int block) const { return (block == 1 && on(Source::SoulSand)) || (block == 2 && on(Source::Honey)); }
};
}
