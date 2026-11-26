#pragma once
#include <array>
#include <cmath>
#include "scaffold/planner.hpp"

namespace onyx::gameplay::inventory {


constexpr int categories=23, armorBase=23, occupied=27, movable=28, group=29, count=30, capacity=31, itemId=32, quality=33, protectedItem=34, stride=35, slots=46;


struct Completion {
    bool changed{};
    int idle{};
    void reset() {changed=false;idle=0;}
    void action(bool moved) {changed|=moved;idle=0;}
    bool ready(bool enabled) {
        if(!enabled || !changed){idle=0;return false;}
        if(++idle<3)return false;
        reset();return true;
    }
};
using Items=std::array<std::array<double,stride>,slots>;
inline bool scaffoldBlock(const scaffold::Stack& stack,const scaffold::Config::Blocks& config) {
    return stack.fullCube && scaffold::validStack(stack,config);
}
struct Move { int from{-1}, to{-1}; explicit operator bool() const {return from>=0;} };


inline Move mergePlan(const Items& items,const std::array<int,9>& presets) {
    auto slot=[](int rank) {return rank<9?36+rank:rank;};
    auto partial=[&](int i) {
        return (i<36 || presets[i-36]!=0) && items[i][movable]>0
            && items[i][group]>0 && items[i][count]>0 && items[i][count]<items[i][capacity];
    };
    for(int rank=0;rank<36;++rank) {
        const int to=slot(rank);
        if(!partial(to))continue;
        for(int later=rank+1;later<36;++later) {
            const int from=slot(later);
            if(partial(from) && items[from][group]==items[to][group])return {from,to};
        }
    }
    return {};
}
inline Move plan(const Items& items,const std::array<int,9>& presets,bool armor,const std::array<int,9>& exact={}) {
    std::array<bool,slots> reserved{};
    for(int h=0;h<9;++h)if(presets[h]==0 && exact[h]==0)reserved[36+h]=true;
    auto usable=[&](int i) {return !reserved[i] && items[i][movable]>0;};
    auto best=[&](int category,int current) {
        int found=current;
        double score=current>=0?items[current][category]:0;
        for(int i=9;i<=44;++i)if(usable(i) && std::isfinite(items[i][category]) && items[i][category]>score+1e-7) {
            score=items[i][category];found=i;
        }
        return found;
    };
    if(armor)for(int a=5;a<=8;++a)if(items[a][movable]>0) {
        int candidate=best(armorBase+a-5,a);
        if(candidate!=a)return {candidate,a};
    }


    std::array<int,9> desired;desired.fill(-1);
    for(int h=0;h<9;++h) {
        int category=presets[h],to=36+h;
        if(exact[h]!=0) {
            int source=-1;double score=-1;

            if(usable(to) && items[to][itemId]==exact[h]) {source=to;score=items[to][quality];}
            for(int i=9;i<=44;++i)if(usable(i) && items[i][itemId]==exact[h] && items[i][quality]>score+1e-7) {
                source=i;score=items[i][quality];
            }
            if(source>=0){desired[h]=source;reserved[source]=true;}
            continue;
        }
        if(category<2 || category>=categories || category==9)continue;
        int current=usable(to)&&items[to][category]>0?to:-1;
        int source=best(category,current);
        if(source>=0) {desired[h]=source;reserved[source]=true;}
    }



    for(int h=0;h<9;++h) {
        if(presets[h]<2 || presets[h]>=categories || desired[h]>=0)continue;
        int to=36+h;
        int current=usable(to)&&items[to][9]>0?to:-1;
        int source=best(9,current);
        if(source>=0) {desired[h]=source;reserved[source]=true;}
    }
    int empty=-1;
    for(int i=9;i<=35;++i)if(items[i][occupied]==0 && items[i][movable]>0){empty=i;break;}
    for(int h=0;h<9;++h) {
        int from=desired[h],to=36+h;
        if(from<0 || from==to || items[to][movable]<=0)continue;


        if(from>=36 && items[to][occupied]>0 && empty>=0)return {to,empty};
        return {from,to};
    }
    for(int h=0;h<9;++h) {
        int to=36+h;
        if(presets[h]!=0 && desired[h]<0 && items[to][occupied]>0 && items[to][movable]>0 && empty>=0)
            return {to,empty};
    }
    return {};
}
}
