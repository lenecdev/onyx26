#pragma once
#include "session.hpp"
#include "../game_api.hpp"
#include "../packet_hold.hpp"
#include <map>

namespace onyx::gameplay::scaffold {
class NativeWorld final:public World {
    Api& g_;
    jobject player_;
    Ref& placementMethod_;
    Ref& canPlaceMethod_;
    std::map<Pos,Block> cache_;
    std::optional<Hit> traceImpl(Vec,Aim,double,bool collision);
public:
    NativeWorld(Api& g,jobject player,Ref& placement,Ref& canPlace):g_(g),player_(player),placementMethod_(placement),canPlaceMethod_(canPlace) {}
    Block block(Pos) override;
    std::optional<Hit> trace(Vec,Aim,double) override;
    std::optional<Hit> traceCollision(Vec,Aim,double) override;
    bool canPlace(const Stack&,const Hit&,Pos) override;
    Stack stack(jobject,int);
    Player player(jobject input,Aim server);
    jobject stackObject(const Stack&);
    jobject hitObject(const Hit&);
    void invalidate() {cache_.clear();}
};



struct Readout {
    std::uint64_t serial{};
    int blocks{};
    float bps{};
    std::string block;
};
Readout readout();
class Controller {
    Ref placementMethod_,canPlaceMethod_;







    PacketHold hold_;
    std::uint64_t generation_=1,tick_{};
    Input raw_;
    std::optional<Vec> speedPosition_;
    std::chrono::steady_clock::time_point speedTime_{};
    bool hasRaw_{},ready_{},wasActive_{},hideSwingPacket_{};

    bool showing_{};
    void show(Api& g,const Pos& block);
    void hide(Api& g);
    void swing(Api&,jobject,jobject);
    void execute(Api&,jobject,NativeWorld&);
public:
    Config config;
    Session session;
    void configure(Api&,Config,jobject);
    void reset(Api&,jobject,bool sync=true);


    bool outgoing(Api& g,jobject connection,jobject packet,jobject listener,bool flush) {
        if(config.technique!=Technique::HypixelSprint || !config.hypixel.blink || !hold_.holding())return false;



        return hold_.capture(g,connection,packet,listener,flush,g.call<bool>("scUseOnPacket",packet));
    }
    void flushPackets(Api& g) {hold_.flush(g);}
    bool holdingPackets() const {return hold_.holding();}
    void tick(Api&,jobject,Aim);
    jobject input(Api&,jobject,jobject);
    void afterJump(Api&,jobject);
    bool active() const {return ready_;}




    double timerFactor() const {return ready_?session.timerFactor():1;}
    bool hidesSwingPacket() const {return hideSwingPacket_;}
    bool owns() const {return ready_;}
    std::optional<Aim> rotation() const {return ready_?session.decision().rotation:std::nullopt;}
    bool correction() const {return config.rotations.correction==Correction::Strict || config.rotations.correction==Correction::Silent;}
    int slot(int original) const {return ready_?session.serverSlot(original):original;}
    bool sprint(Api&,jobject,bool,bool network);
    bool safeWalk(Api&,jobject,bool);
    bool omni(Api&,jobject,bool);
};
}
