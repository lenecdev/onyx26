#pragma once
#include "modules/fastmine.hpp"

namespace onyx::gameplay {













struct FastMine {
    FastMineSnapshot config;
    void configure(FastMineSnapshot next) { config = next; }
    template<class Game> void tick(Game& g) {
        if (!config.enabled) return;
        const bool creative = g.template call<bool>("fmCreative");
        if (config.skipCreative && creative) return;
        if (config.skipShears && g.template call<bool>("fmShears")) return;
        if (config.cooldown < 5) {
            if (config.cooldown == 0) g.template call<void>("fmHitDelay", 0);
            else {
                const int delay = g.template call<int>("fmHitDelay");
                if (delay > config.cooldown) g.template call<void>("fmHitDelay", static_cast<int>(config.cooldown));
            }
        }
        if (config.boost <= 1.0) return;
        if (!creative && g.template call<bool>("fmLeftDown")) {
            const float f = g.template call<float>("fmProgress");
            const double floor = 1.0 - 1.0 / config.boost;
            if (f > 0.0f && f < floor) g.template call<void>("fmProgress", static_cast<float>(floor));
        }
    }
};
}
