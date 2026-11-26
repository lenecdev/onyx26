#include "gameplay/speed.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <string_view>
#include <tuple>
#include <type_traits>
struct Player {bool alive=true,riding=false,flying=false,elytra=false,climbing=false,water=false,lava=false,noGravity=false,ground=false;};
struct Vec {double x{},y{},z{};};



struct Game {
    Vec motion{};Vec built{};bool screen=false;int setCalls=0,nodelayCalls=0;
    template<class R=Vec*,class... Args> R call(const char* raw,Args... args) {
        auto values=std::tuple(args...);
        std::string_view name=raw;
        if constexpr(std::is_same_v<R,void>) {
            if constexpr(sizeof...(args)==2) { assert(name=="setMotion"); motion=*std::get<1>(values); ++setCalls; }
            else { assert(name=="nodelayJump"); ++nodelayCalls; }
            return;
        } else if constexpr(std::is_same_v<R,bool>) {
            if constexpr(sizeof...(args)==0) { assert(name=="screenOpen"); return screen; }
            else {
                auto* p=std::get<0>(values);
                if(name=="alive")return p->alive;
                if(name=="passenger")return p->riding;
                if(name=="flying")return p->flying;
                if(name=="fallFlying")return p->elytra;
                if(name=="climb")return p->climbing;
                if(name=="water")return p->water;
                if(name=="lava")return p->lava;
                if(name=="noGravity")return p->noGravity;
                assert(name=="ground");return p->ground;
            }
        } else if constexpr(std::is_same_v<R,double>) {
            auto* v=std::get<0>(values);
            if(name=="vx")return v->x;
            if(name=="vy")return v->y;
            assert(name=="vz");return v->z;
        } else {
            if constexpr(sizeof...(args)==1) { assert(name=="motion"); return &motion; }
            else {
                assert(name=="vec");
                built={std::get<0>(values),std::get<1>(values),std::get<2>(values)};
                return &built;
            }
        }
    }
};
int main() {
    Game g;Player p;onyx::gameplay::Speed s;

    {
        onyx::SpeedModule module;
        auto snap=module.snapshot();
        assert(!snap.enabled && snap.assist && !snap.lowhop && !snap.strafe);
        assert(std::abs(snap.multiplier-1.05)<1e-9 && std::abs(snap.jitter-0.3)<1e-9 && std::abs(snap.pull-0.03)<1e-9);
    }

    s.configure({false,1,true,true,true,1.2,0.0,0.05});
    p.ground=true;assert(!s.jump(g,&p,true));
    s.tick(g,&p);assert(g.setCalls==0);

    s.configure({true,2,true,false,false,1.05,0.0,0.05});
    p.ground=false;assert(!s.jump(g,&p,true));
    p.ground=true;assert(!s.jump(g,&p,false));
    assert(s.jump(g,&p,true));
    assert(g.nodelayCalls==0);
    g.screen=true;assert(!s.jump(g,&p,true));g.screen=false;
    p.water=true;assert(!s.jump(g,&p,true));p.water=false;

    s.configure({true,3,true,true,false,1.05,0.0,0.05});
    assert(s.jump(g,&p,true) && g.nodelayCalls==1);

    s.configure({true,4,true,false,false,1.05,0.0,0.05});
    p.ground=false;g.motion={0.3,0.33,0};s.tick(g,&p);assert(g.setCalls==0);

    s.configure({true,5,false,false,true,1.10,0.0,0.05});
    s.observe(true,true);
    p.ground=true;s.tick(g,&p);
    p.ground=false;g.motion={0.33,0.33,0};s.tick(g,&p);
    const double floor_=0.33-0.2;
    double envelope=std::max(0.33*0.91,floor_);
    assert(g.setCalls==1);
    assert(std::abs(std::hypot(g.motion.x,g.motion.z)-envelope*1.10)<1e-9);
    assert(g.motion.y==0.33);

    s.observe(true,false);
    g.motion={0.28,0.24,0};s.tick(g,&p);
    envelope=std::max(envelope*0.91,floor_);
    assert(g.setCalls==2 && std::abs(std::hypot(g.motion.x,g.motion.z)-envelope*1.10)<1e-9);

    for(int i=0;i<40;i++) { g.motion={0.5,-0.2,0}; s.tick(g,&p); }
    assert(std::abs(s.envelope_-floor_)<1e-9 && g.setCalls==2);


    s.configure({true,6,false,true,true,1.10,0.0,0.05});
    s.observe(true,false);
    p.ground=true;s.tick(g,&p);
    p.ground=false;g.motion={0.6,0.36,0};s.tick(g,&p);
    assert(g.motion.x==0.6 && g.motion.y==0.36 && g.setCalls==2);

    p.ground=true;s.tick(g,&p);
    p.ground=false;g.motion={0.28,-0.08,0};s.tick(g,&p);
    assert(g.motion.x==0.28 && g.setCalls==2);

    s.configure({true,7,false,true,false,1.05,0.0,0.05});
    s.observe(true,true);
    p.ground=true;s.tick(g,&p);
    p.ground=false;g.motion={0.3,0.42,0};s.tick(g,&p);
    assert(g.setCalls==3 && std::abs(g.motion.y-0.37)<1e-9 && g.motion.x==0.3);
    g.motion={0.3,-0.1,0};s.tick(g,&p);
    assert(g.motion.y==-0.1 && g.setCalls==3);

    s.configure({true,8,false,true,true,1.10,0.0,0.05});
    s.observe(true,true);
    p.ground=true;s.tick(g,&p);
    p.ground=false;g.motion={0.33,0.33,0};s.tick(g,&p);
    assert(g.setCalls==4);
    s.backoff();
    for(int i=0;i<40;i++) { g.motion={0.1,0.2,0}; s.tick(g,&p); }
    assert(g.setCalls==4);
    g.motion={0.1,0.2,0};s.tick(g,&p);
    assert(g.setCalls==5);

    s.configure({true,9,false,false,true,1.10,0.0,0.05});
    assert(s.envelope_==0 && s.grounded_ && s.backoff_==0);

    p.ground=false;g.motion={std::numeric_limits<double>::infinity(),0.3,0};s.tick(g,&p);

    onyx::ModuleManager modules;modules.add(std::make_unique<onyx::SpeedModule>());
    auto* module=modules.find("speed");module->bind.set(71);module->set_enabled(true);
    modules.reset_activity_binds();assert(!module->enabled());
    std::cout<<"PASS: Speed defaults, assist hop timing, lowhop pull, strafe envelope decay and floor, knockback pass-through, back-off, lifecycle and panic\n";
}
