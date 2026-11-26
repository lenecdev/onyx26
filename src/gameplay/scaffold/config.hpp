#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

namespace onyx::gameplay::scaffold {



template<class T> struct Range {
    T min, max;
    T sample(double unit) const {
        const T lo=std::min(min,max), hi=std::max(min,max);
        unit=std::isfinite(unit)?std::clamp(unit,0.,1.):0.;
        if constexpr (std::is_integral_v<T>)
            return static_cast<T>(std::clamp(double(lo)+std::floor(unit*(double(hi)-double(lo)+1)),double(lo),double(hi)));
        else return std::isfinite(lo) && std::isfinite(hi) ? std::lerp(lo,hi,unit) : T{};
    }
    bool operator==(const Range&) const = default;
};
enum class Technique { Normal, Expand, GodBridge, Breezily, HypixelSprint };
enum class SameY { Off, On, Falling, Hypixel, OnJump };
enum class SafeWalk { None, Safe, OnEdge };
enum class EdgeBehavior { Stop, Invert, Center };
enum class Swing { Both, Neither, Server, Client };
enum class FaceAim { Center, Random, Stabilized, NearestRotation, ReverseYaw, DiagonalYaw, AngleYaw, EdgePoint };
enum class Timing { Normal, OnTick, OnTickSnap };
enum class Correction { Off, Strict, Silent, ChangeLook };
enum class Smooth { Linear, Sigmoid, Acceleration };
enum class SprintMode { Unchanged, Force, Deny, DenyOnPlace, DenyOnGround };
enum class JumpAim { LookDown, FreeLook };
enum class ClickPattern { Stabilized, Efficient, Spamming, DoubleClick, Drag, Butterfly, NormalDistribution };
enum class Tower { Off, WatchdogTimer };
enum LedgeMode : unsigned { Jump=1, Sneak=2, StopInput=4, Backwards=8 };
struct Config {
    bool enabled{};
    std::uint32_t epoch{};
    Technique technique=Technique::Normal;
    Range<int> delay{0,0};
    double minDistance{};
    SameY sameY=SameY::Off;
    Swing swing=Swing::Both;
    bool edgeSafety=true;


    bool autoSpeed{};
    struct Blocks {
        std::vector<std::string> disallowed{"minecraft:tnt","minecraft:cobweb","minecraft:nether_portal"};
        std::vector<std::string> unfavorable{"minecraft:crafting_table","minecraft:jigsaw","minecraft:smithing_table",
            "minecraft:fletching_table","minecraft:enchanting_table","minecraft:cauldron","minecraft:magma_block"};
        bool operator==(const Blocks&) const = default;
    } blocks;
    struct AutoBlock {
        bool enabled=true, alwaysHold{};
        int reserveCount=1;
        bool operator==(const AutoBlock&) const = default;
    } autoBlock;
    struct Prediction {
        bool enabled=true;
        double startOffset=.2, edgeCutoff=.05;
        int warmup=2;
        bool operator==(const Prediction&) const = default;
    } prediction;
    struct Safety {
        SafeWalk mode=SafeWalk::Safe;
        Range<double> distance{.1,.15};
        Range<int> keep{1,2}, sneak{0,0};
        EdgeBehavior behavior=EdgeBehavior::Stop;
        bool jump{};
        bool operator==(const Safety&) const = default;
    } safety;
    struct Rotations {
        Smooth smooth=Smooth::Linear;
        Correction correction=Correction::Silent;
        Timing timing=Timing::Normal;
        bool considerInventory{};
        double resetThreshold=2;
        int resetTicks=5;
        Range<double> linearYaw{180,180}, linearPitch{180,180};
        Range<double> sigmoidYaw{180,180}, sigmoidPitch{180,180};
        double sigmoidSteepness=10, sigmoidMidpoint=.3;
        Range<double> yawAcceleration{20,25}, pitchAcceleration{20,25};
        bool dynamicAcceleration{};
        double distanceCoefficient=-1.393;
        Range<double> crosshairYaw{17,20}, crosshairPitch{17,20};
        bool accelerationError=true, constantError=true, sigmoidDeceleration{};
        double yawAccelerationError=.1, pitchAccelerationError=.1, yawConstantError=.1, pitchConstantError=.1;
        double decelerationSteepness=10, decelerationMidpoint=.3;
        bool operator==(const Rotations&) const = default;
    } rotations;
    struct Normal {
        FaceAim aim=FaceAim::Stabilized;
        bool requiresSight{}, stabilize=true, down{}, ceiling{}, headHitter{};
        Range<int> headHitDelay{0,0};
        struct Eagle {
            bool enabled{}, onlyGround=true;
            Range<int> blocks{0,0};
            Range<double> distance{.01,.05};
            bool operator==(const Eagle&) const = default;
        } eagle;
        struct Telly {
            bool enabled{};
            JumpAim jumpAim=JumpAim::FreeLook;
            int straightTicks{};
            Range<int> delay{0,0};





            bool disableOnJump{};
            bool operator==(const Telly&) const = default;
        } telly;
        bool operator==(const Normal&) const = default;
    } normal;
    int expandLength=4;
    struct GodBridge {
        unsigned modes=LedgeMode::Jump;
        int forceSneakBelow=3;
        Range<int> sneak{1,1};
        bool operator==(const GodBridge&) const = default;
    } godBridge;
    Range<double> breezilyDistance{.45,.5};
    struct HypixelSprintGroup {

        bool blink=true;
        double minSnap=30;


        double rotationSpeed=10;



        bool keepY=true;

        bool silentSwing=true;


        bool sneak=true;
        int sneakDelay=15;
        bool operator==(const HypixelSprintGroup&) const = default;
    } hypixel;





    struct TowerGroup {
        Tower mode=Tower::Off;
        int timerTicks=10;
        bool operator==(const TowerGroup&) const = default;
    } tower;
    struct Sprint {
        bool enabled{};
        SprintMode client=SprintMode::Unchanged, server=SprintMode::Unchanged;
        bool operator==(const Sprint&) const = default;
    } sprint;
    struct Attempts {
        bool enabled{}, failedOnly=true;
        Range<int> cps{5,8};
        ClickPattern pattern=ClickPattern::Stabilized;
        bool operator==(const Attempts&) const = default;
    } attempts;
    struct Acceleration {
        bool enabled{}, onlyGround{};
        double multiplier=.6;
        bool operator==(const Acceleration&) const = default;
    } acceleration;
    struct Strafe {
        bool enabled{}, onlyGround{}, hypixel{};
        double speed=.247;
        bool operator==(const Strafe&) const = default;
    } strafe;
    struct JumpStrafe {
        bool enabled{};
        Range<double> straight{.48,.49}, diagonal{.48,.49};
        bool operator==(const JumpStrafe&) const = default;
    } jumpStrafe;
    struct SpeedLimit {
        bool enabled{};
        double speed=.11;
        bool operator==(const SpeedLimit&) const = default;
    } speedLimit;
    bool operator==(const Config&) const = default;
};
}
