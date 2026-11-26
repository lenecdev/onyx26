#include "gameplay/stasis.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <iostream>
#include <tuple>
#include <type_traits>

struct Object {
    double x=1,y=70,z=3;
    std::array<double,3> velocity{.2,-.4,.6};
    int tick=0,id=7,kind=0;
    bool jump=true,shift=true,sprint=true,forward=true,backward=false,left=true,right=false;
    std::u16string text;
};
struct Game {
    bool singleplayer=false;
    Object velocity,input,look,host,header;
    int writes=0,sends=0;
    Object *sent=nullptr,*sentConnection=nullptr,*sentListener=nullptr;
    bool sentFlush=false;
    Game(){host.text=u"mc.hypixel.net";look.kind=2;}
    std::u16string string(Object* value){return value->text;}
    template<class R=Object*,class... Args> R call(const char* raw,Args... args) {
        const std::string_view name=raw;auto values=std::tuple(args...);
        if constexpr(std::is_same_v<R,void>) {
            static_assert(sizeof...(args)==4);
            if constexpr(std::is_same_v<std::tuple_element_t<1,decltype(values)>,double>) {
                assert(name=="stasisVelocity");
                std::get<0>(values)->velocity={std::get<1>(values),std::get<2>(values),std::get<3>(values)};++writes;
            } else {
                assert(name=="scSendHeld");++sends;
                sentConnection=std::get<0>(values);sent=std::get<1>(values);
                sentListener=std::get<2>(values);sentFlush=std::get<3>(values);
            }
        } else if constexpr(std::is_same_v<R,int>) {
            if(name=="tickCount")return std::get<0>(values)->tick;
            assert(name=="motionId" || name=="id");return std::get<0>(values)->id;
        } else if constexpr(std::is_same_v<R,double>) {
            const auto& v=std::get<0>(values)->velocity;
            if(name=="vx")return v[0];if(name=="vy")return v[1];assert(name=="vz");return v[2];
        } else if constexpr(std::is_same_v<R,bool>) {
            if constexpr(sizeof...(args)==0) {assert(name=="stasisSingleplayer");return singleplayer;}
            else {
                const auto* o=std::get<0>(values);
                if(name=="positionPacket")return o->kind==3;
                if(name=="motionPacket")return o->kind==4;
                if(name=="movePacket")return o->kind==1 || o->kind==2;
                if(name=="stasisLookOnly")return o->kind==2;
                if(name=="inputJump")return o->jump;
                if(name=="inputShift")return o->shift;
                assert(name=="inputSprint");return o->sprint;
            }
        } else {
            if constexpr(sizeof...(args)==0) {
                if(name=="serverAddress")return &host;assert(name=="stasisTabHeader");return &header;
            } else if constexpr(sizeof...(args)==7) {
                assert(name=="input");
                input.forward=std::get<0>(values);input.backward=std::get<1>(values);
                input.left=std::get<2>(values);input.right=std::get<3>(values);
                input.jump=std::get<4>(values);input.shift=std::get<5>(values);input.sprint=std::get<6>(values);
                return &input;
            } else {
                if(name=="motion") {velocity.velocity=std::get<0>(values)->velocity;return &velocity;}
                if(name=="lower")return std::get<0>(values);
                assert(name=="stasisLook");return &look;
            }
        }
    }
};
using onyx::gameplay::Stasis;
void settings() {
    onyx::ModuleManager modules;auto& m=modules.add(std::make_unique<onyx::StasisModule>());
    auto& module=static_cast<onyx::StasisModule&>(m);
    assert(!module.enabled() && module.category==onyx::Category::Movement && module.snapshot().pulse==19);
    assert(module.settings.size()==1 && module.settings[0].id=="pulse");
    auto& pulse=module.setting<onyx::NumberSetting>("pulse");
    assert(pulse.low()==2 && pulse.high()==19 && pulse.increment()==1 && pulse.minimum_label()=="Disabled");
    assert(onyx::apply_config(modules,"onyx-config 1\nenabled stasis 1\nbind stasis 71 0\nvalue stasis style 1\nvalue stasis correction 2\nvalue stasis accepted 50\nvalue stasis burst 10\nvalue stasis settle 30\n").empty());
    assert(module.snapshot().pulse==19 && module.bind.matches(71));
    pulse.set(19);const auto saved=onyx::serialize_config(modules);
    assert(saved.find("value stasis pulse 19")!=std::string::npos && saved.find("correction")==std::string::npos);
    pulse.set(2);assert(onyx::apply_config(modules,saved).empty() && module.snapshot().pulse==19);
    modules.reset_activity_binds();assert(!module.enabled());
}
void timing() {
    for(int pulse=2;pulse<=19;++pulse) {
        Game g;Object p;Stasis s;const auto initial=p.velocity;
        s.configure(g,{true,1,pulse},&p);assert(!s.frozen && s.delay==2 && g.writes==0);
        auto* input=s.input(g,&p);assert(input==&p);
        ++p.tick;s.preUpdate(g,&p);assert(!s.frozen && s.delay==1 && p.velocity==initial);
        input=s.input(g,&p);assert(!input->forward && !input->backward && !input->left && !input->right);
        assert(input->jump && input->shift && input->sprint);
        ++p.tick;s.preUpdate(g,&p);assert(s.frozen && s.frozenAt==2 && s.saved==initial);
        assert((p.velocity==std::array<double,3>{0,0,0}));
        for(int n=1;n<(pulse==2?100:pulse);++n) {++p.tick;s.preUpdate(g,&p);assert(s.frozen);}
        if(pulse>2) {
            ++p.tick;s.preUpdate(g,&p);assert(!s.frozen && s.delay==1 && p.velocity==initial);
            const std::array<double,3> afterPhysics{.15,-.48,.45};p.velocity=afterPhysics;
            ++p.tick;s.preUpdate(g,&p);assert(s.frozen && s.saved==afterPhysics);
        }
        const auto expected=s.saved;
        s.configure(g,{false,2,pulse},&p);assert(!s.frozen && s.delay==0 && p.velocity==expected);
        const auto writes=g.writes;
        for(int n=0;n<10;++n)s.preUpdate(g,&p);
        assert(g.writes==writes && p.x==1 && p.y==70 && p.z==3);
    }
}
void packets() {
    for(int kind:{3,4}) {
        Game g;Object p;Stasis s;s.configure(g,{true,1,2},&p);
        ++p.tick;s.preUpdate(g,&p);++p.tick;s.preUpdate(g,&p);
        Object packet;packet.kind=kind;const int pause=kind==3?3:4;
        if(kind==4){packet.id=99;s.receive(g,&p,&packet);assert(s.frozen);packet.id=p.id;}
        s.receive(g,&p,&packet);assert(!s.frozen && s.delay==pause);
        p.velocity={.9,.5,-.1};
        s.receive(g,&p,&packet);assert(s.delay==pause);
        for(int i=1;i<pause;++i){++p.tick;s.preUpdate(g,&p);assert(!s.frozen);}
        ++p.tick;s.preUpdate(g,&p);assert(s.frozen && (s.saved==std::array<double,3>{.9,.5,-.1}));
        Object connection,listener,move;move.kind=1;
        assert(s.outgoing(g,&p,&connection,&move,&listener,true));
        assert(g.sends==1 && g.sent==&g.look && g.sentConnection==&connection && g.sentListener==&listener && g.sentFlush);
        assert(!s.outgoing(g,&p,&connection,&g.look,&listener,true) && g.sends==1);
        move.kind=0;assert(!s.outgoing(g,&p,&connection,&move,&listener,true));move.kind=1;
        g.singleplayer=true;assert(!s.outgoing(g,&p,&connection,&move,&listener,true));g.singleplayer=false;
        g.host.text=u"example.org";assert(!s.outgoing(g,&p,&connection,&move,&listener,true));
        g.header.text=u"hypixel.net";assert(s.outgoing(g,&p,&connection,&move,&listener,false));
        g.host.text.clear();assert(!s.outgoing(g,&p,&connection,&move,&listener,true));
        s.reset(g,static_cast<Object*>(nullptr));assert(!s.frozen && !s.config.enabled && s.delay==0);
    }
    Game g;Object p;Stasis s;s.configure(g,{true,1,2},&p);
    ++p.tick;s.preUpdate(g,&p);++p.tick;s.preUpdate(g,&p);
    s.configure(g,{true,3,2},&p);assert(!s.frozen && s.delay==2 && (p.velocity==std::array<double,3>{.2,-.4,.6}));
}
int main(){settings();timing();packets();std::cout<<"PASS: OpenB4 Stasis settings, all Pulse intervals, 2/3/4-tick delays, velocity restore, input, outgoing packet policy and lifecycle\n";}
