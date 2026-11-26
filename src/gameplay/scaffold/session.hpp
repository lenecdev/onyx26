#pragma once
#include "features.hpp"
#include "timing.hpp"

namespace onyx::gameplay::scaffold {




class HotbarLease {
    int slot_=-1, realSlot_=-1;
public:
    void reset() {slot_=realSlot_=-1;}


    bool observe(int realSlot) {
        if(realSlot<0 || realSlot>8) {reset();return false;}
        if(slot_>=0 && realSlot!=realSlot_) {reset();return true;}
        return false;
    }
    void select(int slot,int realSlot) {
        if(slot<0 || slot>8 || realSlot<0 || realSlot>8) {reset();return;}
        if(slot==realSlot) {reset();return;}
        slot_=slot;realSlot_=realSlot;
    }
    int serverSlot(int realSlot) const {return slot_<0?realSlot:slot_;}
    bool held() const {return slot_>=0;}
};
struct Frame {
    std::uint64_t generation{};
    Player player;
    std::vector<Stack> inventory;
    Stack offhand;
    int selectedSlot{};
    bool screenOpen{}, available=true, inventoryMenu=true, packetBacklog{};
    double sensitivityGrid{};
};
struct Decision {
    MovementResult movement;
    std::optional<Aim> rotation, placementRotation;
    std::optional<Placement> target;
    std::optional<Stack> stack;
    bool offhand{}, canAttempt{}, suppressCombat{}, refill{};
    int refillFrom=-1, refillTo=-1;
    int simulatedClicks{};
};
class Session {
    Config config_;
    std::optional<std::uint64_t> generation_;
    std::optional<std::uint64_t> tick_;
    Planner planner_;
    Techniques techniques_;
    Features features_;
    RotationController rotation_;
    HypixelState hypixel_;
    ClickSchedule clicks_;
    PlacementClock clock_;
    TowerTimer tower_;
    HotbarLease slot_;
    Random random_;
    Decision decision_;
    std::optional<Line> line_;
    std::optional<Vec> edge_;
    Player player_;
    int refillCooldown_{};
    bool outcomeRecorded_{},aimReady_{};
    int blockCount_{};


    int publishedSlot_=-1;




    int autoSlot_=-1;


    int selectedSlot_=-1;
    bool rawSlotChanged_{};

    std::optional<int> hypixelY_;
public:
    void seed(std::uint64_t seed) {random_.seed(seed);}
    void reset();
    const Decision& prepare(World&, const Frame&, const Config&, bool deferInput=false);
    void finishTick();
    MovementResult input(World&,const Player&,Input);
    bool sprint(bool original,const Player& p,bool network) const {return features_.sprint(original,p,config_,network);}
    bool safe(World& world,const Player& p) const {
        if(features_.down(world,p,config_,true))return false;
        return config_.safety.mode==SafeWalk::Safe;
    }
    bool simulationAllowed(const Hit&,bool placeable) const;
    void simulated(bool performed,bool success,Pos destination);


    void placed(bool success);

    Vec afterJump(const Player& player) {return features_.afterJump(player,config_,random_);}
    int serverSlot(int real) const {return slot_.serverSlot(real);}
    bool holdsSlot() const {return slot_.held();}
    bool active() const {return generation_.has_value();}



    bool leaseAttempt(int slot) {
        if(rawSlotChanged_) return false;
        slot_.select(slot,selectedSlot_);
        const int server=slot_.serverSlot(selectedSlot_);
        if(server!=publishedSlot_) {publishedSlot_=server;return false;}
        return true;
    }
    const Decision& decision() const {return decision_;}


    double timerFactor() const {return tower_.factor();}

    int blockCount() const {return blockCount_;}

    double snapDegrees() const {return config_.technique==Technique::HypixelSprint?hypixel_.snap():0;}
    size_t placementHistory() const {return planner_.historySize();}
};
}
