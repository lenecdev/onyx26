#include "gameplay/projectile_math.hpp"
#include <cassert>
#include <iostream>
using namespace onyx::gameplay::projectile;
void verify(Vec delta, Vec target, Vec inherited, double speed, double gravity, double drag, bool before, bool fishing=false, const std::vector<Vec>* prediction=nullptr, double acceleration=0) {
    auto shot=solve(delta,target,inherited,speed,gravity,drag,before,fishing,prediction,false,acceleration);
    if(!shot)std::cerr << "No solution: speed=" << speed << " delta=" << delta[0] << "," << delta[1] << "," << delta[2] << " fishing=" << fishing << "\n";
    assert(shot);
    Vec pos{},v=shot->velocity;
    for(int i=0;i<3;++i)v[i]+=inherited[i];
    for(int tick=0;tick<std::ceil(shot->ticks);++tick) {
        if(before) {
            const double length=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
            const double boost=acceleration>0 ? 1+acceleration/length : 1;
            for(double& a:v)a*=boost;
            v[1]-=gravity;for(double& a:v)a*=drag;
        }
        if(fishing)v[1]-=gravity;
        double fraction=std::min(1.0,shot->ticks-tick);
        for(int i=0;i<3;++i)pos[i]+=v[i]*fraction;
        if(!before) { for(double& a:v)a*=drag; if(!fishing)v[1]-=gravity; }
    }
    for(int i=0;i<3;++i) {
        double offset=target[i]*shot->ticks;
        if(prediction) {
            size_t index=std::min(static_cast<size_t>(shot->ticks),prediction->size()-2);
            offset=(*prediction)[index][i]+((*prediction)[index+1][i]-(*prediction)[index][i])*(shot->ticks-index);
        }
        assert(std::abs(pos[i]-delta[i]-offset)<1e-6);
    }
    double actual=std::sqrt(shot->velocity[0]*shot->velocity[0]+shot->velocity[1]*shot->velocity[1]+shot->velocity[2]*shot->velocity[2]);
    if(fishing) {
        double t=shot->velocity[1]/std::hypot(shot->velocity[0],shot->velocity[2]);
        assert(std::abs(t)<=5); speed=.6+.5*std::sqrt(1+t*t);
    }
    assert(std::abs(actual-speed)<1e-6);
}
int main() {
    verify({0,0,30},{},{},1.5,.03,.99F,true);
    verify({20,5,35},{.12,0,-.04},{.2,0,.1},3,.05,.99F,false);
    verify({5,-2,20},{},{},2.5,.05,.99F,false);
    verify({2,-1,3},{},{},.5,.05,.99F,true);
    verify({3,0,3},{},{},.7,.07,.99F,true);
    verify({0,0,60},{},{},1.6,0,1,false);
    verify({10,3,30},{.1,0,0},{},1.5,0,1,true);
    verify({0,0,6},{},{},1.1,.03,.92,false,true);
    verify({0,0,40},{},{},1,0,.95F,true,false,nullptr,.1);
    verify({8,4,35},{.2,0,-.1},{},1,0,.95F,true,false,nullptr,.1);
    auto fireball=solve({0,0,40},{},{},1,0,.95F,true,false,nullptr,false,.1);
    auto unaccelerated=solve({0,0,40},{},{},1,0,.95F,true);
    assert(fireball && !unaccelerated);
    assert(!solve({0,0,10},{},{.1,0,0},1,0,.95F,true,false,nullptr,false,.1));
    assert(!solve({0,1000,1000},{},{},.5,.05,.99F,true));
    assert(!solve({0,0,10},{},{},0,.05,.99F,true));


    for(Vec inherited : {Vec{.3,0,0},Vec{-.3,.42,.1},Vec{0,-.5,.3},Vec{0,0,0}})
        verify({0,0,25},{.15,0,0},inherited,1.5,.03,.99F,true);
    auto points=aimPoints({-.3,0,-.3},{.3,2,.3});
    assert(points.size()==27 && points.front()[1]==1);
    assert(std::any_of(points.begin(),points.end(),[](Vec p){return p[1]>1.9;}));
    assert(std::all_of(points.begin(),points.end(),[](Vec p){return p[0]>-.3 && p[0]<.3 && p[1]>0 && p[1]<2;}));
    MotionSample sample;
    sample.observe(1,{0,0,0},{.2,0,0});
    sample.observe(2,{.3,0,0},{});
    assert(std::abs(sample.velocity[0]-.3)<1e-9 && sample.acceleration[0]==.03);
    sample.observe(2,{.9,0,0},{});assert(std::abs(sample.velocity[0]-.3)<1e-9);
    sample.observe(3,{.3,0,0},{});assert(sample.velocity[0]==0 && sample.acceleration[0]==0);
    sample.observe(4,{100,0,0},{5,0,0});assert(sample.velocity[0]==0 && sample.acceleration[0]==0);
    sample.observe(5,{99.8,0,0},{});assert(sample.velocity[0]<0);
    std::vector<Vec> prediction(121);


    double x=0,y=0,vx=.15,vy=.42;
    for(int tick=1;tick<=120;++tick) {
        vx=std::min(.3,vx+.025);x=std::min(4.0,x+vx);
        y=std::max(0.0,y+vy);vy=y>0?(vy-.08)*.98:0;
        prediction[tick]={x,y,0};
    }
    verify({0,0,25},{},{},3,.05,.99F,false,false,&prediction);
    verify({0,0,30},{},{},1.5,.03,.99F,true,false,&prediction);
    std::cout << "Projectile solver tests passed\n";
}
