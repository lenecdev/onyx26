#pragma once
#include "aura_math.hpp"
#include "projectile_math.hpp"
#include "modules/aimbot.hpp"
#include "autoblock.hpp"
#include "game_api.hpp"
#include "autosprint.hpp"
#include "velocity.hpp"
#include "stasis.hpp"
#include "jumpreset.hpp"
#include "nohunger.hpp"
#include "safewalk.hpp"
#include "nofall.hpp"
#include "noslow.hpp"
#include "bedbreaker.hpp"
#include "fastmine.hpp"
#include "lag.hpp"
#include "hitsound.hpp"
#include "particles.hpp"
#include "nodelay.hpp"
#include "deposit.hpp"
#include "inventory_manager.hpp"
#include "inventory_task.hpp"
#include "cheststealer.hpp"
#include "scaffold/runtime.hpp"
#include "random.hpp"
#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <utility>

namespace onyx::gameplay {
struct Host {
    std::function<std::array<double, 31>()> snapshot;
    std::function<void()> disable;
    std::function<std::u16string()> storage;
    std::function<AutoSprintSnapshot()> autosprint;
    std::function<VelocitySnapshot()> velocity;
    std::function<scaffold::Config()> scaffold;
    std::function<BedBreakerSnapshot()> bedbreaker;
    std::function<HitSoundSnapshot()> hitsound;
    std::function<ParticlesSnapshot()> particles;
    std::function<NoDelaySnapshot()> nodelay;
    std::function<DepositSnapshot()> deposit;

    std::function<void(JNIEnv*, const std::string&, bool good)> chat;
    std::function<AimbotSnapshot()> aimbot;
    std::function<void(bool,int)> projectileNotice;
    std::function<InventoryManagerSnapshot()> inventoryManager;
    std::function<ChestStealerSnapshot()> cheststealer;
    std::function<void(std::string_view)> disableInventory;
    std::function<void()> resetActivityBinds;
    std::function<StasisSnapshot()> stasis;
    std::function<JumpResetSnapshot()> jumpreset;
    std::function<FastMineSnapshot()> fastmine;
    std::function<BacktrackSnapshot()> backtrack;
    std::function<NoHungerSnapshot()> nohunger;
    std::function<SafeWalkSnapshot()> safewalk;
    std::function<NoFallSnapshot()> nofall;
    std::function<NoSlowSnapshot()> noslow;
};
struct Protocol {
    bool probed{}, present{};
    Ref implementation, version, v18, target, older;
    bool poll(Api& g);
    bool legacy(Api& g);
    void reset(Api& g);
};
struct Friends {
    std::vector<std::pair<std::u16string, std::u16string>> names;
    Ref file;
    bool valid(Api& g, const std::u16string& name);
    void load(Api& g, const Host& host);
    bool contains(Api& g, jobject name);
    std::u16string command(Api& g, const Host& host, const std::u16string& line);
    void save(Api& g);
    void reset(Api& g) { names.clear(); file.reset(g.env); }
};


struct NextGame {
    bool pending{};
    std::chrono::steady_clock::time_point deadline{};
    std::u16string mode;

    std::pair<bool, std::u16string> command(Api& g);

    bool receive(Api& g, const Host& host, jobject packet);
};
struct Rotation {
    bool active{}, lastSpoofed{}, hasTarget{};
    float yaw{}, pitch{}, sentYaw{}, sentPitch{}, targetYaw{}, targetPitch{};
    int targetId = -1, aimAge{};
    double aimX{}, aimY{}, aimZ{};
    float yawSpeed{}, pitchSpeed{}, yawVelocity{}, pitchVelocity{};
    Random random;
    void reset() { active = false; targetId = -1; aimAge = 0; yawVelocity = pitchVelocity = 0; hasTarget = false; }
    void capture(float y, float p) { sentYaw = y; sentPitch = p; }
    float angle() const { return hasTarget ? std::max(std::abs(math::wrap(targetYaw - sentYaw)), std::abs(targetPitch - sentPitch)) : 180; }
};
struct Block {
    Ref enforced;
    bool visual{};



    static constexpr int intentTicks = 10;
    int intent{};
};


struct Runtime {
    std::recursive_mutex mutex;
    Bindings bindings;
    Host host;
    AutoSprint autosprint;
    Velocity velocity;
    Stasis stasis;
    JumpReset jumpreset;
    NoHunger nohunger;
    SafeWalk safewalk;
    NoFall nofall;
    NoSlow noslow;
    HitSound hitsound;
    HitParticles particles;
    scaffold::Controller scaffold;
    bedbreaker::Controller bedbreaker;
    FastMine fastmine;
    lag::Runtime lag;
    NoDelay nodelay;
    Deposit deposit;
    InventoryManager inventoryManager;
    InventoryTask inventoryTask,chestTask;
    ChestStealer cheststealer;
    bool projectileActive{}, projectileSending{};
    Ref projectileStack;
    bool projectilePreviewValid{}, projectileHasTarget{};
    double projectileSpeed{}, projectileFlightTicks{}, projectilePreviousSpeed{}, projectilePreviousFlightTicks{};
    int projectileTargetId{-1}, projectileLockedTarget{-1}, projectileLockItem{-1};
    bool projectileHasSentPosition{};
    projectile::Vec projectileSentPosition{}, projectileInherited{}, projectilePreviousInherited{};
    int projectileItem{-1}, projectileSampleTick{-1};
    float projectilePreviousYaw{}, projectilePreviousPitch{}, projectileSampleYaw{}, projectileSamplePitch{};
    std::unordered_map<int,projectile::MotionSample> projectileTargets;
    std::optional<scaffold::Aim> projectilePreview(Api& g,jobject entity,jobject stack,float partial);
    bool aimbotTick(Api& g, jobject hand=nullptr);
    std::optional<scaffold::Aim> bedAim(Api& g,jobject entity,bool movement=false) {
        return scaffoldLocal(g,entity) && (!movement || bedbreaker.config.moveFix!=0) ? bedbreaker.aim : std::nullopt;
    }
    bool scaffoldLocal(Api& g,jobject entity) {return g.call<bool>("sameThread") && tracking(g) && world.value && g.same(entity,owner);}

    std::optional<scaffold::Aim> safewalkAim(Api& g,jobject entity) {
        if(!safewalk.owner)return std::nullopt;
        return scaffoldLocal(g,entity) ? safewalk.rotation() : std::nullopt;
    }
    void safewalkTick(Api& g,jobject entity);
    void nofallTick(Api& g,jobject entity);

    bool noslowLocal(Api& g,jobject entity,std::uint32_t source) {
        return noslow.on(source) && g.same(entity,owner) && scaffoldLocal(g,entity);
    }
    std::optional<scaffold::Aim> scaffoldAim(Api& g,jobject entity,bool movement=false) {
        return scaffoldLocal(g,entity) && (!movement || scaffold.correction()) ? scaffold.rotation() : std::nullopt;
    }
    bool stopped = true, restartPending{}, failed{}, playerWasDead{}, packetLogging{};
    void logPackets(Api&,jobject packet=nullptr,bool close=false) noexcept;
    std::optional<Config> config;
    Ref owner, world, target, lastYaw, lastPitch, blockSpeed;
    Random random;
    int targetAge{};
    std::int64_t nextAttackAt{}, manualUntil{}, blockSwingStarted = -1;
    bool manualBlocking{};
    Rotation rotation;
    Block block;
    Watchdog watchdog;
    Protocol protocol;
    Friends friends;
    NextGame next;
    float modelYaw{}, modelPitch{}, bodyYaw{}, oldYaw{}, oldPitch{}, oldBody{}, modelSentYaw{}, modelSentPitch{};

    bool running(Api& g);
    bool tracking(Api& g);
    bool active(Api& g);
    bool local(Api& g, jobject entity);
    bool rotates(Api& g, jobject entity);
    bool movement(Api& g, jobject entity);
    void start();
    void gameTick(Api& g);
    void tick(Api& g, jobject entity);
    void auraTick(Api& g, jobject entity);
    void configure(Api& g, Config next);
    void reset(Api& g);
    void detach(Api& g);
    void shutdown(Api& g);
    void fail(Api& g) noexcept;
    void attack(Api& g, std::int64_t now);
    void strike(Api& g, std::int64_t now);
    bool stopSprint(Api& g);
    bool canAttack(Api& g, std::int64_t now);
    bool canHit(Api& g);
    bool criticalReady(Api& g);
    bool allowsCritical(Api& g);
    bool waitForCrit(Api& g);
    bool willLand(Api& g, int ticks);
    jobject simulateFall(Api& g, jobject motion, jobject look, float pitch);
    jobject findTarget(Api& g);
    bool selected(Api& g, jobject entity);
    bool teammate(Api& g, jobject entity);
    bool canSee(Api& g, jobject entity);
    jobject aimPoint(Api& g, jobject entity, double fx, double fy, double fz, double spread);
    float gcd(Api& g);
    void updateRotation(Api& g, jobject entity, double range);
    float step(Api& g, float delta, float speed, bool yawAxis);
    bool aimingAt(Api& g, jobject entity, double range);
    bool stopBlock(Api& g);
    void detachBlock(Api& g);
    jobject blockHand(Api& g);

    bool watchdogBlocking(Api& g);
    void watchdogHold(Api& g);
    void watchdogFlush(Api& g);
    bool watchdogUnblock(Api& g);
    void watchdogReblock(Api& g);
    bool watchdogAttack(Api& g);
    void watchdogOpen(Api& g);
    void watchdogTick(Api& g);
    void watchdogPost(Api& g);
    void watchdogRelease(Api& g, bool clearPause);
    void watchdogDrop(JNIEnv* env);
    bool watchdogOutgoing(Api& g, jobject connection, jobject packet, jobject listener, bool flush);
    void watchdogTrack(Api& g, jobject packet);
    bool use(Api& g, jobject hand);
    void swing(Api& g, jobject success, jobject hand);
    void sendPre(Api& g, jobject entity);
    jobject input(Api& g, jobject original);
    bool lagReceive(Api& g, jobject packet, jobject listener);
    void packet(Api& g, jobject packet);
    void position(Api& g, jobject packet);
    void postTick(Api& g, jobject entity);
    void model(Api& g, jobject entity, jobject state, float partial);
    bool wantsBlockVisual(Api& g);
    void blockPose(Api& g, jobject entity, jobject hand, jobject stack, float swing, jobject pose);
    int blockIntent(Api& g, jobject entity, jobject hand, jobject stack);
    float blockSpeedFactor(Api& g, jobject entity);
};
Runtime& runtime();


void bind(JNIEnv* env, jclass bridge, jclass access, Host host);
void unbind(JNIEnv* env);





std::vector<std::u16string> friend_names(JNIEnv* env);


std::pair<bool, std::u16string> next_game(JNIEnv* env);


jobject hud_target(JNIEnv* env, bool aura_enabled, bool preview);
}
