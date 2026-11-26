#pragma once
#include "game_api.hpp"
#include "onyx/jni.hpp"
#include "modules/backtrack.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace onyx::gameplay::lag {
struct Runtime;








struct Deps {
    jobject player{};
    int playerId{};
    jobject killauraTarget{};
    std::function<bool(Api&, jobject)> isFriend;
    std::function<bool(Api&, jobject)> isTeammate;
};


struct HeldIn { Ref packet, listener; };

struct Backtrack {
    BacktrackSnapshot config;
    Ref target;
    bool ready{}, holding{};
    double serverX{}, serverY{}, serverZ{};
    int ticks_{}, delayTicks{};
    std::map<int, std::vector<HeldIn>> held;
    std::int64_t lastFlush{};
    bool onlyMovementWas{};
    void configure(Api& g, BacktrackSnapshot next);
    void tick(Api& g, const Deps& d);
    bool receive(Api& g, jobject packet, jobject listener, const Deps& d);
    void flush(Api& g);
    void drop(JNIEnv* env);
private:
    bool targetValid(Api& g, const Deps& d);
    bool canStart(Api& g);
    jobject findTarget(Api& g, const Deps& d);
    void holdPacket(Api& g, jobject packet, jobject listener);
    void releaseDue(Api& g);
    void resetState(Api& g);
    static constexpr std::size_t maxHeld = 512;
};

struct Runtime {
    Backtrack backtrack;
    Deps deps;
    Ref player;

    bool active() const { return backtrack.config.enabled || backtrack.holding; }
    void configure(Api& g, const BacktrackSnapshot& bt);
    void tick(Api& g);
    bool receive(Api& g, jobject packet, jobject listener);
    void detach(Api& g, bool deliver);
    void drop(JNIEnv* env);
};
}
