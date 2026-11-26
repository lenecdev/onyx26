#pragma once
#include "inventory_filter.hpp"
#include <deque>

namespace onyx::gameplay::inventory {


struct Actions {
    struct Entry {int from,to,age{};Item beforeFrom,beforeTo,afterFrom,afterTo;};
    struct Block {Item state{};int ticks{},failures{};};
    std::deque<Entry> history;
    std::array<Block,slots> blocked{};
    static bool same(const Item& a,const Item& b) {
        if(a[occupied]!=b[occupied] || a[itemId]!=b[itemId] || a[count]!=b[count] || a[quality]!=b[quality])return false;
        for(int i=2;i<27;++i)if(a[i]!=b[i])return false;
        return true;
    }
    void reset() {history.clear();blocked={};}
    void reject(int slot,const Item& item) {
        if(slot<9 || slot>44)return;
        auto& block=blocked[slot];
        if(!same(block.state,item))block.failures=0;
        block.state=item;block.failures++;
        block.ticks=block.failures>=3?-1:40*block.failures;
    }
    void record(const Items& before,const Items& after,int from,int to=-1) {
        if(history.size()==8)history.pop_front();
        history.push_back({from,to,0,before[from],to>=0?before[to]:Item{},after[from],to>=0?after[to]:Item{}});
    }
    bool observe(const Items& items) {
        for(int i=9;i<=44;++i) {
            auto& block=blocked[i];
            if(block.ticks && !same(block.state,items[i]))block.ticks=0;
            else if(block.ticks>0)--block.ticks;
        }
        bool restored=false;
        for(auto it=history.begin();it!=history.end();) {
            const bool changed=!same(it->beforeFrom,it->afterFrom) || (it->to>=0 && !same(it->beforeTo,it->afterTo));
            const bool reverted=changed && same(items[it->from],it->beforeFrom)
                && (it->to<0 || same(items[it->to],it->beforeTo));
            if(reverted) {
                reject(it->from,items[it->from]);if(it->to>=0)reject(it->to,items[it->to]);
                restored=true;it=history.erase(it);
            } else if(++it->age>60)it=history.erase(it);
            else ++it;
        }
        return restored;
    }
    bool mask(Items& items) const {
        bool waiting=false;
        for(int i=9;i<=44;++i)if(blocked[i].ticks) {items[i][movable]=0;waiting=true;}
        return waiting;
    }
};
}
