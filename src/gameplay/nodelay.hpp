#pragma once
#include "aura_math.hpp"
#include "game_api.hpp"
#include "random.hpp"
#include "modules/nodelay.hpp"

namespace onyx::gameplay {



struct NoDelay {
    NoDelaySnapshot config;
    std::int64_t nextJump{}, nextUse{}, nextDrop{};
    Random random;

    void configure(NoDelaySnapshot next) {
        if (next.epoch != config.epoch) nextJump = nextUse = nextDrop = 0;
        config = next;
    }
    bool due(std::int64_t& next, std::int64_t now) {
        if (next != 0 && now < next) return false;
        next = math::schedule(next, now, math::delay(config.cpsMin, config.cpsMax, random.unitFloat()));
        return true;
    }

    bool held(std::int64_t& next, bool down, std::int64_t now) {
        if (!down) { next = 0; return false; }
        return due(next, now);
    }


    bool jump(Api& g, jobject player) {
        if (!config.enabled || !config.jump || !player || g.call<bool>("screenOpen")) return false;
        if (!held(nextJump, g.call<bool>("jumpDown"), g.call<jlong>("nanoTime"))) return false;
        g.call<void>("nodelayJump", player);
        return true;
    }

    void tick(Api& g, jobject player, bool busy) {
        if (!config.enabled || !player || g.call<bool>("screenOpen")) return;
        const auto now = g.call<jlong>("nanoTime");


        const bool blocking = config.use && g.call<bool>("nodelayBlocks", player);
        if (config.use && !busy && held(nextUse, g.call<bool>("useDown") && !blocking, now)) g.call<void>("nodelayUse");
        if (config.drop && held(nextDrop, g.call<bool>("dropDown"), now)) g.call<void>("nodelayDrop", player);
    }
};
}
