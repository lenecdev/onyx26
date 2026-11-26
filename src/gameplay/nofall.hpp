#pragma once
#include "modules/nofall.hpp"
#include "safewalk/predict.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace onyx::gameplay {

struct FallSample {
    safewalk::Body body;
    safewalk::Physics physics;
    safewalk::Controls controls;
    double fallDistance{};
    double safe = 3, multiplier = 1;
    double health = 20;
    double impulseY = std::numeric_limits<double>::quiet_NaN();
    bool immune{};
};






struct NoFall {
    NoFallSnapshot config;
    bool frozen{};
    bool spent{};
    int held{};
    int damage{};
    std::array<double, 3> saved{};
    safewalk::Terrain terrain;
    static constexpr int lookahead = 6;



    template<class Surface>
    static bool due(const FallSample& s, const safewalk::Terrain& terrain, const NoFallSnapshot& config,
                    Surface&& surface, int* cost = nullptr) {
        if (cost) *cost = 0;
        if (s.immune || s.body.grounded || s.body.motion.y >= 0) return false;
        const auto landing = safewalk::land(terrain, s.physics, s.body, s.controls, lookahead);
        if (!landing.lands || landing.cushioned) return false;
        double distance = s.fallDistance + landing.fallen;
        if (std::isfinite(s.impulseY)) distance = std::min(distance, s.impulseY - landing.position.y);
        const int damage = safewalk::fallDamage(distance, s.safe, s.multiplier, surface(landing.position));
        if (cost) *cost = damage;
        if (damage <= 0 || (damage < config.minDamage - 1e-9 && damage < s.health)) return false;
        return landing.tick == 0 || landing.height <= config.height + 1e-9;
    }

    template<class Game, class Player> void configure(Game& g, NoFallSnapshot next, Player player) {
        if (next.epoch != config.epoch || !next.enabled) {
            if (frozen) release(g, player, true);
            spent = false;
        }
        config = next;
    }
    template<class Game, class Player> void reset(Game& g, Player player) {
        if (frozen) release(g, player, true);
        config = {};
        frozen = spent = false;
        held = damage = 0;
        saved = {};
        terrain.clear();
    }




    template<class Game, class Player, class Read, class Fetch, class Surface>
    void tick(Game& g, Player player, bool stasis, Read&& read, Fetch&& fetch, Surface&& surface) {
        if (!player) return;
        if (frozen) {
            const std::optional<FallSample> sample = read();
            if (!config.enabled || stasis || !sample || sample->immune) { release(g, player, true); spent = true; return; }
            if (sample->body.grounded) { release(g, player, false); spent = false; return; }
            if (++held >= config.hold) { release(g, player, true); spent = true; return; }
            g.template call<void>("stasisVelocity", player, 0.0, 0.0, 0.0);
            return;
        }
        if (!config.enabled || stasis) return;
        const std::optional<FallSample> sample = read();
        if (!sample) return;
        if (sample->body.grounded || sample->immune) { spent = false; return; }
        if (spent || sample->body.motion.y >= 0) return;
        const double speed = std::hypot(sample->body.motion.x, sample->body.motion.z);
        const double radius = std::clamp(1 + speed * lookahead, 1.5, 4.0);
        const double down = std::min(40.0, -sample->body.motion.y * 3 + config.height + 2);
        if (!fetch(terrain, radius, down)) return;
        terrain.floor(sample->body.position.y - down);
        if (due(*sample, terrain, config, surface, &damage)) freeze(g, player);
    }


    template<class Game, class Input> Input input(Game& g, Input original) const {
        if (!frozen || !original) return original;
        return g.template call<Input>("input", false, false, false, false,
            g.template call<bool>("inputJump", original), g.template call<bool>("inputShift", original),
            g.template call<bool>("inputSprint", original));
    }

    template<class Game, class Player, class Packet> void receive(Game& g, Player player, Packet packet) {
        if (!frozen || !player) return;
        if (g.template call<bool>("positionPacket", packet)) { release(g, player, false); spent = true; }
    }

private:
    template<class Game, class Player> void freeze(Game& g, Player player) {
        auto velocity = g.template call<>("motion", player);
        saved = {g.template call<double>("vx", velocity), g.template call<double>("vy", velocity),
                 g.template call<double>("vz", velocity)};
        g.template call<void>("stasisVelocity", player, 0.0, 0.0, 0.0);
        frozen = true;
        held = 0;
    }

    template<class Game, class Player> void release(Game& g, Player player, bool restore) {
        if (restore && player) g.template call<void>("stasisVelocity", player, saved[0], saved[1], saved[2]);
        frozen = false;
        held = 0;
    }
};
}
