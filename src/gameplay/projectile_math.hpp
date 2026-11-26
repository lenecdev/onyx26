#pragma once
#include <cmath>
#include <optional>
#include <array>
#include <vector>
#include <algorithm>
namespace onyx::gameplay::projectile {
using Vec = std::array<double,3>;
inline std::vector<Vec> aimPoints(Vec minimum,Vec maximum) {
    Vec center{},low{},high{};
    for(int i=0;i<3;++i) {
        center[i]=(minimum[i]+maximum[i])*.5;
        double inset=std::min(.01,(maximum[i]-minimum[i])*.1);
        low[i]=minimum[i]+inset;high[i]=maximum[i]-inset;
    }
    std::vector<Vec> points{center};

    for(int nonzero=1;nonzero<=3;++nonzero)
        for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z) {
            if((x!=0)+(y!=0)+(z!=0)!=nonzero)continue;
            points.push_back({x<0?low[0]:x>0?high[0]:center[0],y<0?low[1]:y>0?high[1]:center[1],z<0?low[2]:z>0?high[2]:center[2]});
        }
    return points;
}
struct MotionSample {
    int tick{-1}; Vec position{}, velocity{}, acceleration{};
    void observe(int now,Vec at,Vec fallback) {
        if(now==tick)return;
        Vec next=fallback; const int elapsed=now-tick;
        double distance=0;
        for(int i=0;i<3;++i)distance+=(at[i]-position[i])*(at[i]-position[i]);
        if(tick>=0 && elapsed>0 && elapsed<=4 && distance<16) {
            for(int i=0;i<3;++i)next[i]=(at[i]-position[i])/elapsed;
            for(int i:{0,2})acceleration[i]=std::clamp((next[i]-velocity[i])/elapsed,-.03,.03);
        } else { acceleration={}; if(tick>=0 && distance>=16)next={}; }

        if(std::hypot(next[0],next[2])<.01 || next[0]*velocity[0]+next[2]*velocity[2]<0)acceleration={};
        velocity=next;position=at;tick=now;
    }
};
struct Shot { double yaw{}, pitch{}, ticks{}; Vec velocity{}; };


inline std::optional<Shot> solve(Vec delta, Vec targetMotion, Vec inherited,
                                double speed, double gravity, double drag, bool before, bool fishing=false, const std::vector<Vec>* prediction=nullptr, bool highArc=false, double acceleration=0) {
    if (!(speed>0) || !(drag>0 && drag<=1)) return {};


    if(!std::isfinite(acceleration) || acceleration<0 || (acceleration>0 &&
        (!before || fishing || gravity!=0 || inherited!=Vec{})))return {};
    auto displacement=[&](double time,int axis) {
        if(!prediction || prediction->size()<2)return targetMotion[axis]*time;
        auto index=std::min(static_cast<size_t>(time),prediction->size()-2);
        double fraction=time-index;
        return (*prediction)[index][axis]+((*prediction)[index+1][axis]-(*prediction)[index][axis])*fraction;
    };
    auto requiredSpeed=[&](const Vec& v) {
        if(!fishing)return speed;
        double horizontal=std::hypot(v[0],v[2]);
        double tangent=horizontal>1e-9?v[1]/horizontal:1e9;
        if(std::abs(tangent)>5)return -1.0;
        return .6+.5*std::sqrt(1+tangent*tangent);
    };
    double coefficient=0, factor=1, fall=0, vertical=0;
    double previous=1e100;
    for(int tick=0;tick<120;++tick) {
        if(before) { factor=(factor+acceleration/speed)*drag; vertical=(vertical-gravity)*drag; }
        if(fishing)vertical-=gravity;
        for(int sub=1;sub<=8;++sub) {
            double f=sub/8.0, time=tick+f, k=coefficient+factor*f;
            Vec v{}; double length=0;
            for(int axis=0;axis<3;++axis) {
                v[axis]=(delta[axis]+displacement(time,axis)-(axis==1?fall+vertical*f:0))/k-inherited[axis];
                length+=v[axis]*v[axis];
            }
            double error=std::sqrt(length)-requiredSpeed(v);
            if(highArc ? (error>=0 && previous<0) : (error<=0 && previous>0)) {

                double lo=std::max(0.000001,f-0.125), hi=f;
                for(int n=0;n<30;++n) {
                    double m=(lo+hi)*.5, norm=0;
                    for(int axis=0;axis<3;++axis) { v[axis]=(delta[axis]+displacement(tick+m,axis)-(axis==1?fall+vertical*m:0))/(coefficient+factor*m)-inherited[axis]; norm+=v[axis]*v[axis]; }
                    if((std::sqrt(norm)>requiredSpeed(v)) != highArc)lo=m; else hi=m;
                }
                constexpr double degrees=57.29577951308232;
                return Shot{std::atan2(-v[0],v[2])*degrees,-std::atan2(v[1],std::hypot(v[0],v[2]))*degrees,tick+(lo+hi)*.5,v};
            }
            previous=error;
        }
        coefficient+=factor; fall+=vertical;
        if(!before) { factor*=drag; vertical=vertical*drag-(fishing?0:gravity); }
    }
    return {};
}
}
