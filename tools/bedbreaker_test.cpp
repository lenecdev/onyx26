#include "gameplay/aura.hpp"
#include "onyx/jni.hpp"
#include "modules/bedbreaker.hpp"
#include "modules/killaura.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <iostream>
#include <map>

using namespace onyx;
using namespace onyx::gameplay;
namespace bb=onyx::gameplay::bedbreaker;
struct World final : bb::World {
    std::map<bb::Pos,bb::Block> blocks;
    bb::Block block(bb::Pos p) override {
        if(auto it=blocks.find(p);it!=blocks.end())return it->second;
        return {true,false,true,{p.origin(),p.origin()+bb::Vec{1,1,1}}};
    }
    std::vector<bb::Pos> beds(bb::Pos origin,int r) override {
        std::vector<bb::Pos> out;
        for(auto [p,b]:blocks)if(b.bed && std::abs(p.x-origin.x)<=r && std::abs(p.y-origin.y)<=r && std::abs(p.z-origin.z)<=r)out.push_back(p);
        return out;
    }
    void put(bb::Pos p,bool bed,double speed=1) {blocks[p]={true,bed,false,{p.origin(),p.origin()+bb::Vec{1,bed?.5625:1,1}},std::nullopt,speed,2};}
};
void policy() {
    World w;const bb::Pos bed{2,0,0},other{2,0,1},top{2,1,0};
    w.put(bed,true);w.put(other,true);w.blocks[bed].otherHalf=other;w.blocks[other].otherHalf=bed;
    const bb::Vec eyes{0,1.6,0};
    const auto plan=[&](std::optional<bb::Pos> current={},std::optional<bb::Pos> digging={},std::set<bb::Pos> ignore={}) {return bb::plan(w,eyes,{0,0,0},4.5,current,digging,ignore);};
    assert(plan() && plan()->target==bed);
    assert(!plan({}, {}, {bed,other}));
    assert(!bb::plan(w,eyes,{0,0,0},1,{}, {}, {}));
    for(auto half:{bed,other})for(auto face:{bb::Face::Up,bb::Face::North,bb::Face::East,bb::Face::South,bb::Face::West}) {
        auto p=scaffold::adjacent(half,face);if(p!=bed && p!=other)w.put(p,false,1);
    }
    w.blocks[top].speed=10;
    auto p=plan();assert(p && p->target==top);
    const bb::Pos cover{1,0,0};
    p=plan(bed,cover);assert(p && p->target==cover);
    w.blocks[cover].speed=-1;
    p=plan(bed,cover);assert(p && p->target==top);
    w.blocks.erase(top);
    p=plan(bed,cover);assert(p && p->target==bed);
    w.put(top,false,-1);
    for(auto& [pos,b]:w.blocks)if(!b.bed)b.speed=-1;
    assert(!plan(bed));
    w.blocks[top].loaded=false;
    assert(!plan(bed));
    w.blocks.erase(scaffold::adjacent(other,bb::Face::East));
    assert(plan(bed)->target==bed);
    w.put({-1,0,0},true);
    assert(plan(bed)->bed==bed);
    w.blocks[bed].bed=false;
    assert(plan(bed)->bed!=bed);
    const auto aim=bb::Aim::toward(eyes,bb::Vec{2,.5,0},{});
    auto input=scaffold::rotateInput({true},-aim.yaw);
    assert(input.moving() && std::isfinite(aim.pitch));
    bb::Priority priority;
    assert(!priority.yield(true,true,false,0));
    assert(priority.yield(true,true,true,0));
    assert(priority.yield(true,true,false,399'999'999));
    assert(!priority.yield(true,true,false,400'000'000));
    assert(priority.yield(true,true,true,500'000'000));
    assert(!priority.yield(true,false,true,500'000'001));
    assert(!priority.yield(false,true,true,500'000'002));
    ModuleManager modules;auto& module=modules.add(std::make_unique<BedBreakerModule>());
    module.set_enabled(true);module.setting<BooleanSetting>("prioritize_killaura").value=true;
    module.setting<NumberSetting>("range").set(5.5);module.bind.set(66);
    ModuleManager restored;restored.add(std::make_unique<BedBreakerModule>());
    assert(apply_config(restored,serialize_config(modules)).empty());
    auto* result=static_cast<BedBreakerModule*>(restored.find("bedbreaker"));
    assert(result->enabled() && result->snapshot().range==5.5 && result->snapshot().prioritizeKillAura);
    assert(result->bind.matches(66));
}
void integration(JNIEnv* env,jclass fixture) {
    Runtime s;s.bindings.type=fixture;s.stopped=false;
    Api g{env,s.bindings};auto player=g.call("player");
    s.owner.reset(env,player);s.world.reset(env,g.call("world"));

    s.friends.file.reset(env,player);
    KillAuraModule aura;aura.set_enabled(true);
    aura.setting<SelectSetting>("block_mode").set(0);
    aura.setting<NumberSetting>("switch_delay").set(20);
    aura.setting<SelectSetting>("rotation").set(0);
    aura.setting<BooleanSetting>("sensitivity_fix").value=false;
    aura.setting<NumberSetting>("aim_spread").set(0);
    aura.setting<MultiSelectSetting>("targets").set(5,true);
    s.configure(g,Config(aura.snapshot()));
    BedBreakerSnapshot config;config.enabled=true;config.prioritizeKillAura=true;
    s.bedbreaker.configure(g,config,player);
    const auto boolean=[&](const char* key,bool v) {auto f=env->GetStaticFieldID(fixture,key,"Z");check(env);env->SetStaticBooleanField(fixture,f,v);};
    const auto integer=[&](const char* key) {auto f=env->GetStaticFieldID(fixture,key,"I");check(env);return env->GetStaticIntField(fixture,f);};
    const auto time=[&](jlong v) {auto f=env->GetStaticFieldID(fixture,"now","J");check(env);env->SetStaticLongField(fixture,f,v);};
    const auto tick=[&] {onyx::LocalFrame frame(env,256);assert(frame);s.auraTick(g,player);};
    tick();assert(s.bedbreaker.owns() && s.bedbreaker.aim && !s.target.value);
    assert(integer("slot")==2 && integer("serverSlot")==2 && integer("mines")==1);
    time(50'000'000);tick();assert(!s.bedbreaker.aim && integer("mines")==2);
    boolean("enemy",true);time(100'000'000);tick();
    assert(!s.bedbreaker.owns() && s.target.value && s.rotation.active);
    assert(integer("slot")==0 && integer("serverSlot")==0 && integer("stops")==1 && integer("mines")==2);
    auto events=env->GetStaticObjectField(fixture,env->GetStaticFieldID(fixture,"events","Ljava/lang/String;"));check(env);
    assert(g.string(events).ends_with(u"stop,select0,sync0,"));
    time(150'000'000);tick();assert(s.rotation.active && s.targetAge==1 && integer("stops")==1);
    boolean("enemy",false);time(200'000'000);tick();assert(!s.bedbreaker.owns() && !s.target.value);
    time(550'000'000);tick();assert(s.bedbreaker.owns());

    config.prioritizeKillAura=false;s.bedbreaker.configure(g,config,player);
    boolean("enemy",true);tick();assert(s.bedbreaker.owns() && !s.target.value && !s.rotation.active);

    boolean("bed",false);tick();assert(!s.bedbreaker.owns() && s.target.value && s.rotation.active);
    boolean("bed",true);boolean("enemy",false);tick();assert(s.bedbreaker.owns());
    boolean("screen",true);tick();assert(!s.bedbreaker.owns() && integer("slot")==0);
    boolean("screen",false);tick();assert(s.bedbreaker.owns());
    s.scaffold.config.enabled=true;tick();assert(!s.bedbreaker.owns() && integer("slot")==0);
    s.scaffold.config.enabled=false;
    config.keepRotation=true;s.bedbreaker.configure(g,config,player);tick();
    time(650'000'000);tick();assert(s.bedbreaker.aim);
    config.enabled=false;++config.epoch;s.bedbreaker.configure(g,config,player);
    assert(!s.bedbreaker.owns() && !s.bedbreaker.aim && integer("slot")==0);

    s.bedbreaker.receive(g,g.text("Protect your bed and destroy the enemy bed"));
    s.bedbreaker.teleported(g,player);time(3'650'000'000);s.bedbreaker.track(g);
    assert(s.bedbreaker.ownBeds.size()==2);
    config.enabled=true;++config.epoch;s.bedbreaker.configure(g,config,player);tick();assert(!s.bedbreaker.owns());
    config.ignoreOwnBed=false;s.bedbreaker.configure(g,config,player);tick();assert(s.bedbreaker.owns());
    const int stops=integer("stops");
    s.bedbreaker.reset(g,nullptr);
    assert(integer("stops")==stops && integer("slot")==2 && s.bedbreaker.ownBeds.empty());
    assert(!s.bedbreaker.owns() && !s.bedbreaker.aim && s.bedbreaker.previousSlot==-1);
    s.reset(g);s.owner.reset(env);s.world.reset(env);


    auto access=env->FindClass("dev/onyx/bridge/GameAccess");check(env);assert(access);
    for(const auto& [key,id]:s.bindings.methods) {
        const auto split=key.find('(');
        assert(env->GetStaticMethodID(access,key.substr(0,split).c_str(),key.substr(split).c_str()));
        check(env);
    }
}
int main(int argc,char** argv) {
    policy();assert(argc==2);
    std::string cp=std::string("-Djava.class.path=")+argv[1];
    JavaVMOption options[]{{cp.data(),nullptr},{const_cast<char*>("-Xcheck:jni"),nullptr}};
    JavaVMInitArgs args{};args.version=JNI_VERSION_1_8;args.nOptions=2;args.options=options;
    JavaVM* vm{};JNIEnv* env{};
    assert(JNI_CreateJavaVM(&vm,reinterpret_cast<void**>(&env),&args)==JNI_OK);
    try {auto fixture=env->FindClass("BedBreakerFixture");check(env);assert(fixture);integration(env,fixture);}
    catch(const JavaError& e) {env->Throw(e.error.get());env->ExceptionDescribe();return 1;}
    assert(!env->ExceptionCheck());assert(vm->DestroyJavaVM()==JNI_OK);
    std::cout<<"PASS: BedBreaker planning, config, live KillAura arbitration, slot restoration, flick/keep rotations, lifecycle and own-bed tracking\n";
}
