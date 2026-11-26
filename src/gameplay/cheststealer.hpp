#pragma once
#include "game_api.hpp"
#include "inventory_filter.hpp"
#include "scaffold/runtime.hpp"
#include "modules/cheststealer.hpp"
#include <algorithm>

namespace onyx::gameplay {
struct ChestStealer {
    Ref menu;
    inventory::Completion completion;
    int cooldown{};
    bool rejected{};
    void reset(Api& g) {
        menu.reset(g.env); completion.reset(); cooldown=0; rejected=false;
    }
    void tick(Api& g,const ChestStealerSnapshot& config,bool blocked,const InventoryManagerSnapshot* filter=nullptr,const scaffold::Config::Blocks* blocks=nullptr) {
        if(!config.enabled || blocked) {reset(g);return;}
        auto current=g.call("csMenu");
        if(!current) {reset(g);return;}
        if(!g.same(current,menu)) {
            reset(g);menu.reset(g.env,current);

            cooldown=std::max(3,config.delay);
        }
        if(rejected)return;
        if(cooldown>0) {--cooldown;return;}
        if(!g.call<bool>("csSafe",current)) {rejected=true;return;}

        if(!g.call<bool>("csReady")) {completion.idle=0;return;}
        int slot=-1;bool remaining=false;
        if(filter) {
            if(!filter->filterReady)return;
            auto data=static_cast<jdoubleArray>(g.call("csFilterData",current));
            if(!data)return;
            int rows=g.env->GetArrayLength(data)/inventory::stride;
            if(rows!=73 && rows!=100)return;
            inventory::Items owned{};
            for(int i=0;i<inventory::slots;++i)g.env->GetDoubleArrayRegion(data,i*inventory::stride,inventory::stride,owned[i].data());
            check(g.env);
            Ref placement,canPlace;
            scaffold::NativeWorld world(g,g.call("player"),placement,canPlace);
            for(int i=46;i<rows;++i) {
                inventory::Item item{};
                g.env->GetDoubleArrayRegion(data,i*inventory::stride,inventory::stride,item.data());check(g.env);
                if(item[9]>0 && blocks) {
                    auto stack=world.stack(g.call("csStack",current,i-46),i-46);
                    if(!inventory::scaffoldBlock(stack,*blocks))item[9]=0;
                }
                if(!inventory::wanted(item,owned,*filter))continue;
                remaining=true;
                if(item[inventory::movable]>0) {slot=i-46;break;}
            }
        } else {
            remaining=!g.call<bool>("csEmpty",current);
            if(remaining)slot=g.call<int>("csNext",current);
        }
        if(!remaining) {
            if(completion.ready(config.autoClose))g.call<void>("csClose",current);
            return;
        }
        completion.idle=0;

        if(slot<0)return;
        const bool moved=g.call<bool>("csMove",current,slot);
        completion.action(moved);
        if(!moved)rejected=true;
        cooldown=std::clamp(config.delay,1,20)-1;
    }
};
}
