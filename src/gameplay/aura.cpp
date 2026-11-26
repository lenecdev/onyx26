#include "aura.hpp"
#include "onyx/jni.hpp"
#include <cstdio>
#include <numbers>

namespace onyx::gameplay {
namespace {
constexpr float deg = 180.0f / std::numbers::pi_v<float>;
constexpr float rad = std::numbers::pi_v<float> / 180.0f;
double lerp(double f, double a, double b) { return a + f * (b - a); }
float rotLerp(float f, float a, float b) { return a + f * math::wrap(b - a); }
void frameCheck(JNIEnv* env, const LocalFrame& frame) { if (!frame) { check(env); throw std::runtime_error("JNI local frame failed"); } }
}
bool Runtime::running(Api& g) { return !stopped && !failed && g.call<bool>("enabled"); }
bool Runtime::tracking(Api& g) { return running(g) && !restartPending && config && owner.value && g.same(owner, g.call("player")) && g.same(world, g.call("world")); }
bool Runtime::active(Api& g) { return tracking(g) && config->enabled(); }
bool Runtime::local(Api& g, jobject entity) { return active(g) && g.same(entity, owner); }
bool Runtime::rotates(Api& g, jobject entity) { return (local(g, entity) || (projectileActive && scaffoldLocal(g,entity))) && rotation.active; }
bool Runtime::movement(Api& g, jobject entity) { return rotates(g, entity) && (projectileActive || config->moveFix() != 0); }
void Runtime::start() { restartPending = true; failed = false; stopped = false; }
void Runtime::configure(Api& g, Config next) {
    if (config && next.epoch() != config->epoch() && (config->enabled() || static_cast<std::uint32_t>(next.epoch() - config->epoch()) > 1)) reset(g);
    if (config && (next.combat() != config->combat() || next.block() != config->block())) {
        nextAttackAt = 0; manualBlocking = false; manualUntil = 0;


        if (next.block() != config->block()) stopBlock(g);
    }
    config = next;
}
void Runtime::reset(Api& g) {
    projectileActive = false;
    target.reset(g.env); targetAge = 0; nextAttackAt = manualUntil = 0; manualBlocking = false;
    stopBlock(g); rotation.reset(); block.intent = 0;
}
void Runtime::detach(Api& g) {
    velocity.reset();
    jumpreset.reset();
    nohunger.reset();
    safewalk.reset();
    noslow.reset();
    nofall.reset(g,g.same(owner,g.call("player")) && g.same(world,g.call("world")) ? owner.value : nullptr);
    stasis.reset(g,g.same(owner,g.call("player")) && g.same(world,g.call("world")) ? owner.value : nullptr);
    inventoryTask={};chestTask={};
    cheststealer.reset(g);
    inventoryManager.hold(g,false);inventoryManager.cooldown=0;inventoryManager.completion.reset();inventoryManager.actions.reset();
    g.call<void>("projectileFeedbackReset");
    projectileActive = false; projectilePreviewValid=false; projectileHasTarget=false; projectileStack.reset(g.env); projectileSampleTick=-1; projectileLockedTarget=projectileLockItem=-1; projectileTargets.clear(); projectileHasSentPosition=false;
    bedbreaker.reset(g, g.same(owner,g.call("player")) && g.same(world,g.call("world")) ? owner.value : nullptr);
    scaffold.reset(g, g.same(owner,g.call("player")) && g.same(world,g.call("world")) ? owner.value : nullptr);
    const bool sameSession = g.same(owner, g.call("player")) && g.same(world, g.call("world"));
    lag.detach(g, sameSession);

    try {
        autosprint.release(g, g.same(owner, g.call("player")) ? owner.value : nullptr);
        if (g.same(owner, g.call("player")) && config && (config->enabled() || block.enforced.value)) detachBlock(g);
        else { watchdogDrop(g.env); block.enforced.reset(g.env); block.visual = false; }
    } catch (...) {
        watchdogDrop(g.env);
        block.enforced.reset(g.env); block.visual = false;
        target.reset(g.env); owner.reset(g.env); world.reset(g.env); rotation.reset(); rotation.lastSpoofed = false;
        targetAge = 0; nextAttackAt = manualUntil = 0; manualBlocking = false;
        throw;
    }
    target.reset(g.env); targetAge = 0; nextAttackAt = manualUntil = 0; manualBlocking = false; block.intent = 0;
    rotation.reset(); rotation.lastSpoofed = false; owner.reset(g.env); world.reset(g.env);
}
void Runtime::logPackets(Api& g,jobject packet,bool close) noexcept {
    if(!packetLogging)return;
    try {
        if(close)g.call<void>("plClose");
        else if(packet)g.call<void>("plPacket",packet);
        else g.call<void>("plTick");
    } catch(const JavaError& error) {
        if(error.error){g.env->Throw(error.error.get());g.env->ExceptionDescribe();g.env->ExceptionClear();}
        packetLogging=false;
        std::fprintf(stderr,"[onyx] Packet logger stopped after an adapter error.\n");
    } catch(...) {packetLogging=false;if(g.env->ExceptionCheck())g.env->ExceptionClear();}
    if(close)packetLogging=false;
}
void Runtime::shutdown(Api& g) {
    logPackets(g,nullptr,true);
    stopped = true;
    std::exception_ptr error;
    try { detach(g); } catch (...) { error = std::current_exception(); }
    watchdogDrop(g.env);
    hitsound.release(g);
    config.reset(); autosprint = {}; hitsound = {}; particles = {}; nodelay = {}; deposit = {}; scaffold.config = {}; protocol.reset(g); friends.reset(g);
    for (Ref* ref : {&owner, &world, &target, &lastYaw, &lastPitch, &blockSpeed, &block.enforced}) ref->reset(g.env);
    random.reset(); rotation.random.reset();
    blockSwingStarted = -1; restartPending = false;
    if (error) std::rethrow_exception(error);
}
void Runtime::fail(Api& g) noexcept {
    failed = true;
    stopped = true;
    std::fprintf(stderr, "[onyx] Native gameplay disabled after a gameplay/API failure.\n");
    try {
        if (g.call<bool>("sameThread")) detach(g);
        else g.call<void>("enqueueCleanup");
    } catch (...) { std::fprintf(stderr, "[onyx] Native gameplay cleanup failed; game-thread retry required.\n"); }
    try { if (host.disable) host.disable(); } catch (...) { std::fprintf(stderr, "[onyx] Unable to disable gameplay modules.\n"); }
}
void Runtime::gameTick(Api& g) {
    if(packetLogging && g.call<bool>("sameThread"))logPackets(g);
    if (!running(g) || !g.call<bool>("sameThread")) return;
    if (restartPending) {
        detach(g); config.reset(); protocol.reset(g); friends.reset(g);
        random.reset(); rotation.random.reset(); blockSwingStarted = -1; restartPending = false;
    }
    auto player = g.call("player"), level = g.call("world");
    const bool changedPlayer=!g.same(owner,player) || !g.same(world,level);
    const bool dead=player && !g.call<bool>("alive",player);
    if((changedPlayer || (dead && !playerWasDead)) && host.resetActivityBinds)host.resetActivityBinds();
    playerWasDead=dead;
    Config next(host.snapshot());
    if (changedPlayer) {
        detach(g); owner.reset(g.env, player); world.reset(g.env, level);
        if (owner.value) {
            rotation.capture(g.call<float>("yaw", player), g.call<float>("pitch", player)); rotation.lastSpoofed = false;
            modelSentYaw = modelYaw = oldYaw = bodyYaw = oldBody = g.call<float>("yaw", player);
            modelSentPitch = modelPitch = oldPitch = g.call<float>("pitch", player);
        }
    }
    autosprint.configure(g, host.autosprint ? host.autosprint() : AutoSprintSnapshot{}, player);
    velocity.configure(host.velocity ? host.velocity() : VelocitySnapshot{});
    stasis.configure(g,host.stasis ? host.stasis() : StasisSnapshot{},player);
    jumpreset.configure(host.jumpreset ? host.jumpreset() : JumpResetSnapshot{});
    nohunger.configure(host.nohunger ? host.nohunger() : NoHungerSnapshot{});
    safewalk.configure(host.safewalk ? host.safewalk() : SafeWalkSnapshot{});
    nofall.configure(g,host.nofall ? host.nofall() : NoFallSnapshot{},player);
    noslow.configure(host.noslow ? host.noslow() : NoSlowSnapshot{});
    hitsound.configure(g, host.hitsound ? host.hitsound() : HitSoundSnapshot{});
    particles.configure(host.particles ? host.particles() : ParticlesSnapshot{});
    nodelay.configure(host.nodelay ? host.nodelay() : NoDelaySnapshot{});
    deposit.configure(host.deposit ? host.deposit() : DepositSnapshot{});
    if (owner.value && world.value) particles.tick(g);
    configure(g, next);
    auto scaffoldConfig=host.scaffold ? host.scaffold() : scaffold::Config{};
    auto bedConfig=host.bedbreaker ? host.bedbreaker() : BedBreakerSnapshot{};
    scaffold.configure(g,scaffoldConfig,player);
    bedbreaker.configure(g,bedConfig,player);
    bedbreaker.track(g);
    if (scaffold.config.enabled) bedbreaker.stop(g,player);
    fastmine.configure(host.fastmine ? host.fastmine() : FastMineSnapshot{});
    const bool hitsoundProtocol = hitsound.config.enabled && hitsound.config.mute;
    if (config->enabled() || velocity.config.enabled) {
        friends.load(g, host);
        if (config->enabled() && protocol.poll(g)) nextAttackAt = 0;
    }
    else if (hitsoundProtocol) protocol.poll(g);
    hitsound.legacy = hitsoundProtocol && protocol.legacy(g);
    if (scaffold.config.enabled && player && level) {

        reset(g);
        if(scaffold.config.technique!=scaffold::Technique::HypixelSprint)
            scaffold.tick(g,player,{rotation.sentYaw,rotation.sentPitch});
    }

    if (player && level) {
        fastmine.tick(g);
        const auto inventoryConfig=host.inventoryManager ? host.inventoryManager() : InventoryManagerSnapshot{};
        inventoryTask.run(g,inventoryConfig.enabled,"InventoryManager",[&] {
            inventoryManager.tick(g,inventoryConfig,
                scaffold.owns() || bedbreaker.owns() || deposit.owns(),player,scaffold.config.blocks);
        },[&] {
            inventoryManager.cooldown=0;inventoryManager.completion.reset();inventoryManager.actions.reset();inventoryManager.hold(g,false);
        },[&] {if(host.disableInventory)host.disableInventory("inventorymanager");});
        const auto chestConfig=host.cheststealer ? host.cheststealer() : ChestStealerSnapshot{};
        chestTask.run(g,chestConfig.enabled,"ChestStealer",[&] {
            cheststealer.tick(g,chestConfig,deposit.owns(),&inventoryConfig,&scaffold.config.blocks);
        },[&] {cheststealer.reset(g);},[&] {if(host.disableInventory)host.disableInventory("cheststealer");});
        deposit.tick(g, player, scaffold.config.enabled || bedbreaker.owns());
        nodelay.tick(g, player, scaffold.config.enabled || bedbreaker.owns() || deposit.owns());
        auto& deps = lag.deps;
        lag.player.reset(g.env, player);
        deps.player = lag.player.value;
        deps.playerId = g.call<int>("id", player);
        deps.killauraTarget = config->enabled() ? target.value : nullptr;
        if (!deps.isFriend) deps.isFriend = [this](Api& a, jobject e) { return friends.contains(a, a.call("name", e)); };
        if (!deps.isTeammate) deps.isTeammate = [this](Api& a, jobject e) { return teammate(a, e); };
        lag.configure(g, host.backtrack ? host.backtrack() : BacktrackSnapshot{});
        lag.tick(g);
    }
}
void Runtime::tick(Api& g, jobject entity) {
    if (!g.call<bool>("sameThread")) return;
    if (tracking(g) && world.value && g.same(entity, owner))
        velocity.tick(g, entity, [&](jobject candidate) {
            return !g.call<bool>("isPlayer", candidate) || !teammate(g, candidate);
        });
    if (scaffoldLocal(g,entity)) jumpreset.tick(g, entity, scaffold.owns());
    if(scaffoldLocal(g,entity) && scaffold.config.technique==scaffold::Technique::HypixelSprint)
        scaffold.tick(g,entity,{rotation.sentYaw,rotation.sentPitch});
    if (scaffoldLocal(g,entity)) {
        if(host.projectileNotice) {
            auto result=static_cast<jintArray>(g.call("projectileFeedbackPoll"));
            if(result && g.env->GetArrayLength(result)==2) {
                jint counts[2];g.env->GetIntArrayRegion(result,0,2,counts);check(g.env);
                for(int i=0;i<2;i++)if(counts[i]>0)host.projectileNotice(i==0,counts[i]);
            }
        }
        if(projectileActive) { projectileActive=false; rotation.reset(); }
        if(aimbotTick(g)) { autosprint.tick(g); stasis.preUpdate(g,entity); safewalkTick(g,entity); nofallTick(g,entity); return; }
    }
    auraTick(g, entity);
    if(scaffoldLocal(g,entity))stasis.preUpdate(g,entity);
    safewalkTick(g,entity);
    nofallTick(g,entity);
}

void Runtime::nofallTick(Api& g, jobject entity) {
    if(!scaffoldLocal(g,entity))return;
    const auto read=[&]() -> std::optional<FallSample> {
        const auto v=SafeWalk::doubles(g,g.call("swState",entity));
        if(v.size()<27)return std::nullopt;
        FallSample s;
        SafeWalk::body(v,s.body,s.physics);
        s.controls={v[19],SafeWalk::keys(g,g.call("scRawInput")),false,v[17]!=0};
        s.fallDistance=v[21]; s.safe=v[22]; s.multiplier=v[23]; s.health=v[24];
        s.immune=v[25]!=0; s.impulseY=v[26];
        return s;
    };
    const auto fetch=[&](safewalk::Terrain& terrain,double radius,double down) {
        return SafeWalk::load(g,entity,terrain,radius,down,0.0);
    };
    const auto surface=[&](const scaffold::Vec& at) {
        const auto v=SafeWalk::doubles(g,g.call("nfLanding",entity,at.x,at.y,at.z));
        return v.size()>=2 ? safewalk::Surface{v[0],v[1]} : safewalk::Surface{};
    };
    nofall.tick(g,entity,stasis.config.enabled,read,fetch,surface);
}


void Runtime::safewalkTick(Api& g, jobject entity) {
    if(!scaffoldLocal(g,entity)) { safewalk.decision={}; safewalk.owner=false; return; }
    const bool others=rotation.active || projectileActive || scaffold.rotation().has_value() || bedbreaker.aim.has_value();
    safewalk.tick(g,entity,scaffold.active(),!others);
}
void Runtime::auraTick(Api& g, jobject entity) {
    if (!g.call<bool>("sameThread")) return;
    if (!tracking(g) || !world.value || !g.same(entity, owner)) return;
    autosprint.tick(g); watchdogOpen(g);

    auto next = config->enabled() && !scaffold.owns() ? findTarget(g) : nullptr;
    bedbreaker.prepare(g,entity,scaffold.config.enabled,config->enabled(),next!=nullptr);
    if (bedbreaker.owns()) {
        if (config->enabled()) reset(g);
        bedbreaker.mine(g,entity,{rotation.sentYaw,rotation.sentPitch});
        return;
    }
    if (!local(g, entity) || scaffold.owns()) return;
    bool same = g.same(target, next);
    target.reset(g.env, next);
    auto now = g.call<jlong>("nanoTime");
    bool blocking = math::manualBlock(config->combat(), config->block(),
        g.call<bool>("using", owner.value) && g.call<bool>("sword", g.call("useItem", owner.value)));
    if (manualBlocking && !blocking) manualUntil = now + 200'000'000;
    manualBlocking = blocking;
    if (target.value && config->block() == 2) block.intent = Block::intentTicks;
    else if (block.intent > 0) --block.intent;
    if (!target.value) { targetAge = 0; stopBlock(g); rotation.reset(); return; }
    targetAge = same ? targetAge + 1 : 0;
    attack(g, now);
    updateRotation(g, target, config->range());
}
bool Runtime::stopSprint(Api& g) {
    return config && config->enabled() && config->stopSprint() && target.value && owner.value
        && !g.call<bool>("ground", owner.value) && g.call<float>("cooldown", owner.value, 1.0f) >= .95f;
}
void Runtime::attack(Api& g, std::int64_t now) {
    if (!g.call("mode")) return;





    if (config->block() == 2) {
        if (blockHand(g)) { watchdogTick(g); return; }
        watchdogRelease(g, true);
        block.visual = false;
    }
    if (canAttack(g, now)) {
        strike(g, now);
        nextAttackAt = math::schedule(nextAttackAt, now, math::delay(config->cpsMin(), config->cpsMax(), random.unitFloat()));
    }
}

void Runtime::strike(Api& g, std::int64_t now) {
    auto hand = g.call("mainHand");
    if (math::swingFirst(config->combat(), protocol.legacy(g))) {
        g.call<void>("swing", owner.value, hand); g.call<void>("attack", owner.value, target.value);
    } else { g.call<void>("attack", owner.value, target.value); g.call<void>("swing", owner.value, hand); }
    hitsound.swung(g, g.call<int>("id", target.value), now, true);
}
bool Runtime::canAttack(Api& g, std::int64_t now) {
    return targetAge >= config->switchDelay() && canSee(g, target)
        && (config->combat() != 0 || g.call<float>("cooldown", owner.value, 0.0f) >= .95f)
        && now >= nextAttackAt && criticalReady(g) && canHit(g) && !math::manualDelay(manualBlocking, manualUntil, now);
}
bool Runtime::canHit(Api& g) {
    switch (config->hitCheck()) { case 0: return true; case 1: return rotation.angle() <= config->hitAngle(); default: return aimingAt(g, target, config->range()); }
}
bool Runtime::criticalReady(Api& g) {
    switch (config->criticals()) {
        case 0: return true;
        case 2: return allowsCritical(g) && !g.call<bool>("sprinting", owner.value) && g.call<double>("fallDistance", owner.value) > 0;
        default: return !waitForCrit(g);
    }
}
bool Runtime::allowsCritical(Api& g) {
    auto p = owner.value;
    if (!p || g.call<bool>("ground", p) || g.call<bool>("passenger", p) || g.call<bool>("climb", p)
        || g.call<bool>("water", p) || g.call<bool>("lava", p) || g.call<bool>("noGravity", p) || g.call<bool>("flying", p)
        || g.call<bool>("effect", p, g.call("levitation")) || g.call<bool>("effect", p, g.call("blindness"))
        || g.call<bool>("effect", p, g.call("slowFalling"))) return false;
    auto positions = g.call("iterator", g.call("blockPositions", g.call("box", p)));
    auto web = g.call("web");
    while (g.call<bool>("hasNext", positions)) {
        LocalFrame frame(g.env, 16); frameCheck(g.env, frame);
        if (g.same(g.call("block", g.call("next", positions)), web)) return false;
    }
    return true;
}
bool Runtime::waitForCrit(Api& g) {
    auto p = owner.value;
    double motionY = g.call<double>("vy", g.call("motion", p));
    if (g.call<bool>("fallFlying", p) || !allowsCritical(g) || motionY < -.08) return false;
    float delay = g.call<float>("attackDelay", p);
    float until = std::max(delay * .9f - .5f - g.call<float>("cooldown", p, 0.0f) * delay, 0.0f);
    float ticks = std::max(until, static_cast<float>(motionY / .08));
    float base = (ticks + .5f) / delay;
    if (.5f * .75f <= std::min(.2f + base * base * .8f, 1.0f)) return false;
    return !willLand(g, static_cast<int>(ticks * 1.3f));
}
bool Runtime::willLand(Api& g, int ticks) {


    auto position = g.call("position", owner.value), motion = g.call("motion", owner.value);
    auto look = g.call("view", owner.value, rotation.sentPitch, rotation.sentYaw);
    for (int i = 0; i < ticks; ++i) {
        auto next = simulateFall(g, motion, look, rotation.sentPitch);
        auto standing = g.call("standingBox", owner.value, position);
        auto swept = g.call("expand", standing, next);
        bool supported = g.call<bool>("supported", owner.value, swept);
        g.env->DeleteLocalRef(standing); g.env->DeleteLocalRef(swept);
        if (supported) return true;
        auto moved = g.call("add", position, next);
        g.env->DeleteLocalRef(position); g.env->DeleteLocalRef(motion);
        position = moved; motion = next;
    }
    return false;
}
jobject Runtime::simulateFall(Api& g, jobject motion, jobject look, float xRot) {
    double x = g.call<double>("vx", motion), y = g.call<double>("vy", motion), z = g.call<double>("vz", motion);
    double lx = g.call<double>("vx", look), ly = g.call<double>("vy", look), lz = g.call<double>("vz", look);
    bool slow = false;
    if (y <= 0) {
        auto effect = g.call("slowFalling");
        slow = g.call<bool>("effect", owner.value, effect);
        g.env->DeleteLocalRef(effect);
    }
    double gravity = slow ? .01 : .08;
    float pitch = xRot * rad;
    double horizontalLook = std::sqrt(lx * lx + lz * lz), horizontalMotion = std::sqrt(x*x + z*z);
    float cos = g.call<float>("cos", pitch);
    double lift = cos * cos * std::min(1.0, std::sqrt(lx*lx + ly*ly + lz*lz) / .4);
    y += gravity * (-1 + lift * .75);
    if (y < 0 && horizontalLook > 0) {
        double push = y * -.1 * lift; x += lx * push / horizontalLook; y += push; z += lz * push / horizontalLook;
    }
    if (pitch < 0 && horizontalLook > 0) {
        double push = horizontalMotion * -g.call<float>("sin", pitch) * .04;
        x += -lx * push / horizontalLook; y += push * 3.2; z += -lz * push / horizontalLook;
    }
    if (horizontalLook > 0) { x += (lx / horizontalLook * horizontalMotion - x) * .1; z += (lz / horizontalLook * horizontalMotion - z) * .1; }
    float factor = blockSpeedFactor(g, owner);
    return g.call("vec", x * .99 * factor, y * .98, z * .99 * factor);
}
jobject Runtime::findTarget(Api& g) {
    jobject closest = nullptr;
    double distance = static_cast<float>(config->range()) * static_cast<float>(config->range());
    auto iterator = g.call("iterator", g.call("entities"));
    auto eyes = g.call("eyes", owner.value);
    friends.load(g, host);
    while (g.call<bool>("hasNext", iterator)) {


        auto e = g.call("next", iterator);
        bool choose = false;
        {
            LocalFrame frame(g.env, 64); frameCheck(g.env, frame);
            if (g.call<bool>("living", e) && !g.same(e, owner) && g.call<bool>("alive", e)
                && !g.call<bool>("armorStand", e) && !g.call<bool>("spectator", e) && g.call<bool>("attackable", e)
                && selected(g, e) && canSee(g, e)) {
                double squared = g.call<double>("boxDistance", g.call("box", e), eyes);
                if (squared <= distance) { choose = true; distance = squared; }
            }
        }
        if (choose) { if (closest) g.env->DeleteLocalRef(closest); closest = e; }
        else g.env->DeleteLocalRef(e);
    }
    return closest;
}
bool Runtime::selected(Api& g, jobject entity) {
    if (g.call<bool>("isPlayer", entity)) {

        if (friends.contains(g, g.call("name", entity))) return false;
        bool naked = g.call<int>("armor", entity) == 0, invisible = g.call<bool>("invisible", entity);
        bool selected = config->target(0) || (naked && config->target(2)) || (invisible && config->target(4)) || (naked && invisible && config->target(3));
        return math::targetPlayer(teammate(g, entity), config->target(1), selected);
    }
    if (g.call<bool>("animal", entity)) return config->target(6);
    return g.call<bool>("mob", entity) && config->target(5);
}
bool Runtime::teammate(Api& g, jobject other) {
    auto p = owner.value;
    if (g.same(p, other)) return false;
    if (friends.contains(g, g.call("name", other)) || g.call<bool>("allied", p, other)) return true;
    auto color = g.call("color", p);
    if (color && g.call<bool>("equal", color, g.call("color", other))) return true;
    for (auto slot : {"feet", "legs", "chest", "head"}) {
        auto value = g.call(slot), dye = g.call("dye", p, value);
        if (dye && g.call<bool>("equal", dye, g.call("dye", other, value))) return true;
    }
    return false;
}
bool Runtime::canSee(Api& g, jobject entity) { return config->walls() || g.call<bool>("sight", owner.value, entity); }
jobject Runtime::aimPoint(Api& g, jobject entity, double fx, double fy, double fz, double spread) {
    auto eyes = g.call("eyes", owner.value), box = g.call("box", entity);
    double inset = std::min(.05, std::min({g.call<double>("sizeX", box), g.call<double>("sizeY", box), g.call<double>("sizeZ", box)}) * .25);
    auto inner = g.call("deflate", box, inset);
    double minX = g.call<double>("minX", inner), minY = g.call<double>("minY", inner), minZ = g.call<double>("minZ", inner);
    double maxX = g.call<double>("maxX", inner), maxY = g.call<double>("maxY", inner), maxZ = g.call<double>("maxZ", inner);
    auto nearest = g.call<bool>("contains", inner, eyes) ? g.call("center", inner) : g.call("vec",
        std::clamp(g.call<double>("vx", eyes), minX, maxX), std::clamp(g.call<double>("vy", eyes), minY, maxY), std::clamp(g.call<double>("vz", eyes), minZ, maxZ));
    if (spread <= 0) return nearest;
    return g.call("lerp", nearest, g.call("vec", lerp(fx,minX,maxX), lerp(fy,minY,maxY), lerp(fz,minZ,maxZ)), spread);
}
float Runtime::gcd(Api& g) {
    double scaled = g.call<double>("sensitivity") * .6f + .2f;
    double cubed = scaled * scaled * scaled;
    return g.call<bool>("scoping", owner.value) && g.call<bool>("firstPerson") ? static_cast<float>(cubed) * .15f : static_cast<float>(cubed * 8) * .15f;
}
void Runtime::updateRotation(Api& g, jobject entity, double range) {
    auto& r = rotation; auto& c = *config;
    int id = g.call<int>("id", entity); bool switched = id != r.targetId;
    const auto rollAim = [&] { r.aimX = r.random.unitDouble(); r.aimY = r.random.unitDouble(); r.aimZ = r.random.unitDouble(); };
    if (switched) { r.targetId = id; r.aimAge = 0; rollAim(); }
    else if (c.reroll() > 0 && ++r.aimAge >= c.reroll()) { r.aimAge = 0; rollAim(); }
    if (!r.lastSpoofed) r.yawVelocity = r.pitchVelocity = 0;
    const auto speed = [&](float min, float max) { return c.variance() ? min + r.random.unitFloat() * (std::max(min,max) - min) : min; };
    if (!r.lastSpoofed || switched) { r.yawSpeed = speed(c.yawSpeed(), c.yawMax()); r.pitchSpeed = speed(c.pitchSpeed(), c.pitchMax()); }
    auto eyes = g.call("eyes", owner.value), aim = aimPoint(g, entity, r.aimX,r.aimY,r.aimZ,c.spread());
    if (g.call<double>("distanceSquared", eyes, aim) > range * range) aim = aimPoint(g, entity, 0,0,0,0);
    auto delta = g.call("subtract", aim, eyes);
    r.targetYaw = r.sentYaw; r.targetPitch = r.sentPitch;
    if (g.call<double>("lengthSquared", delta) >= 1.0e-8) {
        double x = g.call<double>("vx", delta), y = g.call<double>("vy", delta), z = g.call<double>("vz", delta);
        float raw = static_cast<float>(g.call<double>("atan2", z, x) * deg) - 90;
        r.targetYaw = r.sentYaw + math::wrap(raw - r.sentYaw);
        r.targetPitch = std::clamp(static_cast<float>(-(g.call<double>("atan2", y, std::sqrt(x*x + z*z)) * deg)), -90.0f, 90.0f);
    }
    r.hasTarget = true;
    const auto tickSpeed = [&](float speed) { return c.variance() ? speed * (1 + r.random.triangle(.1f)) : speed; };
    r.yaw = r.sentYaw + step(g, math::wrap(r.targetYaw - r.sentYaw), tickSpeed(r.yawSpeed), true);
    r.pitch = r.sentPitch + step(g, r.targetPitch - r.sentPitch, tickSpeed(r.pitchSpeed), false);
    if (c.yawJitter() > 0) r.yaw += r.random.triangle(c.yawJitter());
    if (c.pitchJitter() > 0) r.pitch += r.random.triangle(c.pitchJitter());
    r.pitch = std::clamp(r.pitch, -90.0f, 90.0f);
    if (c.sensitivityFix()) { float grid = gcd(g); r.yaw = math::snap(r.sentYaw,r.yaw,grid); r.pitch = math::snapClamped(r.sentPitch,r.pitch,grid,-90,90); }
    r.active = true;
}
float Runtime::step(Api& g, float delta, float speed, bool yawAxis) {
    auto& c = *config; auto& r = rotation;
    float result = math::step(c.rotation(),delta,speed,c.smoothing(),c.sensitivityFix() ? gcd(g) : .01f,c.acceleration(),c.startSpeed(),yawAxis ? r.yawVelocity : r.pitchVelocity);
    if (c.rotation() == 3) { if (yawAxis) r.yawVelocity = std::abs(result); else r.pitchVelocity = std::abs(result); }
    return result;
}
bool Runtime::aimingAt(Api& g, jobject entity, double range) {
    if (!entity || !owner.value) return false;
    auto eyes = g.call("eyes", owner.value);
    auto look = g.call("view", owner.value, rotation.sentPitch, rotation.sentYaw);
    auto end = g.call("add", eyes, g.call("scale", look, std::max(range, g.call<double>("interactionRange", owner.value))));
    auto box = g.call("inflate", g.call("box", entity), static_cast<double>(g.call<float>("pickRadius", entity)));
    auto lagged = g.call("moveBox", box, g.call<double>("oldX", entity) - g.call<double>("x", entity),
        g.call<double>("oldY", entity) - g.call<double>("y", entity), g.call<double>("oldZ", entity) - g.call<double>("z", entity));
    return g.call<bool>("contains", box, eyes) || g.call<bool>("clipBox", box, eyes, end)
        || g.call<bool>("contains", lagged, eyes) || g.call<bool>("clipBox", lagged, eyes, end);
}
bool Runtime::stopBlock(Api& g) {
    watchdogRelease(g, true);
    block.visual = false;
    auto p = g.call("player"), mode = g.call("mode");
    if (!p || !mode) { block.enforced.reset(g.env); return false; }
    if (g.call<bool>("useDown")) return false;
    block.enforced.reset(g.env);
    if (!g.call<bool>("using", p)) return false;
    g.call<void>("release", mode, p); return true;
}
void Runtime::detachBlock(Api& g) {
    try { stopBlock(g); }
    catch (...) { watchdogDrop(g.env); block.enforced.reset(g.env); block.visual = false; throw; }
    watchdogDrop(g.env);
    block.enforced.reset(g.env); block.visual = false;
}
jobject Runtime::blockHand(Api& g) {
    for (auto name : {"mainHand", "offHand"}) {
        auto hand = g.call(name), stack = g.call("itemInHand", owner.value, hand);
        if (g.call<bool>("blockAnimation", stack) && g.call<bool>("itemEnabled", stack) && !g.call<bool>("itemCooldown", owner.value, stack)) return hand;
    }
    return nullptr;
}
bool Runtime::use(Api& g, jobject hand) {
    auto result = g.call("use",owner.value,hand);
    if (!g.call<bool>("success",result)) return false;


    swing(g,result,hand); return true;
}
void Runtime::swing(Api& g, jobject success, jobject hand) { if (g.call<bool>("clientSwing",success)) g.call<void>("swing",owner.value,hand); }
void Runtime::sendPre(Api& g, jobject entity) {
    if (!tracking(g) || !g.same(entity,owner)) return;
    auto& r = rotation;
    auto scaffoldRotation=scaffold.rotation();
    if (!scaffoldRotation) scaffoldRotation=bedbreaker.aim;
    if (!scaffoldRotation && !r.active) scaffoldRotation=safewalk.rotation();
    if (r.active || scaffoldRotation) {
        if (!lastYaw.value) {
            auto type = g.call("localPlayerClass");
            lastYaw.reset(g.env,g.call("field",type,g.text("yRotLast")));
            lastPitch.reset(g.env,g.call("field",type,g.text("xRotLast")));
        }
        g.call<void>("setFloat",lastYaw.value,owner.value,r.sentYaw);
        g.call<void>("setFloat",lastPitch.value,owner.value,r.sentPitch);
    }
    r.lastSpoofed = r.active || scaffoldRotation.has_value();
    modelSentYaw = scaffoldRotation ? static_cast<float>(scaffoldRotation->yaw) : r.active ? r.yaw : g.call<float>("yaw",owner.value);
    modelSentPitch = scaffoldRotation ? static_cast<float>(scaffoldRotation->pitch) : r.active ? r.pitch : g.call<float>("pitch",owner.value);
}
jobject Runtime::input(Api& g, jobject original) {
    if (!g.call<bool>("sameThread") || !tracking(g) || !world.value) return original;
    const auto finish=[&](jobject value) {


        if(safewalk.decision.active()) {
            const auto aim=bedAim(g,owner.value,true);
            const double basis=aim ? aim->yaw : movement(g,owner.value) ? rotation.yaw : g.call<float>("yaw",owner.value);
            value=safewalk.input(g,value,basis);
        }
        return nofall.input(g,stasis.input(g,value));
    };
    const bool resetJump = nodelay.jump(g, owner.value);
    if(scaffold.active()) {
        auto result=scaffold.input(g,owner.value,original);
        if(!resetJump)return finish(result);
        return finish(g.call("input",g.call<bool>("inputForward",result),g.call<bool>("inputBackward",result),
            g.call<bool>("inputLeft",result),g.call<bool>("inputRight",result),true,
            g.call<bool>("inputShift",result),g.call<bool>("inputSprint",result)));
    }
    const bool aura = config->enabled() || projectileActive;
    const auto miningAim=bedbreaker.aim;
    if (!aura && !miningAim && !resetJump) return finish(original);
    bool forward = g.call<bool>("inputForward",original), backward = g.call<bool>("inputBackward",original);
    bool left = g.call<bool>("inputLeft",original), right = g.call<bool>("inputRight",original);
    if (aura || miningAim) {
        float x = (left ? 1.f : 0.f) - (right ? 1.f : 0.f);
        float z = (forward ? 1.f : 0.f) - (backward ? 1.f : 0.f);
        if ((miningAim && bedbreaker.config.moveFix==2) || (!miningAim && rotation.active && (projectileActive || config->moveFix()==2))) {
            const float yaw=miningAim ? static_cast<float>(miningAim->yaw) : rotation.yaw;
            float angle = (g.call<float>("yaw",owner.value) - yaw) * rad;
            float sin = g.call<float>("sin",angle), cos = g.call<float>("cos",angle);
            float nx = x*cos - z*sin, nz = z*cos + x*sin;
            x = static_cast<float>(math::round(nx)); z = static_cast<float>(math::round(nz));
        }
        forward = z>0; backward = z<0; left = x>0; right = x<0;
    }
    return finish(g.call("input",forward,backward,left,right,resetJump || g.call<bool>("inputJump",original),
        g.call<bool>("inputShift",original),g.call<bool>("inputSprint",original) && !(aura && stopSprint(g))));
}
bool Runtime::lagReceive(Api& g, jobject packet, jobject listener) {
    if (!lag.active()) return false;


    if (!tracking(g) || !world.value || !owner.value || !g.call<bool>("gameListener", listener)) {
        lag.detach(g, true);
        return false;
    }
    return lag.receive(g, packet, listener);
}
void Runtime::packet(Api& g, jobject packet) {

    if (!running(g) || !g.call<bool>("sameThread") || !tracking(g)) return;
    if(host.aimbot) {
        if(auto position=g.call("projectilePacketPosition",packet)) {
            projectileSentPosition={g.call<double>("vx",position),g.call<double>("vy",position),g.call<double>("vz",position)};
            projectileHasSentPosition=true;
        }
    }
    if (g.call<bool>("movePacket",packet) && g.call<bool>("hasRotation",packet))
        rotation.capture(g.call<float>("packetYaw",packet,rotation.sentYaw),g.call<float>("packetPitch",packet,rotation.sentPitch));
    else if (g.call<bool>("usePacket",packet)) rotation.capture(g.call<float>("useYaw",packet),g.call<float>("usePitch",packet));
}
void Runtime::position(Api& g, jobject packet) {
    if (tracking(g) && g.call<bool>("positionPacket",packet)) {
        rotation.capture(g.call<float>("positionYaw",packet),g.call<float>("positionPitch",packet));
        projectileHasSentPosition=false; projectileTargets.clear();
        bedbreaker.teleported(g,owner.value);
    }
}
float Runtime::blockSpeedFactor(Api& g, jobject entity) {
    if (!blockSpeed.value) blockSpeed.reset(g.env,g.call("declaredMethod",g.call("entityClass"),g.text("getBlockSpeedFactor")));
    return g.call<float>("invokeFloat",blockSpeed.value,entity);
}
void Runtime::postTick(Api& g, jobject entity) {
    if (!tracking(g) || !g.same(entity,owner)) return;
    oldYaw = modelYaw; oldPitch = modelPitch; oldBody = bodyYaw;
    modelYaw = modelSentYaw; modelPitch = modelSentPitch;
    if(scaffold.active() && scaffold.config.technique==scaffold::Technique::HypixelSprint && scaffold.rotation()) {




        bodyYaw=modelYaw;
        return;
    }
    double dx = g.call<double>("x",owner.value)-g.call<double>("oldX",owner.value), dz = g.call<double>("z",owner.value)-g.call<double>("oldZ",owner.value);
    float target = bodyYaw;
    if (static_cast<float>(dx*dx + dz*dz) > .0025000002f) {
        float moveYaw = static_cast<float>(g.call<double>("atan2",dz,dx)*deg)-90;
        float offset = std::abs(math::wrap(modelYaw)-moveYaw);
        target = 95 <= offset && offset < 265 ? moveYaw-180 : moveYaw;
    }
    if (g.call<float>("attackAnim",owner.value)>0) target = modelYaw;
    bodyYaw += math::wrap(target-bodyYaw)*.3f;
    float overshoot = math::wrap(modelYaw-bodyYaw);
    if (std::abs(overshoot)>50) bodyYaw += overshoot-std::copysign(50.0f,overshoot);
}
void Runtime::model(Api& g, jobject entity, jobject state, float partial) {
    if ((!local(g,entity) && !(scaffoldLocal(g,entity) && (scaffold.rotation() || bedbreaker.aim || projectileActive || safewalk.rotation()))) || g.call<bool>("passenger",owner.value)) return;
    float body = rotLerp(partial,oldBody,bodyYaw);
    g.call<void>("model",state,body,math::wrap(rotLerp(partial,oldYaw,modelYaw)-body),oldPitch+partial*(modelPitch-oldPitch));
}
bool Runtime::wantsBlockVisual(Api& g) { return active(g) && config->block()==2 && block.visual; }















int Runtime::blockIntent(Api& g, jobject entity, jobject hand, jobject stack) {
    if (!g.same(entity,g.call("player")) || !g.same(hand,g.call("mainHand")) || !g.call<bool>("sword",stack)) return 0;
    const bool autoblocking = (active(g) && config->block() == 2 && (target.value || block.intent > 0)) || wantsBlockVisual(g);
    const bool own = g.call<bool>("useDown")
        || (g.call<bool>("using",entity) && g.same(g.call("usedHand",entity),g.call("mainHand")) && g.call<bool>("sword",g.call("useItem",entity)));
    return (autoblocking ? 1 : 0) | (own ? 2 : 0);
}




constexpr bool block_pose_shown = false;
void Runtime::blockPose(Api& g, jobject entity, jobject hand, jobject stack, float swing, jobject pose) {
    if (!block_pose_shown || blockIntent(g,entity,hand,stack) == 0) return;
    float loop = 0;
    if (!g.call<bool>("attackDown")) blockSwingStarted = -1;
    else { auto now = g.call<jlong>("nanoTime"); if (blockSwingStarted<0) blockSwingStarted = now; loop = static_cast<float>((now-blockSwingStarted)%260'000'000)/260'000'000; }
    float progress = std::max(std::clamp(swing,0.0f,1.0f),loop), side = g.call<bool>("rightArm",owner.value) ? 1.f : -1.f;
    float y = -static_cast<float>(std::sin(std::sqrt(static_cast<double>(progress))*std::numbers::pi))*2;
    g.call<void>("translate",pose,0.0f,y/10+.1f,0.0f);
    const auto rotate = [&](float degrees, float x, float y, float z) {
        if (degrees==0) return;
        float length = static_cast<float>(std::sqrt(static_cast<double>(x*x+y*y+z*z)));
        if (length<1.0e-6f) return;
        g.call<void>("rotate",pose,degrees,x/length,y/length,z/length);
    };
    rotate(y*10*side,0,1,0); rotate(250,.2f*side,1,-.6f); rotate(-10,1,.5f,1); rotate(-y*20,.5f,1,0);
}
}
