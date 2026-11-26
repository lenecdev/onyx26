#pragma once
#include "inventory_plan.hpp"
#include "modules/inventory_manager.hpp"
#include <algorithm>

namespace onyx::gameplay::inventory {
using Item=std::array<double,stride>;
inline bool allowed(const Item& item,const InventoryManagerSnapshot& filter) {
    if(!filter.filterReady || item[occupied]<=0)return false;
    if(std::find(filter.allowedItems.begin(),filter.allowedItems.end(),static_cast<int>(item[itemId]))!=filter.allowedItems.end())return true;
    for(int i=2;i<27;++i)if(filter.allowed[i] && item[i]>0)return true;
    return false;
}

inline bool redundant(const Item& candidate,int slot,const Items& owned) {
    auto rank=[](int i) {return i<0?1000:i<9?i:i>=36?10+i-36:30+i;};
    bool gear=false;
    for(int c:{2,3,4,5,7,10,11,12,13,14,15,17,21,23,24,25,26})if(candidate[c]>0) {
        gear=true;bool retained=false;
        for(int i=5;i<=44;++i)if(i!=slot && (owned[i][c]>candidate[c]+1e-7
                || (std::abs(owned[i][c]-candidate[c])<=1e-7 && rank(i)<rank(slot)))) {retained=true;break;}
        if(!retained)return false;
    }
    return gear;
}
inline bool wanted(const Item& item,const Items& owned,const InventoryManagerSnapshot& filter) {
    return allowed(item,filter) && (!filter.discardWeaker || !redundant(item,-1,owned));
}
inline int discard(const Items& items,const InventoryManagerSnapshot& filter) {
    if(!filter.filterReady)return -1;
    for(int i=9;i<=44;++i) {
        if(items[i][occupied]<=0 || items[i][movable]<=0 || items[i][protectedItem]>0)continue;

        if(i>=36 && filter.slots[i-36]==0 && filter.exact[i-36]==0)continue;
        if(!allowed(items[i],filter))return i;


        bool requested=false;
        if(i>=36) {
            int h=i-36,preset=filter.slots[h];
            requested=filter.exact[h]>0?items[i][itemId]==filter.exact[h]
                :preset>=2 && preset<categories && items[i][preset]>0;
        }
        if(!requested && filter.discardWeaker && redundant(items[i],i,items))return i;
    }
    return -1;
}
}
