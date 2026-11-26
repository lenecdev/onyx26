#include "gameplay/aura.hpp"
#include "modules/killaura.hpp"
#include "modules/aimbot.hpp"
#include <cassert>
#include <iostream>
using namespace onyx;
using namespace onyx::gameplay;
void integration(JNIEnv* env,jclass fixture) {
    Runtime s; s.bindings.type=fixture; s.stopped=false;
    Api g{env,s.bindings};auto player=g.call("player");
    s.owner.reset(env,player);s.world.reset(env,g.call("world"));
    KillAuraModule aura; s.configure(g,Config(aura.snapshot()));
    auto boolean=[&](const char* key,bool value) {auto field=env->GetStaticFieldID(fixture,key,"Z");check(env);env->SetStaticBooleanField(fixture,field,value);};
    AimbotSnapshot aim;aim.enabled=true;aim.aim=false;
    s.host.aimbot=[&]{return aim;};
    assert(s.aimbotTick(g) && s.projectileActive && s.rotation.active);
    assert(s.rotates(g,player) && s.movement(g,player));
    assert(!s.rotates(g,g.call("world")));
    assert(s.rotation.pitch<0 && std::abs(s.rotation.yaw)<.001);
    const auto launchYaw=s.rotation.yaw, launchPitch=s.rotation.pitch;
    auto preview=s.projectilePreview(g,player,player,1);
    assert(preview && preview->yaw==launchYaw && preview->pitch==launchPitch);
    assert(!s.projectilePreview(g,player,g.call("world"),1));
    assert(!s.projectilePreview(g,g.call("world"),player,1));
    s.projectilePreviousYaw=179;s.projectileSampleYaw=-179;
    preview=s.projectilePreview(g,player,player,.5f);
    assert(preview && std::abs(preview->yaw-180)<.001);
    assert(s.rotation.yaw==launchYaw && s.rotation.pitch==launchPitch);
    aim.items=0;assert(!s.aimbotTick(g));assert(!s.projectilePreview(g,player,player,1));aim.items=8191;
    boolean("projectileBlocked",true);assert(!s.aimbotTick(g));boolean("projectileBlocked",false);
    boolean("screen",true);assert(!s.aimbotTick(g));boolean("screen",false);
    s.scaffold.config.enabled=true;assert(!s.aimbotTick(g));s.scaffold.config.enabled=false;
    auto field=env->GetStaticFieldID(fixture,"projectileItem","I");check(env);env->SetStaticIntField(fixture,field,2);
    aim.aim=true;aim.mobs=true;aim.straight=false;

    assert(!s.aimbotTick(g));
    aim.straight=true;assert(s.aimbotTick(g) && std::abs(s.rotation.yaw)<.001);
    const auto normalPearlPitch=s.rotation.pitch;
    boolean("pearlTop",true);
    assert(s.aimbotTick(g) && s.rotation.pitch<normalPearlPitch && !s.projectileHasTarget);
    boolean("projectileBlocked",true);assert(!s.aimbotTick(g));
    boolean("projectileBlocked",false);boolean("pearlTop",false);
    assert(s.aimbotTick(g) && std::abs(s.rotation.pitch-normalPearlPitch)<.001);

    env->SetStaticIntField(fixture,field,0);
    boolean("hasTarget",true);s.friends.file.reset(env,player);
    aim.straight=false;aim.extrapolation=true;
    assert(s.aimbotTick(g) && s.rotation.yaw<0);
    aim.extrapolation=false;
    assert(s.aimbotTick(g) && std::abs(s.rotation.yaw)<.001);
    boolean("secondTarget",true);
    assert(s.aimbotTick(g) && s.projectileTargetId==2);
    boolean("primaryBlocked",true);
    assert(!s.aimbotTick(g));
    boolean("primaryBlocked",false);boolean("secondTarget",false);
    assert(s.aimbotTick(g));
    const auto centerPitch=s.rotation.pitch;
    boolean("partialCover",true);
    assert(s.aimbotTick(g) && s.rotation.pitch<centerPitch);
    boolean("partialCover",false);boolean("hasTarget",false);aim.straight=true;aim.aim=false;
    s.projectileHasSentPosition=true;s.projectileSentPosition={0,0,0};
    assert(s.aimbotTick(g) && std::abs(s.projectileInherited[0]-.3)<1e-8 && s.rotation.yaw>0);
    s.projectileSentPosition={.3,0,0};
    assert(s.aimbotTick(g) && std::abs(s.projectileInherited[0])<1e-8 && std::abs(s.rotation.yaw)<.001);


    boolean("hasTarget",true);aim.aim=true;aim.straight=false;s.projectileHasSentPosition=false;
    auto speed=env->GetStaticFieldID(fixture,"shotSpeed","D");check(env);
    env->SetStaticIntField(fixture,field,3);env->SetStaticDoubleField(fixture,speed,3);
    boolean("shotReady",false);s.projectileActive=false;s.rotation.reset();
    assert(!s.aimbotTick(g) && s.projectilePreviewValid && s.projectileHasTarget);
    assert(!s.projectileActive && !s.rotation.active);
    preview=s.projectilePreview(g,player,player,0);
    assert(preview && preview->pitch==s.projectileSamplePitch && s.projectileSpeed==3);
    const auto fullPitch=preview->pitch, fullTime=s.projectileFlightTicks;
    boolean("shotReady",true);env->SetStaticDoubleField(fixture,speed,1.5);
    auto tick=env->GetStaticFieldID(fixture,"sampleTick","I");check(env);
    env->SetStaticIntField(fixture,tick,env->GetStaticIntField(fixture,tick)+1);
    assert(s.aimbotTick(g));preview=s.projectilePreview(g,player,player,1);
    assert(preview && preview->pitch==s.rotation.pitch && preview->pitch<fullPitch);
    assert(s.projectileSpeed==1.5 && s.projectileFlightTicks>fullTime);
    assert(s.projectilePreviousSpeed==3 && s.projectilePreviousFlightTicks==fullTime);
    const float shotPitch=s.rotation.pitch;
    for(float alpha : {0.f,.25f,.5f,.75f,1.f}) {
        preview=s.projectilePreview(g,player,player,alpha);
        assert(preview && std::abs(preview->pitch-(fullPitch+(shotPitch-fullPitch)*alpha))<1e-5);
        assert(s.rotation.pitch==shotPitch);
    }

    env->SetStaticIntField(fixture,tick,env->GetStaticIntField(fixture,tick)+1);
    env->SetStaticDoubleField(fixture,speed,2);
    assert(s.aimbotTick(g));
    preview=s.projectilePreview(g,player,player,0);
    assert(preview && preview->pitch==shotPitch && s.projectilePreviousSpeed==1.5);
    env->SetStaticDoubleField(fixture,speed,0);
    assert(!s.aimbotTick(g) && !s.projectilePreviewValid);
    env->SetStaticIntField(fixture,field,6);env->SetStaticDoubleField(fixture,speed,2.5);
    boolean("shotReady",false);s.projectileActive=false;s.rotation.reset();
    assert(!s.aimbotTick(g) && s.projectilePreviewValid && !s.rotation.active);
    assert(s.projectilePreview(g,player,player,.5f));
    boolean("shotReady",true);assert(s.aimbotTick(g) && s.projectileSpeed==2.5);

    auto targetId=env->GetStaticFieldID(fixture,"targetId","I");check(env);
    env->SetStaticIntField(fixture,field,0);boolean("useHeld",true);
    assert(s.aimbotTick(g) && s.projectileLockedTarget==2);
    env->SetStaticIntField(fixture,targetId,3);
    assert(!s.aimbotTick(g) && s.projectileLockedTarget==2);
    boolean("useHeld",false);
    assert(s.aimbotTick(g) && s.projectileTargetId==3 && s.projectileLockedTarget==-1);
    for(int item : {3,4,5,6}) {
        env->SetStaticIntField(fixture,field,item);boolean("useHeld",true);
        env->SetStaticIntField(fixture,targetId,2);assert(s.aimbotTick(g) && s.projectileTargetId==2);
        env->SetStaticIntField(fixture,targetId,3);assert(s.aimbotTick(g) && s.projectileTargetId==3);
        assert(s.projectileLockedTarget==-1);
    }
    boolean("useHeld",false);
    env->SetStaticIntField(fixture,field,12);
    aim.extrapolation=false;s.projectileHasSentPosition=true;s.projectileSentPosition={-1,0,0};
    assert(s.aimbotTick(g) && s.projectileItem==12 && s.projectileHasTarget);
    assert(s.projectileInherited==projectile::Vec{} && s.projectileSpeed==1);
    assert(s.projectileFlightTicks<20 && std::abs(s.rotation.yaw)<.001);
    assert(s.projectilePreview(g,player,player,1));
    boolean("projectileBlocked",true);assert(!s.aimbotTick(g));boolean("projectileBlocked",false);
    aim.items&=~(1<<12);assert(!s.aimbotTick(g));aim.items|=1<<12;
    boolean("useHeld",true);assert(s.aimbotTick(g) && s.projectileLockedTarget==3);
    env->SetStaticIntField(fixture,targetId,4);assert(!s.aimbotTick(g));
    boolean("useHeld",false);assert(s.aimbotTick(g) && s.projectileTargetId==4);
    AimbotModule module;assert(module.snapshot().items&(1<<12));
    module.setting<MultiSelectSetting>("items").set(12,false);
    assert(!(module.snapshot().items&(1<<12)) && (module.snapshot().items&1));
    boolean("hasTarget",false);assert(!s.aimbotTick(g) && !s.projectilePreviewValid);
    aim.enabled=false;assert(!s.aimbotTick(g));assert(!s.projectilePreview(g,player,player,1));
    s.projectileActive=false;s.rotation.reset();assert(!s.rotates(g,player));
    s.friends.file.reset(env);s.projectileStack.reset(env);s.owner.reset(env);s.world.reset(env);
    auto access=env->FindClass("dev/onyx/bridge/GameAccess");check(env);assert(access);
    for(const auto& [key,id]:s.bindings.methods) {
        auto split=key.find('(');
        assert(env->GetStaticMethodID(access,key.substr(0,split).c_str(),key.substr(split).c_str()));check(env);
    }
}
int main(int argc,char** argv) {
    assert(argc==2);std::string cp=std::string("-Djava.class.path=")+argv[1];
    JavaVMOption options[]{{cp.data(),nullptr},{const_cast<char*>("-Xcheck:jni"),nullptr}};
    JavaVMInitArgs args{};args.version=JNI_VERSION_1_8;args.nOptions=2;args.options=options;
    JavaVM* vm{};JNIEnv* env{};assert(JNI_CreateJavaVM(&vm,reinterpret_cast<void**>(&env),&args)==JNI_OK);
    try {auto fixture=env->FindClass("AimbotFixture");check(env);assert(fixture);integration(env,fixture);}
    catch(const JavaError& e) {env->Throw(e.error.get());env->ExceptionDescribe();return 1;}
    assert(!env->ExceptionCheck());assert(vm->DestroyJavaVM()==JNI_OK);
    std::cout<<"PASS: Aimbot JNI, fireballs, shared rotation, item selection, pearl exclusion and arbitration\n";
}
