#pragma once
#include "planner.hpp"
#include "../random.hpp"

namespace onyx::gameplay::scaffold {
struct LedgeAction { bool jump{}; int sneakTicks{}; bool stop{}, backwards{}; };


class Techniques {
    bool godRight_{};
    int breezilySide_{};
    std::optional<std::uint64_t> lastAirTick_;
    double edgeDistance_=.45;
public:
    void reset() { godRight_=false; breezilySide_=0; lastAirTick_.reset(); edgeDistance_=.45; }
    std::optional<Placement> target(World&, const Player&, const Stack&, const Config&, PlanRequest);
    std::optional<Aim> rotation(World&, const Player&, const Config&, const std::optional<Placement>&);
    Input breezily(World&, const Player&, Input, std::uint64_t tick, const Config&, Random&);
    static LedgeAction godLedge(const Config&, bool clipped, bool ready, int blocks, double jumpPower, Random&);
    static bool jumpReachesTwoBlocks(double power);
};
struct SearchResult {
    std::optional<Aim> aim;
    size_t traced{};
    bool exhausted{};
};



SearchResult searchHypixel(World&, const Player&, const Placement&, double jitter);
class HypixelState {
    Aim sent_{};
    bool started_{}, stepped_{}, onTarget_{};
    int ticksSincePlacement_{};
    double snap_{};
public:
    void reset(Aim camera={}) { sent_={camera.yaw,83}; started_=stepped_=onTarget_=false; ticksSincePlacement_=0; snap_=0; }
    void begin(const Player&);
    void finish(const Player&);
    Aim step(Aim wanted, double unit, const Config::HypixelSprintGroup& config={});
    void placed(bool success) { if(success) ticksSincePlacement_=10; }



    void missed() {onTarget_=false;stepped_=true;}
    bool ready() const { return onTarget_; }
    int ticksSincePlacement() const { return ticksSincePlacement_; }
    Aim sent() const { return sent_; }



    double snap() const { return snap_; }
};
}
