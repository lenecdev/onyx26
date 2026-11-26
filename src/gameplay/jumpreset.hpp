#pragma once
#include "modules/jumpreset.hpp"
#include <algorithm>

namespace onyx::gameplay {





struct JumpReset {
    JumpResetSnapshot config;
    void configure(JumpResetSnapshot next) { config = next; }
    void reset() { config = {}; }
    template<class Game, class Player> void tick(Game& g, Player player, bool blocked) {
        if (!config.enabled || blocked || !player || !g.template call<bool>("jumpDown")
            || g.template call<bool>("screenOpen") || !g.template call<bool>("alive", player)
            || g.template call<bool>("passenger", player) || g.template call<bool>("flying", player)
            || g.template call<bool>("fallFlying", player) || g.template call<bool>("climb", player)
            || g.template call<bool>("water", player) || g.template call<bool>("lava", player)
            || g.template call<bool>("noGravity", player)) return;
        g.template call<void>("jumpResetDelay", player, std::clamp(config.delay, 0, 8) + 1);
    }
};
}
