#pragma once
#include "inventory_filter.hpp"
#include "inventory_actions.hpp"
#include "modules/inventory_manager.hpp"
#include "game_api.hpp"
#include "scaffold/runtime.hpp"
#include <algorithm>

namespace onyx::gameplay {
struct InventoryManager {
    int cooldown{};
    inventory::Completion completion;
    inventory::Actions actions;
    inventory::Items pendingBefore{};
    int pendingFrom{-1},pendingTo{-1},pendingTicks{};
    bool holding{};
    void hold(Api& g,bool value) {
        if(holding || value)g.call<void>("imHoldOpen",value);
        holding=value;
    }
    void tick(Api& g,const InventoryManagerSnapshot& config,bool blocked,jobject player,const scaffold::Config::Blocks& blocks) {
        const int recovering=g.call<int>("imRecover",std::clamp(config.delay,1,10),config.enabled && !blocked);
        if(recovering) {
            completion.idle=0;
            if(recovering==1) {hold(g,config.enabled && config.preventClose && ++pendingTicks<12);return;}
            hold(g,false);cooldown=recovering==2?std::clamp(config.delay,1,10)-1:10;
            completion.action(recovering==2);
            if(pendingFrom>=0) {
                auto data=static_cast<jdoubleArray>(g.call("imSnapshot"));
                if(data && g.env->GetArrayLength(data)==inventory::slots*inventory::stride) {
                    auto after=pendingBefore;
                    g.env->GetDoubleArrayRegion(data,pendingFrom*inventory::stride,inventory::stride,after[pendingFrom].data());
                    if(pendingTo>=0)g.env->GetDoubleArrayRegion(data,pendingTo*inventory::stride,inventory::stride,after[pendingTo].data());
                    check(g.env);
                    if(recovering==2)actions.record(pendingBefore,after,pendingFrom,pendingTo);
                    else {actions.reject(pendingFrom,after[pendingFrom]);if(pendingTo>=0)actions.reject(pendingTo,after[pendingTo]);}
                }
            }
            pendingFrom=pendingTo=-1;return;
        }
        pendingFrom=pendingTo=-1;
        if(!config.enabled || blocked) {hold(g,false);cooldown=0;completion.reset();actions.reset();return;}
        auto data=static_cast<jdoubleArray>(g.call("imSnapshot"));
        if(!data) {hold(g,false);cooldown=0;completion.reset();actions.reset();return;}
        if(g.env->GetArrayLength(data)!=inventory::slots*inventory::stride)return;
        inventory::Items items{};

        for(int i=0;i<inventory::slots;++i)
            g.env->GetDoubleArrayRegion(data,i*inventory::stride,inventory::stride,items[i].data());
        check(g.env);
        if(actions.observe(items)) {cooldown=20;completion.idle=0;hold(g,false);}
        if(cooldown>0) {hold(g,holding && config.preventClose);--cooldown;return;}
        auto before=items;
        const bool waiting=actions.mask(items);
        int buffer=-1;
        for(int h=0;h<9;++h)if(config.slots[h]!=0 && items[36+h][inventory::movable]>0) {
            if(buffer<0)buffer=h;
            if(items[36+h][inventory::occupied]==0) {buffer=h;break;}
        }
        auto performed=[&](bool moved,int from,int to=-1) {
            if(g.call<bool>("imPending")) {
                pendingBefore=before;pendingFrom=from;pendingTo=to;pendingTicks=0;
                cooldown=0;completion.idle=0;return;
            }
            completion.action(moved);
            cooldown=moved?std::clamp(config.delay,1,10)-1:10;
            if(!moved) {actions.reject(from,before[from]);if(to>=0)actions.reject(to,before[to]);hold(g,false);return;}
            auto post=static_cast<jdoubleArray>(g.call("imSnapshot"));
            if(!post || g.env->GetArrayLength(post)!=inventory::slots*inventory::stride)return;
            auto after=before;
            g.env->GetDoubleArrayRegion(post,from*inventory::stride,inventory::stride,after[from].data());
            if(to>=0)g.env->GetDoubleArrayRegion(post,to*inventory::stride,inventory::stride,after[to].data());
            check(g.env);actions.record(before,after,from,to);
        };
        if(auto merge=inventory::mergePlan(items,config.slots); merge && (merge.from>=36 || merge.to>=36 || buffer>=0)) {
            hold(g,config.preventClose);
            const bool moved=g.call<bool>("imMerge",merge.from,merge.to,buffer);
            performed(moved,merge.from,merge.to);
            return;
        }
        Ref placement,canPlace;
        scaffold::NativeWorld world(g,player,placement,canPlace);
        auto bag=g.call("scInventory",player);
        for(int i=9;i<=44;++i)if(items[i][9]>0) {
            const int index=i>=36?i-36:i;
            auto stack=world.stack(g.call("scStack",bag,index),index);
            if(!inventory::scaffoldBlock(stack,blocks))items[i][9]=0;
        }

        auto whitelistOnly=config;whitelistOnly.discardWeaker=false;
        const int junk=inventory::discard(items,whitelistOnly);
        if(junk>=0) {
            hold(g,config.preventClose);bool moved=g.call<bool>("imThrow",junk);
            performed(moved,junk);return;
        }
        auto move=inventory::plan(items,config.slots,config.armor,config.exact);
        if(move) {
            hold(g,config.preventClose);
            const bool moved=g.call<bool>("imMove",move.from,move.to,buffer);
            performed(moved,move.from,move.to);
        } else {
            const int weak=inventory::discard(items,config);
            if(weak>=0) {
                hold(g,config.preventClose);bool moved=g.call<bool>("imThrow",weak);
                performed(moved,weak);return;
            }
            hold(g,false);
            if(waiting) {completion.idle=0;return;}
            if(completion.ready(config.autoClose))g.call<void>("imClose");
        }
    }
};
}
