#pragma once
#include "module_manager.hpp"
#include <cmath>
namespace onyx {
class NoRenderModule final : public Module {
public:
    bool burning{};
    float fire_reveal{};
    int hurt_player{-1},last_hurt{};
    float hurt_age{1},hurt_from{};
    bool hurt_glow() const {return enabled() && setting<BooleanSetting>("hurtcam").value && setting<SelectSetting>("hurt_mode").value()==1;}
    bool hurt_visible() const {return hurt_glow() && hurt_age<.75f;}
    float hurt_strength() const {
        if(!hurt_visible())return 0;
        const float t=std::clamp(hurt_age/.045f,0.f,1.f);
        const float rise=hurt_from+(1-hurt_from)*t*t*(3-2*t);
        const float tail=std::clamp((.75f-hurt_age)/.12f,0.f,1.f);
        return rise*std::exp(-std::max(0.f,hurt_age-.045f)/.18f)*tail*tail*(3-2*tail);
    }
    void observe_hurt(int timer,int player) {
        timer=std::max(0,timer);
        if(player!=hurt_player || player<0 || !hurt_glow()) {hurt_age=1;hurt_from=0;}
        else if(timer>last_hurt) {hurt_from=hurt_strength();hurt_age=0;}
        hurt_player=player;last_hurt=timer;
    }
    void tick_hurt(float delta) {
        if(!hurt_glow()) {hurt_age=1;hurt_from=0;return;}
        if(std::isfinite(delta))hurt_age=std::min(1.f,hurt_age+std::clamp(delta,0.f,.1f));
    }
    NoRenderModule() : Module("norender","NoRender",Category::Visual) {
        settings={
            {"hurtcam","Hurt camera",BooleanSetting{true}},
            {"hurt_mode","Hurt camera mode",SelectSetting{{"Remove","Glow"}}},
            {"hurt_color","Hurt glow color",ColorSetting{0xf05b68}},
            {"fov","FOV effects",BooleanSetting{true}},
            {"invisibility","Invisibility effect",BooleanSetting{true}},
            {"server_particles","Server particles",BooleanSetting{true}},
            {"particles","All vanilla particles",BooleanSetting{false}},
            {"shield","Low shield",BooleanSetting{true}},
            {"blindness","Blindness",BooleanSetting{true}},
            {"darkness","Darkness",BooleanSetting{true}},
            {"nausea","Nausea",BooleanSetting{true}},
            {"portal","Portal overlay / distortion",BooleanSetting{false}},
            {"freezing","Freezing overlay",BooleanSetting{false}},
            {"water","Underwater overlay",BooleanSetting{false}},
            {"block","Inside-block overlay",BooleanSetting{false}},
            {"pumpkin","Pumpkin / equipment overlay",BooleanSetting{false}},
            {"vignette","Vignette",BooleanSetting{false}},
            {"bobbing","View bobbing",BooleanSetting{false}},
            {"totem","Totem animation",BooleanSetting{false}},
            {"fire","Change onscreen fire",BooleanSetting{true}},
            {"fire_mode","Fire mode",SelectSetting{{"Remove","Lower","Custom"}}},
            {"fire_color","Fire color",ColorSetting{0xff7438}}
        };
    }
    unsigned flags() const {
        if(!enabled())return 0;
        constexpr const char* ids[]={"hurtcam","fov","invisibility","server_particles","particles","shield","blindness","darkness","nausea","portal","freezing","water","block","pumpkin","vignette","bobbing","totem"};
        unsigned bits=0;
        for(unsigned i=0;i<17;++i)if(setting<BooleanSetting>(ids[i]).value)bits|=1u<<i;
        if(setting<BooleanSetting>("fire").value)bits|=(unsigned(setting<SelectSetting>("fire_mode").value())+1)<<20;
        return bits;
    }
    bool setting_visible(std::string_view id) const override {
        if(id=="hurt_mode")return setting<BooleanSetting>("hurtcam").value;
        if(id=="hurt_color")return setting<BooleanSetting>("hurtcam").value && setting<SelectSetting>("hurt_mode").value()==1;
        if(id=="fire_mode")return setting<BooleanSetting>("fire").value;
        if(id=="fire_color")return setting<BooleanSetting>("fire").value && setting<SelectSetting>("fire_mode").value()==2;
        return true;
    }
};
}
