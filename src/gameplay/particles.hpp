#pragma once
#include "game_api.hpp"
#include "modules/particles.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace onyx::gameplay {





struct HitParticles {
    static constexpr int bursts = 3;


    static constexpr std::int64_t ownNanos = 1'000'000'000;
    ParticlesSnapshot config;
    struct Emitter { int entity = -1; int left{}; };
    struct Struck { int entity = -1; std::int64_t at{}; };
    std::array<Emitter, 32> emitters{};
    std::array<Struck, 8> struck{};
    int nextEmitter{}, nextStruck{};

    void configure(ParticlesSnapshot next) {
        if (!next.enabled) { emitters = {}; struck = {}; }
        config = next;
    }
    void hit(Api& g, int entity, std::int64_t now) {
        if (!config.enabled || entity < 0) return;
        auto found = std::find_if(struck.begin(), struck.end(), [&](const Struck& s) { return s.entity == entity; });
        if (found == struck.end()) { found = struck.begin() + nextStruck; nextStruck = (nextStruck + 1) % int(struck.size()); }
        *found = {entity, now};


        emitters[nextEmitter] = {entity, bursts - 1};
        nextEmitter = (nextEmitter + 1) % int(emitters.size());
        g.call<void>("critBurst", entity, config.amount, config.spread);
    }
    void tick(Api& g) {
        if (!config.enabled) return;
        for (auto& e : emitters) {
            if (e.left <= 0) continue;
            --e.left;
            g.call<void>("critBurst", e.entity, config.amount, config.spread);
        }
    }

    bool owns(int entity, std::int64_t now) const {
        if (!config.enabled || entity < 0) return false;
        return std::any_of(struck.begin(), struck.end(), [&](const Struck& s) {
            return s.entity == entity && now - s.at < ownNanos;
        });
    }
};
}
