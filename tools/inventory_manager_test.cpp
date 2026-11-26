#include "gameplay/inventory_filter.hpp"
#include "gameplay/inventory_actions.hpp"
#include "modules/inventory_manager.hpp"
#include "modules/cheststealer.hpp"
#include <cassert>
#include <iostream>
#include <random>
#include <algorithm>
using namespace onyx::gameplay::inventory;
Items inventory() {Items out{};for(int i=5;i<=44;++i)out[i][movable]=1;return out;}
void item(Items& s,int slot,int category,double score) {s[slot][occupied]=1;s[slot][category]=score;}
void apply(Items& s,Move move) {
    assert(move.from>=9 && move.from<=44 && move.to>=5 && move.to<=44);
    assert(s[move.from][occupied]>0);
    assert(s[move.from][movable]>0 && s[move.to][movable]>0);
    std::swap(s[move.from],s[move.to]);
}
void settle(Items& s,const std::array<int,9>& presets,bool armor=true) {
    for(int i=0;i<150;++i) {auto move=plan(s,presets,armor);if(!move)return;apply(s,move);}
    assert(false && "Inventory sorting did not converge");
}
void stack(Items& s,int slot,int kind,int amount,int limit) {
    item(s,slot,9,amount);s[slot][group]=kind;s[slot][count]=amount;s[slot][capacity]=limit;
}
void merge(Items& s,Move move) {
    assert(s[move.from][group]==s[move.to][group]);
    const double transferred=std::min(s[move.from][count],s[move.to][capacity]-s[move.to][count]);
    assert(transferred>0);
    s[move.from][count]-=transferred;s[move.to][count]+=transferred;
    s[move.from][9]=s[move.from][count];s[move.to][9]=s[move.to][count];
    if(s[move.from][count]==0) {s[move.from]={};s[move.from][movable]=1;}
    assert(s[move.to][count]<=s[move.to][capacity]);
}
void mergeAndSort(Items& s,const std::array<int,9>& presets) {
    for(int i=0;i<150;++i) {
        if(auto move=mergePlan(s,presets))merge(s,move);
        else if(auto move=plan(s,presets,false))apply(s,move);
        else return;
    }
    assert(false && "Merge/sort loop did not converge");
}
int main() {
    onyx::ChestStealerModule chest;
    assert(!chest.enabled() && chest.settings.size()==2);
    assert(chest.snapshot().delay==2 && chest.snapshot().autoClose);
    {
        auto before=inventory();item(before,9,2,7);before[9][itemId]=3;before[9][count]=1;
        item(before,36,2,4);before[36][itemId]=4;before[36][count]=1;
        auto after=before;std::swap(after[9],after[36]);
        Actions actions;actions.record(before,after,9,36);
        assert(!actions.observe(after));assert(actions.observe(before));
        auto masked=before;assert(actions.mask(masked) && masked[9][movable]==0 && masked[36][movable]==0);
        for(int tick=0;tick<40;++tick)actions.observe(before);
        masked=before;assert(!actions.mask(masked));
        actions.reject(9,before[9]);actions.reject(9,before[9]);
        for(int tick=0;tick<200;++tick)actions.observe(before);
        masked=before;assert(actions.mask(masked));
        before[9][itemId]=7;actions.observe(before);masked=before;assert(!actions.mask(masked));
        actions.reset();assert(actions.history.empty());
        auto protectedItems=inventory();item(protectedItems,9,18,1);protectedItems[9][protectedItem]=1;
        onyx::InventoryManagerModule defaultModule;
        assert(discard(protectedItems,defaultModule.snapshot())<0);
    }
    Completion completion;
    for(int i=0;i<20;++i)assert(!completion.ready(true));
    completion.action(false);
    for(int i=0;i<20;++i)assert(!completion.ready(true));
    completion.action(true);
    assert(!completion.ready(true) && !completion.ready(true) && completion.ready(true));
    assert(!completion.ready(true));
    completion.action(true);completion.reset();
    for(int i=0;i<20;++i)assert(!completion.ready(true));
    completion.action(true);assert(!completion.ready(false));
    assert(!completion.ready(true));completion.action(true);
    assert(!completion.ready(true) && !completion.ready(true) && completion.ready(true));
    onyx::InventoryManagerModule module;
    assert(!module.enabled() && module.settings.size()==25);
    for(int i=1;i<=9;++i)assert(module.setting<onyx::SelectSetting>("slot"+std::to_string(i)).options().size()==categories);
    assert(module.whitelisted(2) && module.whitelisted(8) && module.whitelisted(9) && module.whitelisted(16) && module.whitelisted(-2));
    assert(!module.whitelisted(18));
    module.assign(0,3);assert(!module.whitelisted(2) && module.whitelisted(3));
    module.assign(0,2);module.toggle_whitelist(2);assert(!module.whitelisted(2));
    module.toggle_whitelist(2);assert(module.whitelisted(2));
    {
        auto filter=module.snapshot();auto inv=inventory();
        item(inv,9,18,2);inv[9][itemId]=101;
        assert(discard(inv,filter)==9);
        item(inv,10,2,7);item(inv,36,2,9);
        inv[9]={};assert(discard(inv,filter)==-1);
        filter.discardWeaker=true;assert(discard(inv,filter)==10);
        inv[10][2]=9;assert(discard(inv,filter)==10);
        inv[10][2]=10;assert(discard(inv,filter)==-1);
        assert(!redundant(inv[10],10,inv));
        inv=inventory();item(inv,5,23,5);item(inv,9,23,3);
        assert(discard(inv,filter)==9);inv[9][23]=6;assert(discard(inv,filter)==-1);
        inv=inventory();item(inv,36,2,10);item(inv,37,2,5);filter.slots[1]=2;assert(discard(inv,filter)==-1);
        inv=inventory();item(inv,36,18,3);filter.slots[0]=0;assert(discard(inv,filter)==-1);
        filter.slots[0]=2;assert(discard(inv,filter)==36);
        filter.filterReady=false;assert(discard(inv,filter)==-1);
        filter=module.snapshot();filter.allowedItems.push_back(101);inv=inventory();item(inv,9,18,2);inv[9][itemId]=101;
        assert(discard(inv,filter)==-1);inv[9][itemId]=102;assert(discard(inv,filter)==9);
        filter.discardWeaker=true;inv=inventory();item(inv,6,24,5);item(inv,9,24,5);
        assert(discard(inv,filter)==9);
        inv=inventory();item(inv,9,24,5);item(inv,10,24,5);
        assert(!redundant(inv[9],9,inv) && redundant(inv[10],10,inv));
        inv=inventory();item(inv,36,2,20);item(inv,9,4,2);
        assert(!redundant(inv[9],9,inv));
    }
    const std::array<int,9> defaults{2,8,9,9,9,9,9,9,16};
    assert(module.snapshot().slots==defaults && module.snapshot().armor && module.snapshot().delay==2);
    onyx::gameplay::scaffold::Stack block;
    block.blockId="minecraft:stone";block.count=64;block.blockItem=block.standable=block.fullCube=true;
    onyx::gameplay::scaffold::Config::Blocks rules;
    assert(scaffoldBlock(block,rules));
    block.fullCube=false;assert(!scaffoldBlock(block,rules));block.fullCube=true;
    block.falling=true;assert(!scaffoldBlock(block,rules));block.falling=false;
    block.blockId="minecraft:tnt";assert(!scaffoldBlock(block,rules));
    block.blockId="minecraft:stone";rules.disallowed.push_back(block.blockId);assert(!scaffoldBlock(block,rules));
    std::array<int,9> p{};p[0]=2;p[1]=3;
    auto s=inventory();item(s,9,2,9);item(s,36,2,4);item(s,37,3,8);
    auto move=plan(s,p,false);assert(move.from==9 && move.to==36);
    settle(s,p);assert(s[36][2]==9 && s[9][2]==4);
    s=inventory();item(s,37,2,9);item(s,36,22,16);item(s,10,3,8);
    move=plan(s,p,false);assert(move.from==36 && move.to==9);settle(s,p);
    assert(s[36][2]==9 && s[37][3]==8 && s[9][22]==16);

    s=inventory();for(int i=9;i<=44;++i)item(s,i,22,i);s[40][2]=9;s[9][3]=8;p[4]=1;
    settle(s,p);assert(s[36][2]==9 && s[37][3]==8);
    int count=0;for(int i=9;i<=44;++i)count+=s[i][occupied]>0;assert(count==36);
    s=inventory();p.fill(0);p[0]=2;p[1]=2;item(s,9,2,10);item(s,10,2,9);item(s,11,2,8);
    settle(s,p);assert(s[36][2]==10 && s[37][2]==9);

    s=inventory();p[1]=0;item(s,37,2,20);item(s,9,2,10);settle(s,p);assert(s[37][2]==20 && s[36][2]==10);
    s=inventory();item(s,5,23,2);item(s,9,23,8);s[5][movable]=0;
    settle(s,p);assert(s[5][23]==2);s[5][movable]=1;settle(s,p);assert(s[5][23]==8 && s[9][23]==2);
    s=inventory();p.fill(1);item(s,36,22,16);settle(s,p);assert(!s[36][occupied] && s[9][22]==16);

    s=inventory();p=defaults;item(s,9,2,8);item(s,10,9,64);item(s,11,9,32);item(s,12,16,12);
    settle(s,p);assert(s[36][2]==8 && s[37][9]==64 && s[38][9]==32 && s[44][16]==12);
    item(s,13,8,3);settle(s,p);assert(s[37][8]==3 && s[38][9]==64 && s[39][9]==32);

    s=inventory();item(s,9,9,64);item(s,10,9,32);settle(s,p);
    assert(s[36][9]==64 && s[37][9]==32 && !s[38][occupied]);

    s=inventory();p.fill(0);p[0]=1;item(s,9,9,64);settle(s,p);assert(!s[36][occupied]);

    s=inventory();p=defaults;stack(s,37,1,55,64);stack(s,9,1,20,64);
    move=mergePlan(s,p);assert(move.from==9 && move.to==37);merge(s,move);
    assert(s[37][onyx::gameplay::inventory::count]==64 && s[9][onyx::gameplay::inventory::count]==11);
    s=inventory();stack(s,44,2,15,16);stack(s,9,2,2,16);merge(s,mergePlan(s,p));
    assert(s[44][onyx::gameplay::inventory::count]==16 && s[9][onyx::gameplay::inventory::count]==1);
    s=inventory();stack(s,9,1,1,64);stack(s,10,1,2,64);
    move=mergePlan(s,p);assert(move.from==10 && move.to==9);merge(s,move);
    assert(!s[10][occupied] && s[9][onyx::gameplay::inventory::count]==3);
    p.fill(0);s=inventory();stack(s,36,1,10,64);stack(s,9,1,10,64);assert(!mergePlan(s,p));
    p=defaults;s=inventory();stack(s,9,1,10,64);stack(s,10,2,10,64);assert(!mergePlan(s,p));

    std::mt19937 stacksRandom(19);
    for(int run=0;run<2000;++run) {
        s=inventory();std::array<double,4> totals{},after{};
        for(int i=9;i<=44;++i) {
            int kind=1+stacksRandom()%3,limit=kind==3?16:64,amount=1+stacksRandom()%limit;
            stack(s,i,kind,amount,limit);totals[kind]+=amount;
        }
        p=defaults;mergeAndSort(s,p);
        for(int i=9;i<=44;++i)if(s[i][group]>0) {
            after[static_cast<int>(s[i][group])]+=s[i][onyx::gameplay::inventory::count];
            assert(s[i][onyx::gameplay::inventory::count]<=s[i][capacity]);
        }
        assert(totals==after);
    }

    s=inventory();p=defaults;std::array<int,9> exact{};exact[0]=101;
    item(s,9,2,20);s[9][itemId]=100;s[9][quality]=20;
    item(s,10,2,4);s[10][itemId]=101;s[10][quality]=4;
    item(s,11,2,8);s[11][itemId]=101;s[11][quality]=8;
    move=plan(s,p,false,exact);assert(move.from==11 && move.to==36);
    module.catalogue.push_back({100,"minecraft:iron_sword","Iron Sword",{}});
    module.assign(0,23);assert(module.snapshot().exact[0]==101 && module.choice(0)==23);
    module.assign(0,2);assert(module.snapshot().exact[0]==0 && module.choice(0)==2);
    assert(!module.setting_visible("slot1") && !module.setting_visible("item1") && module.setting_visible("auto_close"));

    std::mt19937 rng(519);
    for(int run=0;run<3000;++run) {
        s=inventory();for(int& preset:p)preset=rng()%categories;
        for(int i=9;i<=44;++i)if(run%2==0 || rng()%3) {
            item(s,i,2+rng()%21,1+rng()%20);
            if(rng()%2)s[i][19]=1+rng()%10;
            if(rng()%4==0)s[i][23+rng()%4]=1+rng()%10;
        }
        auto original=s;
        settle(s,p);
        for(int h=0;h<9;++h)if(p[h]==0)assert(s[36+h]==original[36+h]);
        std::sort(s.begin()+5,s.begin()+45);std::sort(original.begin()+5,original.begin()+45);
        assert(s==original && "Sorting lost or duplicated an item");
    }
    std::cout<<"PASS: inventory assignment, armor, occupied/full slots, Keep, duplicates, conservation, stack merging and convergence\n";
}
