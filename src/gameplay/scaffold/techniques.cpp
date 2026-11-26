#include "techniques.hpp"

namespace onyx::gameplay::scaffold {
namespace {
constexpr std::array<double,121> raycastYawOffsets=[] {
    std::array<double,121> result{};
    for(int degrees=3,index=1;degrees<=180;degrees+=3) {
        result[index++]=degrees;
        result[index++]=-degrees;
    }
    return result;
}();
constexpr std::array<double,19> raycastPitches{
    50,52,54,56,58,60,62,64,66,68,70,72,74,76,78,80,82,84,86
};
bool air(World& world, Vec position) {
    const auto p=Pos::containing(position);
    return p && world.block(p->offset(0,-1,0)).air;
}
}
std::optional<Placement> Techniques::target(World& world, const Player& player, const Stack& stack, const Config& config, PlanRequest request) {
    if(config.technique==Technique::Normal) {
        request.aim=config.normal.aim; request.requiresSight=config.normal.requiresSight;
        return Planner::find(world,player,stack,request);
    }
    request.aim=FaceAim::Center;
    request.line.reset();
    if(config.technique==Technique::HypixelSprint) {
        if(!Pos::containing(request.base.origin()) || !world.block(request.base).replaceable)return {};
        std::optional<Placement> best;double nearest=std::numeric_limits<double>::infinity();
        for(int x=-3;x<=3;++x)for(int y=-2;y<=0;++y)for(int z=-3;z<=3;++z) {
            const Pos pos=request.base.offset(x,y,z);const Block support=world.block(pos);
            if(!support.loaded || support.replaceable)continue;
            const int dx=-x,dy=-y,dz=-z;
            Face side;
            if(std::abs(dx)>=std::abs(dy) && std::abs(dx)>=std::abs(dz))side=dx>0?Face::East:Face::West;
            else if(std::abs(dy)>=std::abs(dx) && std::abs(dy)>=std::abs(dz))side=dy>0?Face::Up:Face::Down;
            else side=dz>0?Face::South:Face::North;
            if(side==Face::Down)continue;
            const Pos destination=adjacent(pos,side);
            const auto destinationBlock=world.block(destination);
            if(!destinationBlock.loaded || !destinationBlock.replaceable)continue;
            const double distance=(pos.center()-player.position).lengthSquared();
            if(distance>=nearest)continue;
            for(const Box& shape:support.collision) {
                if(!shape.valid())continue;
                const Vec point=Planner::facePoint(shape,side,pos,player,request);
                if((point-player.eyes).lengthSquared()>player.reach*player.reach)continue;
                if(!world.canPlace(stack,{pos,side,point},destination))continue;
                best=Placement{pos,destination,side,point,shape.face(side).min.y+pos.y,Aim::toward(player.eyes,point,player.server)};
                nearest=distance;break;
            }
        }
        return best;
    }
    if(config.technique!=Technique::Expand) return Planner::find(world,player,stack,request);
    const Pos base=request.base;
    request.exactPosition=true;request.facingAway=true;
    const Vec direction=Aim{player.camera.yaw,0}.direction();
    std::optional<Pos> previous;
    for(int i=0;i<=std::clamp(config.expandLength,1,10);++i) {
        request.base=base.offset(int(direction.x*i),0,int(direction.z*i));
        if(previous && *previous==request.base) continue;
        previous=request.base;
        if(auto target=Planner::find(world,player,stack,request)) return target;
    }
    return {};
}
std::optional<Aim> Techniques::rotation(World& world, const Player& player, const Config& config, const std::optional<Placement>& target) {
    if(config.technique==Technique::Normal) return target?std::optional<Aim>{target->aim}:std::nullopt;
    if(config.technique==Technique::Expand) return target?std::optional<Aim>{Aim::toward(player.eyes,target->destination.center(),player.server)}:std::nullopt;
    if(config.technique==Technique::HypixelSprint) return {};
    if(!player.input.moving()) {
        if(!target) return {};
        return Aim{std::floor(target->aim.yaw/90)*90+45,75};
    }
    const double yaw=roundEven((player.input.movementYaw(player.camera.yaw)+180)/45)*45;
    const bool straight=std::fmod(yaw,90)==0;
    if(config.technique==Technique::Breezily) return Aim{yaw,straight?80:75.6};
    if(!straight) return Aim{yaw,75.6};
    if(player.grounded) {
        const double radians=yaw*pi/180;
        godRight_=std::floor(player.position.x+std::cos(radians)*.5)!=std::floor(player.position.x)
            || std::floor(player.position.z+std::sin(radians)*.5)!=std::floor(player.position.z);


        const double cardinal=std::floor(yaw/90+.5)*90;
        if(air(world,player.position) && air(world,player.position+Aim{cardinal,0}.direction()*.6)) godRight_=!godRight_;
    }
    return Aim{yaw+(godRight_?45:-45),75.7};
}
Input Techniques::breezily(World& world, const Player& player, Input input, std::uint64_t tick, const Config& config, Random& random) {
    if(!input.forward || input.sneak || config.technique!=Technique::Breezily) return input;
    if(air(world,player.position)) lastAirTick_=tick;
    else if(!lastAirTick_ || tick<*lastAirTick_ || tick-*lastAirTick_>10) return input;
    const double x=player.position.x-std::floor(player.position.x), z=player.position.z-std::floor(player.position.z);
    const int quadrant=(int(std::floor(wrap(player.camera.yaw)/90+.5))%4+4)%4;
    const double coordinate=quadrant==0 || quadrant==2?x:z;
    const int sign=quadrant==0 || quadrant==1?1:-1;
    int sideways=0;
    if(coordinate>1-edgeDistance_) sideways=sign;
    if(coordinate<edgeDistance_) sideways=-sign;
    if(sideways!=0 && sideways!=breezilySide_) {
        breezilySide_=sideways;
        edgeDistance_=std::clamp(config.breezilyDistance.sample(random.unitDouble()),.25,.5);
    }
    input.left=breezilySide_==-1;input.right=breezilySide_==1;
    return input;
}
bool Techniques::jumpReachesTwoBlocks(double power) {
    if(!std::isfinite(power) || power<=0) return false;
    double height=0;
    for(int ticks=0;ticks<256 && power>0;++ticks) {
        height+=power;
        if(height>=2) return true;
        power=(power-.08)*.98;
    }
    return false;
}
LedgeAction Techniques::godLedge(const Config& config, bool clipped, bool ready, int blocks, double jumpPower, Random& random) {
    if(config.technique!=Technique::GodBridge || !clipped || ready) return {};
    unsigned allowed=config.godBridge.modes&15u;
    if(blocks<config.godBridge.forceSneakBelow) allowed=LedgeMode::Sneak;
    else if(jumpReachesTwoBlocks(jumpPower)) allowed&=~unsigned(LedgeMode::Jump);
    if(!allowed) allowed=LedgeMode::Sneak;
    std::array<unsigned,4> candidates{};int count=0;
    for(unsigned mode:{unsigned(LedgeMode::Jump),unsigned(LedgeMode::Sneak),unsigned(LedgeMode::StopInput),unsigned(LedgeMode::Backwards)})
        if(allowed&mode) candidates[count++]=mode;
    const unsigned choice=candidates[std::min(count-1,int(random.unitDouble()*count))];
    return {choice==LedgeMode::Jump,choice==LedgeMode::Sneak?std::clamp(config.godBridge.sneak.sample(random.unitDouble()),1,10):0,
            choice==LedgeMode::StopInput,choice==LedgeMode::Backwards};
}
SearchResult searchHypixel(World& world, const Player& player, const Placement& target, double jitter) {
    SearchResult result;
    if(!player.eyes.finite() || !std::isfinite(player.reach) || player.reach<=0 || player.reach>64) return result;
    jitter=std::isfinite(jitter)?std::clamp(jitter,0.,1.):0.;




    const double movementYaw=player.input.movementYaw(player.camera.yaw);
    const double base=movementYaw+jitter;
    double fallbackDistance{};
    std::optional<Aim> fallback;
    for(double offset:raycastYawOffsets) for(double pitch:raycastPitches) {
        const Aim aim{base+offset,pitch};
        ++result.traced;
        const auto hit=world.trace(player.eyes,aim,std::min(player.reach,4.5));
        if(!hit || !hit->blockHit || hit->block!=target.support || hit->face!=target.face) continue;
        const double distance=std::abs(wrap(aim.yaw-movementYaw+180));
        if(distance>fallbackDistance) {fallbackDistance=distance;fallback=aim;}
        if(distance>135) continue;
        result.aim=aim;
        return result;
    }
    result.exhausted=true;
    if(fallbackDistance!=0) result.aim=fallback;
    return result;
}
void HypixelState::begin(const Player& player) {
    if(!started_) sent_={player.camera.yaw,83};
    if(ticksSincePlacement_>0) --ticksSincePlacement_;
    stepped_=false;
}
void HypixelState::finish(const Player& player) {

    snap_=0;
    const double resetYaw=player.input.movementYaw(player.camera.yaw)+45;
    const int resetTick=10-(std::abs(wrap(resetYaw-sent_.yaw))>60?2:1);
    if(started_ && ticksSincePlacement_==resetTick && !player.input.jump) {
        snap_=std::abs(wrap(resetYaw-sent_.yaw));sent_.yaw=resetYaw;
    }
    if(player.grounded && player.input.jump) {
        const double forward=player.input.movementYaw(player.camera.yaw);
        snap_=std::max(snap_,std::abs(wrap(forward-sent_.yaw)));
        sent_.yaw=forward;onTarget_=false;
    }
    started_=true;
}
Aim HypixelState::step(Aim wanted, double unit, const Config::HypixelSprintGroup& config) {
    if(stepped_) return sent_;
    stepped_=true;





    unit=std::isfinite(unit)?std::clamp(unit,0.,1.):0.;
    const double speed=std::clamp(config.rotationSpeed,.5,10.);
    const double limit=speed*20-unit;
    sent_.pitch+=std::clamp(wrap(wanted.pitch-sent_.pitch),-limit,limit);
    sent_.yaw=wanted.yaw;
    onTarget_=true;
    return sent_;
}
}
