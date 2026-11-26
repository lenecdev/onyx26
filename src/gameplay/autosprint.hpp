#pragma once
#include "game_api.hpp"
#include "modules/autosprint.hpp"

namespace onyx::gameplay {



struct AutoSprint {
    AutoSprintSnapshot config;
    bool held{};

    void release(Api& g, jobject player, bool disabled = false) {
        if (!held && !disabled) return;
        g.call<void>("sprintKey", false);
        if (player) g.call<void>("sprinting", player, false);
        held = false;
    }
    void configure(Api& g, AutoSprintSnapshot next, jobject player) {
        const auto edges = static_cast<std::uint32_t>(next.epoch - config.epoch);
        if (edges && (config.enabled || edges > 1)) release(g, player, true);
        config = next;
    }
    void tick(Api& g) {
        if (!config.enabled) return;
        held = true;
        g.call<void>("sprintKey", true);
    }
};
}
