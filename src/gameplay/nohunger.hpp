#pragma once
#include "modules/nohunger.hpp"

namespace onyx::gameplay {
















struct NoHunger {
    NoHungerSnapshot config;
    bool sending{};
    bool known{};
    bool serverGround{};
    double serverY{};

    void configure(NoHungerSnapshot next) {
        if (next.epoch != config.epoch) known = false;
        config = next;
    }
    void reset() { *this = {}; }
    bool hidesSprint(bool scaffold) const { return config.enabled && config.sprint && !scaffold; }

    template<class Game, class Player>
    bool hidesSprint(Game& g, Player player, bool scaffold) const {
        return hidesSprint(scaffold) && player && !g.template call<bool>("nhWet", player);
    }





    static bool ground(bool client, double rise, bool server, bool exempt) {
        if (exempt || rise < 0) return client;
        if (rise > 0 && server) return true;
        return false;
    }

    template<class Game, class Player, class Connection, class Packet, class Listener>
    bool outgoing(Game& g, Player player, Connection connection, Packet packet, Listener listener,
                  bool flush, bool scaffold) {
        if (!config.enabled || sending || !player) return false;
        if (hidesSprint(g, player, scaffold) && config.sprintHits && g.template call<int>("attackTarget", packet) >= 0
            && g.template call<bool>("sprinting", player)) {
            send(g, connection, g.template call<>("nhSprintCommand", player, true), nullptr, false);
            send(g, connection, packet, listener, flush);
            send(g, connection, g.template call<>("nhSprintCommand", player, false), nullptr, flush);
            return true;
        }
        if (!g.template call<bool>("movePacket", packet)) return false;
        const bool client = g.template call<bool>("nhGround", packet);
        const bool positioned = g.template call<bool>("nhHasPosition", packet);
        const double y = positioned ? g.template call<double>("nhY", packet) : serverY;
        bool wanted = client;
        if (config.ground && known)
            wanted = ground(client, positioned ? y - serverY : 0.0, serverGround,
                            g.template call<bool>("nhExempt", player));
        if (positioned) { serverY = y; known = true; }
        serverGround = wanted;
        if (wanted == client) return false;
        send(g, connection, g.template call<>("nhWithGround", packet, wanted), listener, flush);
        return true;
    }

private:
    template<class Game, class Connection, class Packet, class Listener>
    void send(Game& g, Connection connection, Packet packet, Listener listener, bool flush) {
        sending = true;
        try { g.template call<void>("scSendHeld", connection, packet, listener, flush); }
        catch (...) { sending = false; throw; }
        sending = false;
    }
};
}
