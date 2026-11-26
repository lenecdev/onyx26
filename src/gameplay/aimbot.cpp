#include "aura.hpp"
#include "projectile_math.hpp"
#include "onyx/jni.hpp"
#include <numbers>

namespace onyx::gameplay {
bool Runtime::aimbotTick(Api& g, jobject hand) {
    const bool hadPreview=projectilePreviewValid;
    projectilePreviewValid=false; projectileHasTarget=false;
    const auto settings=host.aimbot?host.aimbot():AimbotSnapshot{};
    const bool holding=settings.enabled && settings.aim && g.call<bool>("useDown");
    if(!holding)projectileLockedTarget=projectileLockItem=-1;
    if(!settings.enabled || (!settings.aim && !settings.straight) || scaffold.config.enabled || bedbreaker.owns() || deposit.owns()
       || g.call<bool>("screenOpen") || g.call<bool>("spectator",owner.value))return false;
    auto profile=static_cast<jdoubleArray>(g.call("projectileProfile",owner.value,hand));
    if(!profile) {projectileLockedTarget=projectileLockItem=-1;return false;}
    double p[9];
    if(g.env->GetArrayLength(profile)!=9)return false;
    g.env->GetDoubleArrayRegion(profile,0,9,p); check(g.env);
    const int item=static_cast<int>(p[0]);
    if(item<0 || item>12 || !(p[1]>0) || !(settings.items & (1<<item)))return false;
    const bool lockTarget=holding && (item==0 || item==1 || item==12 || (item>=7 && item<=10));
    if(!lockTarget || projectileLockItem!=item)projectileLockedTarget=-1;
    projectileLockItem=lockTarget?item:-1;
    auto vector=[&](jobject v) -> projectile::Vec { return {g.call<double>("vx",v),g.call<double>("vy",v),g.call<double>("vz",v)}; };
    auto eye=vector(g.call("eyes",owner.value)); if(item!=11)eye[1]-=.1;
    auto inherited=p[6]!=0?vector(g.call("projectileMotion",owner.value)):projectile::Vec{};
    if(p[6]!=0 && projectileHasSentPosition) {
        auto position=vector(g.call("position",owner.value));
        for(int axis=0;axis<3;++axis)inherited[axis]=position[axis]-projectileSentPosition[axis];
        if(g.call<bool>("ground",owner.value))inherited[1]=0;
    }
    const double cameraYaw=g.call<float>("yaw",owner.value), cameraPitch=g.call<float>("pitch",owner.value);
    auto solve=[&](projectile::Vec point, projectile::Vec motion, const std::vector<projectile::Vec>* prediction=nullptr, bool highArc=false) -> std::optional<projectile::Shot> {
        for(int i=0;i<3;++i)point[i]-=eye[i];
        auto shot=projectile::solve(point,motion,inherited,p[1],p[2],p[3],p[4]==1 || item==12,item==11,prediction,highArc,p[8]);
        if(item==11 && shot) {

            for(int n=0;n<3 && shot;++n) {
                auto shifted=point;
                double horizontal=std::hypot(shot->velocity[0],shot->velocity[2]);
                if(horizontal<1e-9)return {};
                shifted[0]-=shot->velocity[0]/horizontal*.3;
                shifted[2]-=shot->velocity[2]/horizontal*.3;
                shot=projectile::solve(shifted,motion,inherited,p[1],p[2],p[3],false,true,prediction);
            }
        }
        if(!shot)return {};
        auto v=shot->velocity;
        for(int i=0;i<3;++i)v[i]+=inherited[i];
        if(!g.call<bool>("projectileClear",owner.value,g.call("vec",v[0],v[1],v[2]),shot->ticks,p[2],p[3],item==11?5:static_cast<int>(p[4]),p[8]))return {};
        if(p[5]!=0) {

            const double radians=std::numbers::pi/180;
            double lo=-90,hi=90;
            for(int n=0;n<40;++n) {
                double mid=(lo+hi)*.5;
                double elevation=std::atan2(std::sin((mid+p[5])*radians),std::cos(mid*radians))/radians;
                if(elevation < shot->pitch)lo=mid;else hi=mid;
            }
            shot->pitch=(lo+hi)*.5;
        }
        return shot;
    };
    std::optional<projectile::Shot> best;
    int chosenTarget=-1;
    double bestAngle=std::numeric_limits<double>::infinity();
    if(settings.aim && item!=2) {
        friends.load(g,host);
        auto iterator=g.call("iterator",g.call("entities"));
        while(g.call<bool>("hasNext",iterator)) {
            LocalFrame frame(g.env,64); if(!frame) { check(g.env); return false; }
            auto e=g.call("next",iterator);
            if(lockTarget && projectileLockedTarget>=0 && g.call<int>("id",e)!=projectileLockedTarget)continue;
            if(g.same(e,owner) || !g.call<bool>("living",e) || !g.call<bool>("alive",e) || g.call<bool>("spectator",e)
               || g.call<bool>("armorStand",e) || !g.call<bool>("attackable",e))continue;
            if(g.call<bool>("isPlayer",e)) {
                if(!settings.players || friends.contains(g,g.call("name",e)) || teammate(g,e))continue;
            } else if(g.call<bool>("animal",e)) { if(!settings.animals)continue; }
            else if(!settings.mobs || !g.call<bool>("mob",e))continue;
            auto bounds=g.call("box",e);
            auto point=vector(g.call("center",bounds));
            projectile::Vec minimum{g.call<double>("minX",bounds),g.call<double>("minY",bounds),g.call<double>("minZ",bounds)};
            projectile::Vec maximum{g.call<double>("maxX",bounds),g.call<double>("maxY",bounds),g.call<double>("maxZ",bounds)};


            double dx=point[0]-eye[0],dy=point[1]-(eye[1]+(item!=11?.1:0)),dz=point[2]-eye[2];
            if(dx*dx+dy*dy+dz*dz>settings.range*settings.range)continue;
            double yaw=std::atan2(-dx,dz)*180/std::numbers::pi;
            double pitch=-std::atan2(dy,std::hypot(dx,dz))*180/std::numbers::pi;
            double angle=std::hypot(math::wrap(yaw-cameraYaw),pitch-cameraPitch);
            double radius=std::sqrt((maximum[0]-minimum[0])*(maximum[0]-minimum[0])+(maximum[1]-minimum[1])*(maximum[1]-minimum[1])+(maximum[2]-minimum[2])*(maximum[2]-minimum[2]))*.5;
            double angularRadius=std::atan2(radius,std::sqrt(dx*dx+dy*dy+dz*dz))*180/std::numbers::pi;
            if(angle-angularRadius>settings.fov*.5 || angle>=bestAngle)continue;
            bestAngle=angle;
            best.reset();chosenTarget=-1;


            std::vector<projectile::Vec> predicted;
            if(settings.extrapolation) {
                const int now=g.call<int>("tickCount",owner.value);
                if(projectileTargets.size()>512)projectileTargets.clear();
                auto& sample=projectileTargets[g.call<int>("id",e)];
                auto position=vector(g.call("position",e));
                sample.observe(now,position,vector(g.call("projectileObservedMotion",e)));
                auto v=sample.velocity;auto a=sample.acceleration;
                auto data=static_cast<jdoubleArray>(g.call("projectilePrediction",e,v[0],v[1],v[2],a[0],a[2],120));
                if(data && g.env->GetArrayLength(data)==363) {
                    double values[363];g.env->GetDoubleArrayRegion(data,0,363,values);check(g.env);
                    predicted.resize(121);
                    for(int i=0;i<=120;++i)predicted[i]={values[i*3],values[i*3+1],values[i*3+2]};
                }
            }


            for(const auto& candidate:projectile::aimPoints(minimum,maximum)) {
                auto shot=solve(candidate,{},predicted.empty()?nullptr:&predicted);
                if(shot) {best=shot;chosenTarget=g.call<int>("id",e);break;}
            }
        }
    }
    if(lockTarget && chosenTarget>=0)projectileLockedTarget=chosenTarget;
    if(!best && settings.straight && item==2) {
        auto candidates=static_cast<jdoubleArray>(g.call("projectilePearlTop",owner.value,settings.range));
        if(candidates) {
            const auto count=g.env->GetArrayLength(candidates);
            std::vector<double> points(count);
            g.env->GetDoubleArrayRegion(candidates,0,count,points.data());check(g.env);
            for(bool highArc : {false,true}) for(int i=0;!best && i+2<count;i+=3) {
                auto shot=solve({points[i],points[i+1],points[i+2]},{},nullptr,highArc);
                if(!shot)continue;


                double vy=shot->velocity[1]+inherited[1];
                for(int tick=0;tick<int(std::ceil(shot->ticks));++tick)vy=(vy-p[2])*p[3];
                if(vy>=0)continue;
                best=shot;break;
            }
        }
    }
    if(!best && settings.straight)best=solve(vector(g.call("projectilePoint",owner.value,settings.range)),{});
    if(!best)return false;
    const int tick=g.call<int>("tickCount",owner.value);
    auto stack=g.call("projectileStackUsed",owner.value,hand);
    if(!hadPreview || item!=projectileItem || !g.same(stack,projectileStack) || tick<projectileSampleTick || tick>projectileSampleTick+1) {
        projectilePreviousYaw=best->yaw; projectilePreviousPitch=best->pitch; projectilePreviousInherited=inherited;
        projectilePreviousSpeed=p[1]; projectilePreviousFlightTicks=best->ticks;
    } else if(tick!=projectileSampleTick) {
        projectilePreviousYaw=projectileSampleYaw; projectilePreviousPitch=projectileSamplePitch; projectilePreviousInherited=projectileInherited;
        projectilePreviousSpeed=projectileSpeed; projectilePreviousFlightTicks=projectileFlightTicks;
    }
    projectileSampleTick=tick;projectileSampleYaw=best->yaw;projectileSamplePitch=best->pitch;
    projectileStack.reset(g.env,stack);projectileItem=item;projectileInherited=inherited;
    projectileSpeed=p[1];projectileFlightTicks=best->ticks;projectileTargetId=chosenTarget;
    projectilePreviewValid=true;projectileHasTarget=chosenTarget>=0;


    if(p[7]==0)return false;




    watchdogRelease(g,true);
    target.reset(g.env); targetAge=0; nextAttackAt=manualUntil=0; manualBlocking=false;
    block.enforced.reset(g.env); block.visual=false; block.intent=0;
    rotation.reset();
    rotation.active=true; rotation.yaw=static_cast<float>(best->yaw); rotation.pitch=static_cast<float>(best->pitch);
    projectileActive=true;
    return true;
}
std::optional<scaffold::Aim> Runtime::projectilePreview(Api& g,jobject entity,jobject stack,float partial) {
    if(!projectilePreviewValid || !scaffoldLocal(g,entity) || !g.same(stack,projectileStack))return {};
    const auto settings=host.aimbot?host.aimbot():AimbotSnapshot{};
    if(!settings.enabled || (!settings.aim && !settings.straight) || projectileItem<0 || !(settings.items&(1<<projectileItem)))return {};
    if(scaffold.config.enabled || bedbreaker.owns() || deposit.owns())return {};


    partial=std::clamp(partial,0.f,1.f);
    return scaffold::Aim{projectilePreviousYaw+math::wrap(projectileSampleYaw-projectilePreviousYaw)*partial,
                         projectilePreviousPitch+(projectileSamplePitch-projectilePreviousPitch)*partial};
}
}
