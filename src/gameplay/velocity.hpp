#pragma once
#include "modules/velocity.hpp"
#include <algorithm>
#include <limits>

namespace onyx::gameplay {












struct Velocity {
    VelocitySnapshot config;
    int attackerId{-1}, attackerTick{-1000000}, lastCounterTick{-1000000};
    int swingId{-1}, swingTick{-1000000}, damageTick{-1000000};
    int pendingTargetId{-1}, pendingTick{-1000000};
    double pendingHorizontal{1};
    bool countering{};

    void configure(VelocitySnapshot next) {
        if (next.epoch != config.epoch) clearTracking();
        config = next;
        if (!config.enabled) clearTracking();
    }
    void reset() { config = {}; clearTracking(); countering = false; }

    template<class Game, class Player, class Packet>
    void observe(Game& g, Player player, Packet packet) {
        if (!config.enabled || !player || !packet) return;
        const int self = g.template call<int>("id", player);
        const int tick = g.template call<int>("tickCount", player);
        const int swung = g.template call<int>("swingEntity", packet);
        if (swung >= 0 && swung != self) {
            swingId = swung;
            swingTick = tick;






            attackerId = swung;
            attackerTick = tick;


            if (tick >= damageTick && tick - damageTick <= 1) {
                attackerId = swung;
                attackerTick = tick;
            }
        }
        if (g.template call<int>("damagedEntity", packet) != self) return;
        const int cause = g.template call<int>("damageCause", packet);
        damageTick = tick;
        if (cause >= 0 && cause != self) attackerId = cause;




        else if (swingId >= 0 && tick >= swingTick && tick - swingTick <= 2) attackerId = swingId;
        else attackerId = -1;
        attackerTick = tick;
    }


    template<class Game, class Player, class Packet>
    bool impulse(Game& g, Player player, Packet packet) const {
        if (!config.enabled || !player || !packet) return false;
        const int kind = g.template call<int>("velocityPacketKind", packet);
        if (kind == 0) return false;
        if (kind == 1 && g.template call<int>("motionId", packet)
                != g.template call<int>("id", player)) return false;
        if (kind == 2 && !g.template call<bool>("explosionKnockback", packet)) return false;
        const int tick = g.template call<int>("tickCount", player);
        return tick != lastCounterTick
            && g.template call<double>("velocityHorizontal", packet) > 1.0e-7;
    }




    template<class Game, class Player, class Allow>
    Player findTarget(Game& g, Player player, Allow&& allowed) const {
        if (!config.enabled || !player) return {};
        const int tick = g.template call<int>("tickCount", player);
        if (attackerId >= 0 && tick >= attackerTick && tick - attackerTick <= 2) {
            auto cause = g.template call<Player>("entityById", attackerId);
            const double distance = targetDistance(g, player, cause, allowed);
            if (distance <= rangeSquared()) return cause;
            release(g, cause);
        }
        return {};
    }



    template<class Game, class Player, class Packet, class Listener>
    bool receive(Game& g, Player player, Packet packet, Listener listener, Player target) {
        if (!listener || !target || !impulse(g, player, packet)) return false;
        g.template call<void>("replayPacket", packet, listener);
        countering = true;
        int applied = 0;
        const int hits = std::clamp(config.counterHits, 1, 2);
        const double requested = std::clamp(config.horizontal, 0.0, 100.0) * .01;
        const double explained = hits == 2 ? .36 : .6;
        const double residual = std::min(requested, explained);
        const double firstResidual = hits == 2 ? .6 : residual;
        try {
            applied = g.template call<int>("counterImpulse", player, target,
                1, firstResidual,
                std::clamp(config.vertical, 0.0, 100.0) * .01);
        } catch (...) {
            countering = false;
            throw;
        }
        countering = false;
        if (applied > 0) {
            lastCounterTick = g.template call<int>("tickCount", player);
            if (hits == 2) {
                pendingTargetId = g.template call<int>("id", target);
                pendingTick = lastCounterTick + 1;
                pendingHorizontal = residual / .6;
            }
        }
        return true;
    }





    template<class Game, class Player, class Allow>
    void tick(Game& g, Player player, Allow&& allowed) {
        if (!config.enabled || !player || pendingTargetId < 0) return;
        const int now = g.template call<int>("tickCount", player);
        if (now < pendingTick) return;
        const int targetId = pendingTargetId;
        const double horizontal = pendingHorizontal;
        pendingTargetId = -1;
        pendingTick = -1000000;
        pendingHorizontal = 1;
        auto target = g.template call<Player>("entityById", targetId);
        if (targetDistance(g, player, target, allowed) > rangeSquared()) {
            release(g, target);
            return;
        }
        countering = true;
        try {
            g.template call<int>("counterImpulse", player, target, 1,
                std::clamp(horizontal, 0.0, .6), 1.0);
        } catch (...) {
            countering = false;
            release(g, target);
            throw;
        }
        countering = false;
        release(g, target);
    }

private:
    void clearTracking() {
        attackerId = -1;
        swingId = -1;
        attackerTick = swingTick = damageTick = lastCounterTick = -1000000;
        pendingTargetId = -1;
        pendingTick = -1000000;
        pendingHorizontal = 1;
    }
    double rangeSquared() const {
        const double range = std::clamp(config.range, 1.0, 4.5);
        return range * range;
    }
    template<class Game, class Object>
    static void release(Game& g, Object object) {
        if constexpr (requires { g.env; }) {
            if (object) g.env->DeleteLocalRef(object);
        }
    }
    template<class Game, class Player, class Allow>
    double targetDistance(Game& g, Player player, Player target, Allow& allowed) const {
        if (!target || g.same(target, player) || !g.template call<bool>("playerBody", target)
            || !g.template call<bool>("alive", target) || g.template call<bool>("spectator", target)
            || !g.template call<bool>("attackable", target) || !allowed(target)
            || !g.template call<bool>("sight", player, target))
            return std::numeric_limits<double>::infinity();
        auto box = g.call("box", target);
        auto eyes = g.call("eyes", player);
        const double distance = g.template call<double>("boxDistance", box, eyes);
        release(g, box);
        release(g, eyes);
        return distance;
    }
};
}
