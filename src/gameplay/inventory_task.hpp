#pragma once
#include "game_api.hpp"
#include <cstdio>

namespace onyx::gameplay {


struct InventoryTask {
    bool failed{};
    template<class Work,class Cleanup,class Disable>
    void run(Api& g,bool enabled,const char* name,Work&& work,Cleanup&& cleanup,Disable&& disable) noexcept {
        if(!enabled)failed=false;
        if(failed)return;
        try {work();return;}
        catch(const JavaError& error) {
            if(error.error) {g.env->Throw(error.error.get());g.env->ExceptionDescribe();g.env->ExceptionClear();}
        }
        catch(const std::exception& error) {std::fprintf(stderr,"[onyx] %s: %s\n",name,error.what());}
        catch(...) {std::fprintf(stderr,"[onyx] %s: unexpected failure\n",name);}
        failed=true;
        std::fprintf(stderr,"[onyx] %s stopped after an inventory error; other modules remain active.\n",name);
        try {cleanup();} catch(...) {if(g.env->ExceptionCheck())g.env->ExceptionClear();}
        try {disable();} catch(...) {if(g.env->ExceptionCheck())g.env->ExceptionClear();}
    }
};
}
