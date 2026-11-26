#include "gameplay/velocity.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

namespace {
struct Object {
    int id{-1}, tick{}, packetKind{}, damaged{-1}, cause{-1}, swung{-1};
    double horizontal{}, distance{};
    bool player{}, alive{true}, spectator{}, attackable{true}, sight{true}, explosion{};
    std::vector<Object*> items;
    std::size_t index{};
};
struct Game {
    Object collection, iterator;
    std::vector<Object*> world;
    Object* lookup{};
    Object* replayed{};
    Object* counterTarget{};
    int counterHits{};
    int counterCalls{};
    double counterResidual{};
    double counterVertical{};
    bool* countering{};

    bool same(Object* a,Object* b) const { return a==b; }
    template<class R=Object*,class... A> R call(std::string_view name,A... values) {
        auto args=std::tuple<A...>(values...);
        if constexpr(std::is_same_v<R,int>) {
            if constexpr(sizeof...(A)==5) {
                assert(name=="counterImpulse");
                assert(countering && *countering);
                counterTarget=std::get<1>(args);counterHits=std::get<2>(args);
                counterResidual=std::get<3>(args);counterVertical=std::get<4>(args);
                ++counterCalls;return counterHits;
            } else {
                auto* object=std::get<0>(args);
                if(name=="id")return object->id;
                if(name=="tickCount")return object->tick;
                if(name=="damagedEntity")return object->damaged;
                if(name=="damageCause")return object->cause;
                if(name=="swingEntity")return object->swung;
                if(name=="velocityPacketKind")return object->packetKind;
                assert(name=="motionId");return object->id;
            }
        } else if constexpr(std::is_same_v<R,bool>) {
            auto* object=std::get<0>(args);
            if(name=="hasNext")return object->index<object->items.size();
            if(name=="explosionKnockback")return object->explosion;
            if(name=="playerBody")return object->player;
            if(name=="isPlayer")return object->player;
            if(name=="alive")return object->alive;
            if(name=="spectator")return object->spectator;
            if(name=="attackable")return object->attackable;
            assert(name=="sight");return object->sight;
        } else if constexpr(std::is_same_v<R,double>) {
            auto* object=std::get<0>(args);
            if(name=="velocityHorizontal")return object->horizontal;
            assert(name=="boxDistance");return object->distance;
        } else if constexpr(std::is_same_v<R,void>) {
            assert(name=="replayPacket");
            assert(!countering || !*countering);
            replayed=std::get<0>(args);
        } else {
            if constexpr(sizeof...(A)==0) {
                assert(name=="entities");collection.items=world;return &collection;
            } else if constexpr(std::is_same_v<std::tuple_element_t<0,std::tuple<A...>>,int>) {
                assert(name=="entityById");return lookup && lookup->id==std::get<0>(args) ? lookup : nullptr;
            } else {
                if(name=="iterator") {iterator.items=std::get<0>(args)->items;iterator.index=0;return &iterator;}
                if(name=="next")return std::get<0>(args)->items[std::get<0>(args)->index++];
                if(name=="box" || name=="eyes")return std::get<0>(args);
                assert(false);return nullptr;
            }
        }
    }
};
}

int main() {
    onyx::ModuleManager modules;
    auto& persistent=modules.add(std::make_unique<onyx::VelocityModule>());
    persistent.set_enabled(true);
    modules.reset_activity_binds();
    assert(persistent.enabled());

    onyx::VelocityModule module;
    assert(module.setting<onyx::NumberSetting>("range").value()==3);
    assert(module.setting<onyx::NumberSetting>("horizontal").value()==36);
    module.set_enabled(true);
    onyx::gameplay::Velocity velocity;velocity.configure(module.snapshot());

    Object player{.id=7,.tick=42,.player=true};
    Object attacker{.id=8,.distance=4,.player=true};
    Object farther{.id=9,.distance=8,.player=true};
    Object swing{.swung=8};
    Object damage{.damaged=7,.cause=-1};
    Object localMotion{.id=7,.packetKind=1,.horizontal=.8};
    Object remoteMotion{.id=8,.packetKind=1,.horizontal=.8};
    Object explosion{.packetKind=2,.horizontal=1,.explosion=true};
    Object emptyExplosion{.packetKind=2,.horizontal=0,.explosion=false};
    Object listener;
    Game game;game.lookup=&attacker;game.world={&farther,&attacker};game.countering=&velocity.countering;

    velocity.observe(game,&player,&swing);
    auto allow=[](Object*){return true;};


    assert(velocity.findTarget(game,&player,allow)==&attacker);
    player.tick+=2;
    velocity.observe(game,&player,&damage);
    auto target=velocity.findTarget(game,&player,allow);
    assert(target==&attacker);
    assert(velocity.receive(game,&player,&localMotion,&listener,target));
    assert(game.replayed==&localMotion && game.counterTarget==&attacker && game.counterHits==1);
    assert(game.counterCalls==1 && std::abs(game.counterResidual-.6)<1e-12);
    assert(std::abs(game.counterVertical-1)<1e-12);
    assert(!velocity.countering && !velocity.impulse(game,&player,&explosion));

    ++player.tick;game.replayed=nullptr;
    velocity.tick(game,&player,allow);
    assert(game.counterCalls==2 && game.counterTarget==&attacker && game.counterHits==1);
    assert(std::abs(game.counterResidual-.6)<1e-12 && !velocity.countering);
    assert(!velocity.impulse(game,&player,&remoteMotion));
    assert(!velocity.impulse(game,&player,&emptyExplosion));
    assert(velocity.impulse(game,&player,&explosion));
    target=velocity.findTarget(game,&player,allow);
    assert(target==&attacker && velocity.receive(game,&player,&explosion,&listener,target));

    player.tick=50;game.lookup=nullptr;game.world.clear();game.replayed=nullptr;
    assert(velocity.impulse(game,&player,&localMotion));
    assert(!velocity.findTarget(game,&player,allow));
    assert(!velocity.receive(game,&player,&localMotion,&listener,static_cast<Object*>(nullptr)));
    assert(!game.replayed);

    game.lookup=&attacker;game.world={&attacker};
    velocity.observe(game,&player,&damage);
    auto deny=[](Object*){return false;};
    assert(!velocity.findTarget(game,&player,deny));

    velocity.reset();
    assert(!velocity.impulse(game,&player,&localMotion));
    std::cout<<"PASS: Velocity staged residual, exact-cause targeting, de-duplication and fail-open policy\n";
}
