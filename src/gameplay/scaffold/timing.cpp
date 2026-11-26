#include "timing.hpp"
#include <numeric>

namespace onyx::gameplay::scaffold {
namespace {
double sigmoid(double difference,double steepness,double midpoint) {
    return 1/(1+std::exp(std::clamp(-steepness*(difference/120-midpoint),-700.,700.)));
}
double quantize(double previous,double next,double grid) {
    return std::isfinite(grid) && grid>1e-9 ? previous+roundEven((next-previous)/grid)*grid : next;
}
}
Aim RotationController::approach(Aim target,const Config::Rotations& c,Random& random,bool estimate) {
    const double dy=wrap(target.yaw-current_.yaw), dp=target.pitch-current_.pitch;
    const double distance=std::hypot(dy,dp);
    if(distance<1e-12) {velocity_={};return target;}
    const auto sample=[&](Range<double> r){return estimate?std::min(r.min,r.max):r.sample(random.unitDouble());};
    double sy=0,sp=0;
    if(c.smooth==Smooth::Acceleration) {
        const double decel=c.sigmoidDeceleration?sigmoid(distance,c.decelerationSteepness,c.decelerationMidpoint):1;
        const auto axis=[&](double diff,double previous,Range<double> acceleration,double relative,double constant) {
            const double change=std::clamp(wrap(diff-previous),-std::max(0.,sample(acceleration)),std::max(0.,sample(acceleration)))*decel;
            double error=0;
            if(!estimate) {
                if(c.accelerationError) error+=change*(random.unitDouble()*2-1)*relative;
                if(c.constantError) error+=(random.unitDouble()*2-1)*constant;
            }



            return std::clamp(previous+change+error,-std::abs(diff),std::abs(diff));
        };
        sy=axis(dy,velocity_.yaw,c.yawAcceleration,c.yawAccelerationError,c.yawConstantError);
        sp=axis(dp,velocity_.pitch,c.pitchAcceleration,c.pitchAccelerationError,c.pitchConstantError);
    } else {
        const double factor=c.smooth==Smooth::Sigmoid?sigmoid(distance,c.sigmoidSteepness,c.sigmoidMidpoint):1;
        const double yaw=std::max(0.,sample(c.smooth==Smooth::Linear?c.linearYaw:c.sigmoidYaw))*factor;
        const double pitch=std::max(0.,sample(c.smooth==Smooth::Linear?c.linearPitch:c.sigmoidPitch))*factor;


        sy=std::clamp(dy,-yaw*std::abs(dy)/distance,yaw*std::abs(dy)/distance);
        sp=std::clamp(dp,-pitch*std::abs(dp)/distance,pitch*std::abs(dp)/distance);
    }
    velocity_={sy,sp};
    return {current_.yaw+sy,std::clamp(current_.pitch+sp,-90.,90.)};
}
std::optional<Aim> RotationController::update(std::optional<Aim> target,Aim camera,const Config::Rotations& c,double grid,Random& random) {
    if(target && (!std::isfinite(target->yaw) || !std::isfinite(target->pitch))) target.reset();
    if(!active_) current_=camera;
    if(target) {resetAge_=0;active_=true;}
    else {
        if(!active_)return {};
        if(resetAge_<std::clamp(c.resetTicks,1,30)) {++resetAge_;return current_;}
        if(current_.distance(camera)<=c.resetThreshold) {reset(camera);return {};}
        target=camera;
    }
    const Aim next=approach(*target,c,random);
    current_={quantize(current_.yaw,next.yaw,grid),std::clamp(quantize(current_.pitch,next.pitch,grid),-90.,90.)};
    return current_;
}
int RotationController::ticksTo(Aim target,const Config::Rotations& c,Random random) const {
    auto copy=*this;
    for(int ticks=0;ticks<80;++ticks) {
        const Aim next=copy.approach(target,c,random,true);
        if(next.distance(target)<=1e-4)return ticks;
        if(next.distance(copy.current_)<1e-12)return 80;
        copy.current_=next;
    }
    return 80;
}
void TowerTimer::tick(const Config::TowerGroup& config,bool grounded,bool jump,double motionY) {
    if(config.mode==Tower::Off || !std::isfinite(motionY)) {reset();return;}
    const int budget=std::clamp(config.timerTicks,2,15);
    if(jump) {



        if(!grounded && motionY<-.1 && owed_<budget) {++owed_;factor_=2;}
        else factor_=1;
    }


    else if(owed_>0) {--owed_;factor_=.5;}
    else factor_=1;
}
void ClickSchedule::fill(const Config::Attempts& config,Random& random) {
    cycle_.fill(0);index_=0;
    const int clicks=std::clamp(config.cps.sample(random.unitDouble()),1,100);
    const auto index=[&](int size){return std::min(size-1,int(random.unitDouble()*size));};
    const auto stabilized=[&] {
        const int interval=20/clicks;int remainder=20%clicks,position=0;
        for(int i=0;i<clicks;++i) {++cycle_[position%20];position+=std::max(interval,1);if(remainder>0){++position;--remainder;}}
    };
    switch(config.pattern) {
        case ClickPattern::Stabilized: stabilized();break;
        case ClickPattern::Efficient:
            if(clicks<10)stabilized();else for(int i=0;i<clicks;++i)++cycle_[i*2%20];
            break;
        case ClickPattern::Spamming: for(int i=0;i<clicks;++i)++cycle_[index(20)];break;
        case ClickPattern::DoubleClick: for(int i=0;i<clicks;++i)cycle_[index(20)]+=2;break;
        case ClickPattern::Drag: {
            const int travel=17+index(2);
            for(int i=0;i<clicks;++i)++*std::min_element(cycle_.begin(),cycle_.begin()+travel);
            break;
        }
        case ClickPattern::Butterfly: {
            int count=0;
            while(count<clicks) {
                std::array<int,20> empty{};int n=0;
                for(int i=0;i<20;++i)if(cycle_[i]==0)empty[n++]=i;
                if(n) {const int amount=1+index(2);cycle_[empty[index(n)]]=amount;count+=amount;}
                else {++cycle_[index(20)];++count;}
            }
            break;
        }
        case ClickPattern::NormalDistribution: {



            double time=0;
            for(int attempts=0;attempts<400;++attempts) {
                const bool slow=random.unitDouble()>=10./110;
                const double gaussian=std::sqrt(-2*std::log(std::max(random.unitDouble(),1e-15)))*std::cos(2*pi*random.unitDouble());
                time+=std::max(.05,(slow?179.5242718446602+20.416937885616676*gaussian:87.88+13.420088130563776*gaussian)*.02);
                if(time>=20)break;
                ++cycle_[static_cast<size_t>(time)];
            }
            break;
        }
    }
}
int ClickSchedule::tick(const Config::Attempts& config,Random& random) {
    if(!config.enabled) {reset();return 0;}
    if(index_>=cycle_.size())fill(config,random);
    sinceClick_=std::min(20,sinceClick_+1);
    const int scheduled=cycle_[index_++];
    return sinceClick_>=20?std::max(1,scheduled):scheduled;
}
}
