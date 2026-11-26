#include "aura.hpp"

namespace onyx::gameplay {



bool Runtime::watchdogBlocking(Api& g) {
    return watchdog.engaged ? watchdog.serverBlocking : g.call<bool>("using", owner.value);
}



void Runtime::watchdogHold(Api& g) {
    if (!watchdog.hold.holding()) watchdog.hold.arm(g);
    watchdog.blinkPending = true;
}

void Runtime::watchdogFlush(Api& g) {
    watchdog.lastFlush = std::chrono::steady_clock::now();
    watchdog.blinkPending = false;




    watchdog.clearFlags();
    watchdog.hold.flush(g);
}


bool Runtime::watchdogUnblock(Api& g) {
    if (!watchdogBlocking(g)) return true;
    if (watchdog.sentInteract || watchdog.sentDigging || watchdog.sentUseEntity) return false;
    auto mode = g.call("mode");
    if (!mode || !blockHand(g)) return false;
    g.call<void>("release", mode, owner.value);
    block.enforced.reset(g.env);
    watchdog.serverBlocking = false;
    return true;
}




void Runtime::watchdogReblock(Api& g) {
    if (watchdogBlocking(g)) return;
    auto hand = blockHand(g);
    if (!hand) return;








    auto p = owner.value;
    const bool spoofed = rotation.active;
    const float yaw = g.call<float>("yaw", p), pitch = g.call<float>("pitch", p);
    const auto restore = [&] { if (spoofed) { g.call<void>("yaw", p, yaw); g.call<void>("pitch", p, pitch); } };
    try {
        if (spoofed) { g.call<void>("yaw", p, rotation.sentYaw); g.call<void>("pitch", p, rotation.sentPitch); }
        use(g, hand);
    } catch (...) { auto error = std::current_exception(); restore(); std::rethrow_exception(error); }
    restore();
    block.enforced.reset(g.env, hand);
    watchdog.serverBlocking = true;
}













bool Runtime::watchdogAttack(Api& g) {
    if (watchdogBlocking(g)) { return false; }
    if (watchdog.sentSwing || watchdog.sentDigging || watchdog.sentInteract) { return false; }
    if (targetAge < config->switchDelay() || !canSee(g, target) || !canHit(g)) { return false; }
    strike(g, g.call<jlong>("nanoTime"));
    return true;
}





void Runtime::watchdogOpen(Api& g) {
    watchdog.movementStalled = !watchdog.movementSeen;
    watchdog.movementSeen = false;
    if (!owner.value) { watchdog.lastHurt = 0; return; }



    int hurt = g.call<int>("hurtTime", owner.value);
    if (hurt > watchdog.lastHurt) watchdog.pauseTicks = Watchdog::smartUnblockTicks;
    watchdog.lastHurt = hurt;
}


void Runtime::watchdogTick(Api& g) {









    if (watchdog.movementStalled) { watchdogRelease(g, true); return; }

    block.visual = true;




    if (watchdog.pauseTicks > 0) {
        --watchdog.pauseTicks;
        if (watchdog.pauseTicks > 0) { watchdogRelease(g, false); block.visual = true; return; }
    }












    watchdogPost(g);

    if (!watchdog.engaged) {
        watchdog.serverBlocking = g.call<bool>("using", owner.value);
        watchdog.stage = watchdog.serverBlocking ? 0 : 1;
        watchdog.engaged = true;
    }

    auto& stage = watchdog.stage;

    if (stage == 0 || stage == 3 || stage == 5) {
        watchdogHold(g);
        if (stage == 0) { if (watchdogUnblock(g)) stage = 3; }
        else if (stage == 3) stage = 6;
        else stage = 1;
    } else if (stage == 1 || stage == 6) stage = 2;




    if (stage == 10) stage = 11;
    else if (stage == 9) stage = 0;
    else {
        const bool expired = watchdog.expired();
        if (stage == 2 || stage == 5 || stage == 6 || expired) {
            const bool attacked = watchdogAttack(g);
            if (stage != 5 && stage != 6 && (attacked || expired)) stage = 7;
        }
    }
}


void Runtime::watchdogPost(Api& g) {
    if (!watchdog.engaged) return;
    if (watchdog.stage == 7) { watchdogReblock(g); watchdog.stage = 10; }
    else if (watchdog.stage == 11) {
        watchdogFlush(g); watchdogHold(g); watchdog.stage = 0;
    }
}







void Runtime::watchdogRelease(Api& g, bool clearPause) {
    if (clearPause) watchdog.pauseTicks = 0;
    if (!watchdog.active()) return;
    const bool ours = owner.value && g.same(owner, g.call("player"));



    if (ours) watchdogFlush(g); else watchdog.hold.drop(g.env);




    if (watchdog.movementStalled) watchdog.clearFlags();


    if (ours && watchdog.engaged && blockHand(g) && watchdogBlocking(g)) {


        if (!watchdogUnblock(g)) return;
    }
    block.enforced.reset(g.env);
    watchdog.standDown();
}


void Runtime::watchdogDrop(JNIEnv* env) {
    watchdog.hold.drop(env);
    watchdog.standDown();
    watchdog.pauseTicks = 0;
    watchdog.movementSeen = true;
    watchdog.movementStalled = false;
    watchdog.lastHurt = 0;
    watchdog.lastFlush = std::chrono::steady_clock::now();
}




bool Runtime::watchdogOutgoing(Api& g, jobject connection, jobject packet, jobject listener, bool flush) {
    if (!config) return false;


    if (watchdog.hold.flushing()) return false;


    if ((!config->enabled() || config->block() != 2) && !watchdog.active()) return false;
    watchdogTrack(g, packet);
    if (!watchdog.hold.holding()) return false;
    return watchdog.hold.capture(g, connection, packet, listener, flush);
}




void Runtime::watchdogTrack(Api& g, jobject packet) {
    if (g.call<bool>("tickEndPacket", packet)) {
        watchdog.movementSeen = true;
        watchdog.clearFlags();
        return;
    }
    if (g.call<bool>("movePacket", packet)) {


        watchdog.clearFlags();








        if (watchdog.hold.holding() && g.call<bool>("hasRotation", packet))
            rotation.capture(g.call<float>("packetYaw", packet, rotation.sentYaw),
                             g.call<float>("packetPitch", packet, rotation.sentPitch));
        return;
    }
    if (g.call<bool>("attackPacket", packet)) { watchdog.sentUseEntity = true; return; }
    if (g.call<bool>("interactPacket", packet)) { watchdog.sentUseEntity = watchdog.sentInteract = true; return; }
    if (g.call<bool>("actionPacket", packet)) { watchdog.sentDigging = true; return; }
    if (g.call<bool>("usePacket", packet) || g.call<bool>("scUseOnPacket", packet)) { watchdog.sentInteract = true; return; }
    if (g.call<bool>("scSwingPacketType", packet)) { watchdog.sentSwing = true; return; }


    if (g.call<bool>("carriedPacket", packet)) watchdog.sentDigging = true;
}
}
