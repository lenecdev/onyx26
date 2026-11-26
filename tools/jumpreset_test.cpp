#include "gameplay/jumpreset.hpp"
#include <cassert>
#include <iostream>
#include <string_view>
#include <tuple>
#include <type_traits>

struct Player {
    bool alive=true, passenger=false, flying=false, fallFlying=false, climb=false,
         water=false, lava=false, noGravity=false;
};
struct Game {
    bool screen=false, held=true;
    int calls{}, cap{};
    template<class R, class... Args> R call(const char* raw, Args... args) {
        const std::string_view name=raw;
        auto values=std::tuple(args...);
        if constexpr(std::is_same_v<R, void>) {

            assert(name=="jumpResetDelay");
            cap=std::get<1>(values);++calls;
        } else {
            if constexpr(sizeof...(args)==0) {
                if(name=="jumpDown")return held;
                assert(name=="screenOpen");return screen;
            } else {
                const auto* p=std::get<0>(values);
                if(name=="alive")return p->alive;
                if(name=="passenger")return p->passenger;
                if(name=="flying")return p->flying;
                if(name=="fallFlying")return p->fallFlying;
                if(name=="climb")return p->climb;
                if(name=="water")return p->water;
                if(name=="lava")return p->lava;
                assert(name=="noGravity");return p->noGravity;
            }
        }
    }
};
int main() {
    onyx::ModuleManager modules;
    modules.add(std::make_unique<onyx::JumpResetModule>());
    auto* module=dynamic_cast<onyx::JumpResetModule*>(modules.find("jumpreset"));
    assert(module && !module->enabled() && module->snapshot().delay==3);
    assert(module->settings.size()==1 && module->settings[0].id=="delay");
    Game g;Player p;onyx::gameplay::JumpReset jump;
    jump.tick(g,&p,false);assert(g.calls==0);
    module->set_enabled(true);jump.configure(module->snapshot());
    jump.tick(g,&p,false);assert(g.calls==1 && g.cap==4);
    for(int delay=0;delay<=8;++delay) {
        module->setting<onyx::NumberSetting>("delay").set(delay);
        jump.configure(module->snapshot());jump.tick(g,&p,false);
        assert(g.cap==delay+1);
    }
    const int before=g.calls;
    g.held=false;jump.tick(g,&p,false);g.held=true;
    g.screen=true;jump.tick(g,&p,false);g.screen=false;
    jump.tick(g,&p,true);jump.tick(g,static_cast<Player*>(nullptr),false);
    for(auto member:{&Player::passenger,&Player::flying,&Player::fallFlying,&Player::climb,
                     &Player::water,&Player::lava,&Player::noGravity}) {
        p.*member=true;jump.tick(g,&p,false);p.*member=false;
    }
    p.alive=false;jump.tick(g,&p,false);p.alive=true;
    assert(g.calls==before);
    module->set_enabled(false);jump.configure(module->snapshot());jump.tick(g,&p,false);
    assert(g.calls==before);
    module->set_enabled(true);jump.configure(module->snapshot());jump.reset();jump.tick(g,&p,false);
    assert(g.calls==before);
    modules.reset_activity_binds();assert(!module->enabled());
    std::cout<<"PASS: JumpReset source defaults, cooldown cap, held-input gating, exclusions and lifecycle\n";
}
