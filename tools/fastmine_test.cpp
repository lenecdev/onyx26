#include "gameplay/fastmine.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string_view>
#include <tuple>
#include <type_traits>

using namespace onyx;
using namespace onyx::gameplay;



struct Game {
    bool creative=false, shears=false, leftDown=false;
    int delay=0, delaySets=0;
    float progress=0; int progressSets=0;
    template<class R=int,class... Args> R call(const char* raw,Args... args) {
        std::string_view name=raw;
        auto values=std::tuple(args...);
        if constexpr(std::is_same_v<R,bool>) {
            if(name=="fmCreative")return creative;
            if(name=="fmShears")return shears;
            assert(name=="fmLeftDown" && sizeof...(args)==0);return leftDown;
        } else if constexpr(std::is_same_v<R,int>) {
            assert(name=="fmHitDelay" && sizeof...(args)==0);return delay;
        } else if constexpr(std::is_same_v<R,float>) {
            assert(name=="fmProgress" && sizeof...(args)==0);return progress;
        } else {
            static_assert(std::is_same_v<R,void>);
            if constexpr(sizeof...(args)==1) {
                if constexpr(std::is_same_v<std::tuple_element_t<0,decltype(values)>,int>) {
                    assert(name=="fmHitDelay");delay=std::get<0>(values);++delaySets;
                } else {
                    assert(name=="fmProgress");progress=std::get<0>(values);++progressSets;
                }
            } else assert(!"unexpected call");
        }
    }
};
int main() {
    FastMine mine;Game g;
    mine.tick(g);
    assert(!g.delaySets && !g.progressSets);

    FastMineSnapshot on;on.enabled=true;on.cooldown=3;on.boost=2;
    mine.configure(on);
    g.delay=5;mine.tick(g);
    assert(g.delaySets==1 && g.delay==3);
    mine.tick(g);assert(g.delaySets==1);
    on.cooldown=0;mine.configure(on);g.delay=0;mine.tick(g);
    assert(g.delaySets==2 && g.delay==0);

    on.cooldown=5;on.boost=1;mine.configure(on);
    mine.tick(g);assert(g.delaySets==2 && !g.progressSets);


    on.boost=2;mine.configure(on);
    g.leftDown=true;g.progress=0;mine.tick(g);assert(!g.progressSets);
    g.progress=.2f;mine.tick(g);
    assert(g.progressSets==1 && g.progress==static_cast<float>(1.0-1.0/2.0));
    g.progress=.7f;mine.tick(g);assert(g.progressSets==1);
    g.progress=.2f;g.leftDown=false;mine.tick(g);assert(g.progressSets==1);
    g.leftDown=true;


    g.creative=true;g.progress=.2f;mine.tick(g);
    assert(g.progressSets==1);
    on.cooldown=0;on.skipCreative=false;mine.configure(on);
    g.delay=4;mine.tick(g);
    assert(g.delaySets==3 && g.delay==0 && g.progressSets==1);


    on.skipShears=true;mine.configure(on);
    g.shears=true;g.creative=false;g.delay=4;mine.tick(g);
    assert(g.delaySets==3 && g.progressSets==1);

    ModuleManager modules;auto& module=static_cast<FastMineModule&>(modules.add(std::make_unique<FastMineModule>()));
    assert(module.category==Category::Player && !module.enabled());
    const auto defaults=module.snapshot();
    assert(defaults.cooldown==5 && defaults.boost==1
        && defaults.skipCreative && !defaults.skipShears);
    module.set_enabled(true);
    module.setting<NumberSetting>("hit_cooldown").set(2);
    module.setting<NumberSetting>("dig_boost").set(1.5);
    module.setting<BooleanSetting>("skip_creative").value=false;
    module.setting<BooleanSetting>("skip_shears").value=true;
    module.bind.set(66);
    ModuleManager restored;restored.add(std::make_unique<FastMineModule>());
    assert(apply_config(restored,serialize_config(modules)).empty());
    auto* result=static_cast<FastMineModule*>(restored.find("fastmine"));
    const auto snap=result->snapshot();
    assert(result->enabled() && snap.cooldown==2 && std::abs(snap.boost-1.5)<1e-9
        && !snap.skipCreative && snap.skipShears && snap.epoch!=defaults.epoch);
    assert(result->bind.matches(66));
    std::cout<<"PASS: FastMine cooldown cap, dig boost, mouse and creative gates, shears and config round-trip\n";
}
