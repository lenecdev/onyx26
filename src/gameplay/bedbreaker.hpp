#pragma once
#include "bedbreaker_policy.hpp"
#include "game_api.hpp"
#include "modules/bedbreaker.hpp"

namespace onyx::gameplay::bedbreaker {




struct Readout {
    std::uint64_t serial{}, broken{};
    bool mining{};
    float progress{};
};
Readout readout();
struct Controller {
    BedBreakerSnapshot config;
    Priority priority;
    std::optional<Plan> next;
    std::optional<Pos> bed, digging, lastTarget, scanCenter;
    std::optional<Aim> aim;
    std::set<Pos> ownBeds;



    std::optional<Pos> runBed, runTarget;
    double runDone{}, runTargetWeight{}, runRemaining{};
    std::int64_t flickStarted{}, scanAt{};
    int previousSlot=-1;
    bool gameStarted{}, hideSwingPacket{};
    bool owns() const { return next.has_value(); }
    void configure(Api& g, BedBreakerSnapshot value, jobject player);
    void stop(Api& g, jobject player);
    void reset(Api& g, jobject player);
    void prepare(Api& g, jobject player, bool blocked, bool auraEnabled, bool auraTarget);
    void mine(Api& g, jobject player, Aim server);
    void receive(Api& g, jobject packet);
    void teleported(Api& g, jobject player);
    void track(Api& g);
};
}
