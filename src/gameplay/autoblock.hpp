#pragma once
#include "packet_hold.hpp"
#include <chrono>

namespace onyx::gameplay {



































struct Watchdog {

    int stage{};

    bool engaged{};

    bool serverBlocking{};



    static constexpr int smartUnblockTicks = 2;
    int pauseTicks{};
    int lastHurt{};

    bool blinkPending{};












    bool movementSeen = true;


    bool movementStalled{};



    bool sentUseEntity{}, sentInteract{}, sentDigging{}, sentSwing{};
    PacketHold hold;
    std::chrono::steady_clock::time_point lastFlush = std::chrono::steady_clock::now();
    bool active() const { return engaged || blinkPending || hold.holding(); }


    bool expired() const {
        return std::chrono::steady_clock::now() - lastFlush >= std::chrono::milliseconds(329);
    }
    void clearFlags() { sentUseEntity = sentInteract = sentDigging = sentSwing = false; }



    void standDown() {
        stage = 0; engaged = serverBlocking = blinkPending = false; clearFlags();
    }
};
}
