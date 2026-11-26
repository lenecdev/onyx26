#include "features.hpp"
#include <limits>

namespace onyx::gameplay::scaffold {
namespace {
void advance(int& value) { if(value<std::numeric_limits<int>::max()) ++value; }
Vec strafe(Vec motion, double speed, double yaw) {
    const Vec direction=Aim{yaw,0}.direction();
    return {direction.x*speed,motion.y,direction.z*speed};
}
Input stabilize(const Player& player, Input input, const Line& line) {
    if(input.jump && player.grounded) return input;
    const Vec delta=(line.nearest(player.position)-player.position).horizontal();
    const double threshold=delta.dot(player.motion.horizontal())>0?.075:.2;
    if(delta.horizontalSquared()<threshold*threshold) return input;
    const double yaw=Aim::toward({},delta,player.camera).yaw;
    const Input corrective=nearestInput(yaw,player.camera.yaw,input);
    if(!input.forward && !input.backward) {input.forward=corrective.forward;input.backward=corrective.backward;}
    if(!input.left && !input.right) {input.left=corrective.left;input.right=corrective.right;}
    return input;
}
}
void Features::reset() {
    configured_=initialized_=wasGrounded_=climbing_=false;
    placementY_=startY_=airTicks_=groundTicks_=moveTicks_=forceSneak_=edgeKeep_=edgeSneak_=headCooldown_=jumpDelay_=eagleBlocks_=eagleInterval_=0;
    jumps_=2;placedThisTick_=false;eagleDistance_=.01;edgeDistance_=.1;edgeCenter_.reset();
}
bool Features::configure(const Config& config, Random& random) {
    if(configured_ && previous_==config) return false;
    reset();previous_=config;configured_=true;
    jumpDelay_=config.normal.telly.delay.sample(random.unitDouble());
    eagleInterval_=config.normal.eagle.blocks.sample(random.unitDouble());
    eagleDistance_=config.normal.eagle.distance.sample(random.unitDouble());
    edgeDistance_=config.safety.distance.sample(random.unitDouble());
    return true;
}
void Features::begin(const Player& player) {
    const auto pos=Pos::containing(player.position);
    if(!pos) {initialized_=false;return;}
    if(!initialized_) {placementY_=pos->y-1;startY_=pos->y;jumps_=2;initialized_=true;}
    placedThisTick_=false;
    if(player.grounded) {
        placementY_=pos->y-1;airTicks_=0;advance(groundTicks_);
        if(!wasGrounded_) advance(jumps_);
    } else {advance(airTicks_);}
    wasGrounded_=player.grounded;
    if(player.input.jump) {startY_=pos->y;jumps_=2;climbing_=true;}
    else if(player.grounded) climbing_=false;
    if(player.input.moving()) advance(moveTicks_); else moveTicks_=0;
    if(headCooldown_>0) --headCooldown_;
}
void Features::placed(const Config& config, Random& random) {
    placedThisTick_=true;
    if(config.technique==Technique::Normal && config.normal.eagle.enabled && ++eagleBlocks_>eagleInterval_) {
        eagleBlocks_=0;eagleInterval_=config.normal.eagle.blocks.sample(random.unitDouble());
        eagleDistance_=config.normal.eagle.distance.sample(random.unitDouble());
    }
}
bool Features::down(World& world, const Player& player, const Config& config, bool requireSupport) const {
    if(config.technique!=Technique::Normal || !config.normal.down || !player.input.sneak) return false;
    const auto pos=Pos::containing(player.position);
    return pos && (!requireSupport || world.block(pos->offset(0,-2,0)).supportsCenter);
}
Pos Features::targetedPosition(Pos pos, World& world, const Player& player, const Config& config) {
    if(down(world,player,config,false)) return pos.offset(0,-2,0);
    const auto current=Pos::containing(player.position);
    if(config.technique==Technique::Normal && config.normal.ceiling && current && world.block(current->offset(0,-1,0)).supportsCenter) return pos.offset(0,3,0);
    if(player.input.jump && (!player.input.moving() || player.horizontalCollision)) return pos.offset(0,-1,0);
    if(!tellySuspended(config)) switch(config.sameY) {
        case SameY::Off: break;
        case SameY::On: pos.y=placementY_;return pos;
        case SameY::Falling: if(player.motion.y<.2) {pos.y=placementY_;return pos;} break;
        case SameY::OnJump: if(!climbing_) {pos.y=placementY_;return pos;} break;
        case SameY::Hypixel:

            if(std::abs(player.motion.y-(-.15233518685055708))<=1e-7 && jumps_>=2) {jumps_=0;pos.y=startY_;}
            else pos.y=startY_-1;
            return pos;
    }
    return pos.offset(0,-1,0);
}
bool Features::doNotAim(const Config& config) const {
    return config.technique==Technique::Normal && config.normal.telly.enabled && !tellySuspended(config)
        && airTicks_<=config.normal.telly.straightTicks && groundTicks_>=jumpDelay_;
}
bool Features::tellySuspended(const Config& config) const {
    return config.technique==Technique::Normal && config.normal.telly.enabled
        && config.normal.telly.disableOnJump && climbing_;
}
MovementResult Features::movement(World& world, const Player& player, Input input, int blocks, bool aimReady,
                                  const std::optional<Line>& line, const Config& config, Random& random) {
    Vec motion=player.motion;
    const bool normal=config.technique==Technique::Normal;
    if(normal && config.normal.stabilize && line) input=stabilize(player,input,*line);
    if(normal && config.normal.telly.enabled && !tellySuspended(config) && player.grounded && player.input.moving() && blocks>0) {
        if(config.normal.telly.jumpAim==JumpAim::LookDown || (groundTicks_>=jumpDelay_ && (doNotAim(config) || config.normal.telly.straightTicks==0))) input.jump=true;
    }
    if(normal && config.normal.headHitter && player.grounded && player.input.moving() && headCooldown_==0) {
        if(const auto pos=Pos::containing(player.position);pos && !world.block(pos->offset(0,2,0)).collision.empty()) {
            input.jump=true;headCooldown_=config.normal.headHitDelay.sample(random.unitDouble());
        }
    }
    if(normal && config.normal.eagle.enabled && (!config.normal.eagle.onlyGround || player.grounded)
        && eagleBlocks_==0 && !player.flying && Planner::closeToEdge(world,player,input,eagleDistance_)) input.sneak=true;
    if(config.edgeSafety && !player.flying && Planner::closeToEdge(world,player,input,.1)) {
        if(blocks<=0 || !aimReady) forceSneak_=std::max(forceSneak_,1);
        const auto action=Techniques::godLedge(config,true,aimReady,blocks,player.jumpPower,random);
        input.jump=input.jump || action.jump;
        if(action.stop) input.stop();
        if(action.backwards) {input.forward=false;input.backward=true;}
        forceSneak_=std::max(forceSneak_,action.sneakTicks);
    }
    if(forceSneak_>0) {input.sneak=true;--forceSneak_;}
    if(config.safety.mode==SafeWalk::OnEdge) {
        const double distance=std::min(std::sqrt(player.motion.horizontalSquared()),edgeDistance_);
        bool edge=player.grounded && !input.sneak && Planner::closeToEdge(world,player,input,distance);

        if(edge && edgeCenter_) edge=(*edgeCenter_-(player.position+player.motion)).horizontalSquared()>(*edgeCenter_-player.position).horizontalSquared();
        if(edge) {
            if(edgeKeep_==0) {edgeKeep_=config.safety.keep.sample(random.unitDouble());edgeDistance_=config.safety.distance.sample(random.unitDouble());}
            if(edgeSneak_==0) edgeSneak_=config.safety.sneak.sample(random.unitDouble());
        }
        if(edgeKeep_>0) {
            --edgeKeep_;
            if(config.safety.behavior==EdgeBehavior::Invert) {input.invert();input.jump=false;}
            else if(config.safety.behavior==EdgeBehavior::Center || player.motion.horizontalSquared()>.05*.05) {
                const auto pos=Pos::containing(player.position);
                const Vec center=edgeCenter_.value_or(pos?pos->center():player.position);
                const Vec delta=(center-player.position).horizontal();
                if(delta.lengthSquared()>1e-12) input=nearestInput(Aim::toward({},delta,player.camera).yaw,player.camera.yaw,input);
                else input.stop();
            } else {input.stop();input.jump=false;}
            input.jump=input.jump || config.safety.jump;
        }
        if(edgeSneak_>0) {--edgeSneak_;input.sneak=true;}
        if(const auto pos=Pos::containing(player.position)) {
            Vec center=pos->center();center.y=player.position.y;
            if(Planner::supported(world,player.bounds.moved(center-player.position))) edgeCenter_=center;
        }
    }
    if(config.speedLimit.enabled && player.motion.horizontalSquared()>config.speedLimit.speed*config.speedLimit.speed) input.stop();


    if(down(world,player,config,true)) input.sneak=false;
    if(config.acceleration.enabled && (!config.acceleration.onlyGround || player.grounded)) {
        motion.x*=config.acceleration.multiplier;motion.z*=config.acceleration.multiplier;
    }
    if(config.strafe.enabled && (!config.strafe.onlyGround || player.grounded) && player.input.moving()) {


        const double speed=config.strafe.hypixel ? (player.tick%20==0 || moveTicks_<=7 ? .09800000190734863 : player.speedEffect?.295:.207) : config.strafe.speed;
        motion=strafe(motion,speed,player.input.movementYaw(player.camera.yaw));
    }
    if(config.sprint.enabled) {
        input.sprint=sprint(config.sprint.client,input.sprint,input.moving(),player.grounded,placedThisTick_);
        input.sprint=sprint(config.sprint.server,input.sprint,input.moving(),player.grounded,placedThisTick_);
    }
    return {input,motion};
}
Vec Features::afterJump(const Player& player, const Config& config, Random& random) {
    groundTicks_=0;jumpDelay_=config.normal.telly.delay.sample(random.unitDouble());
    if(!config.jumpStrafe.enabled || !player.input.moving()) return player.motion;
    const double yaw=player.input.movementYaw(player.camera.yaw);
    const bool straight=std::fmod(roundEven((yaw+180)/45)*45,90)==0;
    return strafe(player.motion,(straight?config.jumpStrafe.straight:config.jumpStrafe.diagonal).sample(random.unitDouble()),yaw);
}
bool Features::sprint(SprintMode mode, bool original, bool moving, bool ground, bool placed) {
    switch(mode) {
        case SprintMode::Unchanged: return original;
        case SprintMode::Force: return moving || original;
        case SprintMode::Deny: return false;
        case SprintMode::DenyOnPlace: return original && !placed;
        case SprintMode::DenyOnGround: return !ground;
    }
    return original;
}
bool Features::sprint(bool original, const Player& player, const Config& config, bool network) const {
    return config.sprint.enabled ? sprint(network?config.sprint.server:config.sprint.client,original,player.input.moving(),player.grounded,placedThisTick_) : original;
}
Vec Features::safeWalk(World& world, const Player& player, Vec motion, const Config& config) const {
    if(config.safety.mode!=SafeWalk::Safe || !player.grounded || player.flying || down(world,player,config,true) || !motion.finite()) return motion;


    const auto reduce=[](double value) {return std::abs(value)<=.05?0:value-std::copysign(.05,value);};
    const auto support=[&](double x,double z) {return Planner::supported(world,player.bounds.moved({x,0,z}));};
    int budget=512;
    while(motion.x!=0 && !support(motion.x,0) && budget-->0) motion.x=reduce(motion.x);
    while(motion.z!=0 && !support(0,motion.z) && budget-->0) motion.z=reduce(motion.z);
    while(motion.x!=0 && motion.z!=0 && !support(motion.x,motion.z) && budget-->0) {motion.x=reduce(motion.x);motion.z=reduce(motion.z);}
    if(budget<=0) {motion.x=0;motion.z=0;}
    return motion;
}
}
