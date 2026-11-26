#pragma once
#include "config.hpp"
#include "geometry.hpp"
#include "../random.hpp"
#include <array>

namespace onyx::gameplay::scaffold {
class RotationController {
    Aim current_{}, velocity_{};
    int resetAge_{};
    bool active_{};
    Aim approach(Aim, const Config::Rotations&, Random&, bool estimate=false);
public:
    void reset(Aim camera={}) {current_=camera;velocity_={};resetAge_=0;active_=false;}



    void rebaseYaw(double yaw) {if(!std::isfinite(yaw))return;current_.yaw=yaw;velocity_.yaw=0;}
    std::optional<Aim> update(std::optional<Aim> target, Aim camera, const Config::Rotations&, double sensitivityGrid, Random&);
    int ticksTo(Aim target, const Config::Rotations&, Random random) const;
    bool active() const { return active_; }
    Aim current() const { return current_; }
};
class ClickSchedule {
    std::array<int,20> cycle_{};
    size_t index_=20;
    int sinceClick_=20;
    void fill(const Config::Attempts&, Random&);
public:
    void reset() {cycle_.fill(0);index_=20;sinceClick_=20;}
    int tick(const Config::Attempts&, Random&);
    void attempted(bool performed) {if(performed)sinceClick_=0;}
    const auto& cycle() const { return cycle_; }
};





class TowerTimer {
    int owed_{};
    double factor_=1;
public:
    void reset() {owed_=0;factor_=1;}


    void tick(const Config::TowerGroup&, bool grounded, bool jump, double motionY);

    double factor() const {return factor_;}
    int owed() const {return owed_;}
};


class PlacementClock {
    int remaining_{};
public:
    void reset() {remaining_=0;}
    bool ready() {if(remaining_==0)return true;--remaining_;return false;}
    void placed(bool success, Range<int> delay, Random& random) {
        if(success)remaining_=std::max(0,delay.sample(random.unitDouble())-1);
    }
    int remaining() const {return remaining_;}
};
}
