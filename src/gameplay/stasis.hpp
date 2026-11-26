#pragma once
#include "modules/stasis.hpp"
#include <array>
#include <string>

namespace onyx::gameplay {


struct Stasis {
    StasisSnapshot config;
    bool frozen{};
    int frozenAt{}, delay{};
    std::array<double,3> saved{};

    template<class Game,class Player> void freeze(Game& g,Player player,bool value) {
        if(player) {
            if(value) {
                auto velocity=g.template call<>("motion",player);
                saved={g.template call<double>("vx",velocity),g.template call<double>("vy",velocity),
                       g.template call<double>("vz",velocity)};
                frozenAt=g.template call<int>("tickCount",player);
            } else g.template call<void>("stasisVelocity",player,saved[0],saved[1],saved[2]);
        }
        frozen=value && player;
    }
    template<class Game,class Player> void reset(Game& g,Player player) {
        if(config.enabled || frozen || delay>0)freeze(g,player,false);
        config={};frozen=false;delay=frozenAt=0;saved={};
    }
    template<class Game,class Player> void configure(Game& g,StasisSnapshot next,Player player) {
        const bool changed=next.epoch!=config.epoch || next.enabled!=config.enabled;
        if(changed) {

            if(config.enabled || (next.epoch!=config.epoch && next.epoch-config.epoch>1)) {
                freeze(g,player,false);delay=0;
            }
            if(next.enabled)delay=2;
        }
        config=next;
    }
    template<class Game,class Player> void preUpdate(Game& g,Player player) {
        if(!config.enabled || !player)return;
        if(delay>0 && --delay==0)freeze(g,player,true);
        if(frozen) {
            g.template call<void>("stasisVelocity",player,0.0,0.0,0.0);
            if(config.pulse>2 && g.template call<int>("tickCount",player)-frozenAt>=config.pulse) {
                freeze(g,player,false);delay=1;
            }
        }
    }
    template<class Game,class Input> Input input(Game& g,Input original) const {
        if(!config.enabled || (!frozen && delay!=1))return original;
        return g.template call<Input>("input",false,false,false,false,
            g.template call<bool>("inputJump",original),g.template call<bool>("inputShift",original),
            g.template call<bool>("inputSprint",original));
    }


    template<class Game,class Player,class Packet> void receive(Game& g,Player player,Packet packet) {
        if(!frozen || !player)return;
        if(g.template call<bool>("positionPacket",packet)) {
            freeze(g,player,false);delay=3;
        } else if(g.template call<bool>("motionPacket",packet)
            && g.template call<int>("motionId",packet)==g.template call<int>("id",player)) {
            freeze(g,player,false);delay=4;
        }
    }
    template<class Game> bool hypixel(Game& g) const {
        if(g.template call<bool>("stasisSingleplayer"))return false;
        const auto host=g.string(g.template call<>("serverAddress"));
        if(host.empty())return false;
        if(host.ends_with(u"hypixel.net"))return true;
        return g.string(g.template call<>("lower",g.template call<>("stasisTabHeader"))).find(u"hypixel.net")!=std::u16string::npos;
    }
    template<class Game,class Player,class Connection,class Packet,class Listener>
    bool outgoing(Game& g,Player player,Connection connection,Packet packet,Listener listener,bool flush) {
        if(!frozen || !player || !g.template call<bool>("movePacket",packet)
            || g.template call<bool>("stasisLookOnly",packet) || !hypixel(g))return false;

        g.template call<void>("scSendHeld",connection,g.template call<>("stasisLook",player),listener,flush);
        return true;
    }
};
}
