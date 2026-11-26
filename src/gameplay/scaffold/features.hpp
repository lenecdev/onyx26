#pragma once
#include "techniques.hpp"

namespace onyx::gameplay::scaffold {
struct MovementResult { Input input; Vec motion; };


class Features {
    Config previous_;
    bool configured_{}, initialized_{}, wasGrounded_{}, climbing_{};
    int placementY_{}, startY_{}, jumps_=2, airTicks_{}, groundTicks_{}, moveTicks_{};
    int forceSneak_{}, edgeKeep_{}, edgeSneak_{}, headCooldown_{}, jumpDelay_{}, eagleBlocks_{}, eagleInterval_{};
    bool placedThisTick_{};
    double eagleDistance_=.01, edgeDistance_=.1;
    std::optional<Vec> edgeCenter_;
public:
    void reset();

    bool configure(const Config&, Random&);
    void begin(const Player&);
    void placed(const Config&, Random&);
    void pauseForRefill() { forceSneak_=std::max(forceSneak_,2); }
    MovementResult movement(World&, const Player&, Input, int blocks, bool aimReady,
                            const std::optional<Line>&, const Config&, Random&);
    Vec afterJump(const Player&, const Config&, Random&);
    Pos targetedPosition(Pos, World&, const Player&, const Config&);
    bool down(World&, const Player&, const Config&, bool requireSupport) const;
    bool doNotAim(const Config&) const;



    bool tellySuspended(const Config&) const;
    static bool sprint(SprintMode, bool original, bool moving, bool ground, bool placed);
    bool sprint(bool original, const Player&, const Config&, bool network) const;
    Vec safeWalk(World&, const Player&, Vec movement, const Config&) const;
    int airTicks() const { return airTicks_; }
    int placementY() const {return placementY_;}

    bool climbing() const {return climbing_;}
};
}
