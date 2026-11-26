#include "gameplay/cheststealer.hpp"
#include "gameplay/inventory_manager.hpp"
#include "gameplay/inventory_task.hpp"
#include <cassert>
#include <iostream>
using namespace onyx::gameplay;
int main(int argc,char** argv) {
    assert(argc==2);
    std::string cp=std::string("-Djava.class.path=")+argv[1];
    JavaVMOption options[]{{cp.data(),nullptr},{const_cast<char*>("-Xcheck:jni"),nullptr}};
    JavaVMInitArgs args{};args.version=JNI_VERSION_1_8;args.nOptions=2;args.options=options;
    JavaVM* vm{};JNIEnv* env{};
    assert(JNI_CreateJavaVM(&vm,reinterpret_cast<void**>(&env),&args)==JNI_OK);
    try {
        auto test=env->FindClass("dev/onyx/bridge/ChestStealerTest");check(env);
        auto main=env->GetStaticMethodID(test,"main","([Ljava/lang/String;)V");check(env);
        env->CallStaticVoidMethod(test,main,nullptr);check(env);
        Bindings state{env->FindClass("dev/onyx/bridge/ChestStealerIntegrationTest")};check(env);Api fixture{env,state};
        Bindings production{env->FindClass("dev/onyx/bridge/GameAccess")};check(env);Api game{env,production};
        ChestStealer stealer;
        onyx::ChestStealerSnapshot config{true,true,2};
        fixture.call<void>("prepare");
        int lastClicks=0,lastTick=-1;
        for(int t=0;t<30;++t) {
            stealer.tick(game,config,false);
            int clicks=fixture.call<int>("clicks");
            if(clicks!=lastClicks) {assert(clicks==lastClicks+1);if(lastTick>=0)assert(t-lastTick==2);lastTick=t;lastClicks=clicks;}
            if(fixture.call<bool>("closed"))break;
        }
        assert(lastClicks==7 && fixture.call<bool>("closed"));fixture.call<void>("verifyLoot");


        for(int session=0;session<40;++session) {
            fixture.call<void>("prepare");fixture.call<void>("staleButtons");
            for(int t=0;t<30 && !fixture.call<bool>("closed");++t)stealer.tick(game,config,false);
            assert(fixture.call<int>("clicks")==7 && fixture.call<bool>("closed"));
            fixture.call<void>("verifyLoot");
        }
        fixture.call<void>("prepare");fixture.call<void>("staleButtons");fixture.call<void>("carry");
        for(int t=0;t<30;++t)stealer.tick(game,config,false);
        assert(fixture.call<int>("clicks")==0 && !fixture.call<bool>("closed"));
        fixture.call<void>("release");
        for(int t=0;t<30 && !fixture.call<bool>("closed");++t)stealer.tick(game,config,false);
        assert(fixture.call<int>("clicks")==7 && fixture.call<bool>("closed"));

        fixture.call<void>("prepare");fixture.call<void>("empty");
        for(int t=0;t<30;++t)stealer.tick(game,config,false);
        assert(!fixture.call<bool>("closed") && fixture.call<int>("clicks")==0);
        for(const char* scenario:{"full","shop","button"}) {
            fixture.call<void>("prepare");fixture.call<void>(scenario);
            for(int t=0;t<30;++t)stealer.tick(game,config,false);
            assert(fixture.call<int>("clicks")==0 && !fixture.call<bool>("closed"));
        }
        fixture.call<void>("prepare");config.autoClose=false;
        for(int t=0;t<30;++t)stealer.tick(game,config,false);
        assert(fixture.call<int>("clicks")==7 && !fixture.call<bool>("closed"));fixture.call<void>("verifyLoot");
        onyx::InventoryManagerModule organizer;auto filter=organizer.snapshot();config.autoClose=true;
        fixture.call<void>("prepare");
        for(int t=0;t<30;++t)stealer.tick(game,config,false,&filter);
        assert(fixture.call<int>("clicks")==0 && !fixture.call<bool>("closed"));
        organizer.toggle_whitelist(18);filter=organizer.snapshot();
        for(int t=0;t<30 && !fixture.call<bool>("closed");++t)stealer.tick(game,config,false,&filter);
        assert(fixture.call<int>("clicks")==6 && fixture.call<bool>("closed") && fixture.call<bool>("onlyFlintLeft"));
        fixture.call<void>("prepare");fixture.call<void>("gear");filter.discardWeaker=true;
        for(int t=0;t<30 && !fixture.call<bool>("closed");++t)stealer.tick(game,config,false,&filter);
        assert(fixture.call<int>("clicks")==1 && fixture.call<bool>("closed") && fixture.call<bool>("ironLeft"));
        fixture.call<void>("prepare");config.enabled=false;
        for(int t=0;t<30;++t)stealer.tick(game,config,false);
        assert(fixture.call<int>("clicks")==0);
        fixture.call<void>("inventoryScreen");
        onyx::InventoryManagerModule dropModule;dropModule.set_enabled(true);auto dropConfig=dropModule.snapshot();
        InventoryManager sorter;
        sorter.tick(game,dropConfig,false,game.call("player"),scaffold::Config::Blocks{});
        assert(fixture.call<int>("thrown")==6 && fixture.call<bool>("dropResult"));
        assert(!game.call<bool>("imThrow",5) && !game.call<bool>("imThrow",45));
        fixture.call<void>("restoreJunk");
        for(int tick=0;tick<10;++tick)sorter.tick(game,dropConfig,false,game.call("player"),scaffold::Config::Blocks{});
        assert(fixture.call<int>("thrown")==6);
        fixture.call<void>("cursorRecoveryTest");
        sorter.hold(game,false);
        InventoryTask badTask,healthyTask;bool cleaned=false,disabled=false;int goodTicks=0;
        badTask.run(game,true,"Inventory test fixture",[&]{fixture.call<void>("failInventory");},
            [&]{cleaned=true;},[&]{disabled=true;});
        assert(badTask.failed && cleaned && disabled && !env->ExceptionCheck());
        badTask.run(game,true,"Inventory test fixture",[]{assert(false);},[]{},[]{});
        healthyTask.run(game,true,"Independent task",[&]{++goodTicks;},[]{},[]{});
        assert(goodTicks==1 && !healthyTask.failed);
        badTask.run(game,false,"Inventory test fixture",[]{},[]{},[]{});
        badTask.run(game,true,"Inventory test fixture",[&]{++goodTicks;},[]{},[]{});
        assert(!badTask.failed && goodTicks==2);
        stealer.reset(game);
    } catch(const JavaError& error) {env->Throw(error.error.get());env->ExceptionDescribe();return 1;}
    assert(vm->DestroyJavaVM()==JNI_OK);
    std::cout<<"PASS: native ChestStealer -> production JNI -> vanilla chest transfer; 40 stale-input reopenings, cursor pause/resume, delay, GUI rejection, full inventory, session reset and auto-close\n";
}
