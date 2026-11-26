#pragma once
#include "imgui.h"
#include "onyx/api.h"
#include "modules/trajectory.hpp"
#include "boxes/projection.hpp"
#include <vector>

namespace onyx {


inline void trajectory_glow(ImDrawList* draw, const std::vector<ImVec2>& curve,
                            unsigned rgb, float fade, float width, double time, bool animate = true) {
    if (curve.size()<2) return;
    std::vector<float> distance(curve.size(),0);
    for(size_t i=1;i<curve.size();++i)
        distance[i]=distance[i-1]+std::hypot(curve[i].x-curve[i-1].x,curve[i].y-curve[i-1].y);
    const float length=distance.back();
    if(length<.001f) return;


    const int count=std::clamp(int(std::ceil(std::min(length,4096.f)/2))+1,2,2049);
    std::vector<ImVec2> points(count);
    size_t segment=1;
    for(int i=0;i<count;++i) {
        const float d=length*float(i)/(count-1);
        while(segment+1<curve.size() && distance[segment]<d) ++segment;
        const float span=distance[segment]-distance[segment-1];
        const float t=span>.00001f?std::clamp((d-distance[segment-1])/span,0.f,1.f):0;
        points[i]={curve[segment-1].x+(curve[segment].x-curve[segment-1].x)*t,
                   curve[segment-1].y+(curve[segment].y-curve[segment-1].y)*t};
    }
    constexpr float offsets[]={-1,-.7f,-.4f,-.16f,0,.16f,.4f,.7f,1};
    constexpr float opacity[]={0,.025f,.13f,.65f,.98f,.65f,.13f,.025f,0};
    constexpr int lanes=9;
    const float head=float(std::fmod(time/4.95,1.0))*1.3f-.1f;
    const ImVec2 uv=ImGui::GetFontTexUvWhitePixel();
    draw->PrimReserve((count-1)*(lanes-1)*6,count*lanes);
    const unsigned base=draw->_VtxCurrentIdx;
    for(int i=0;i<count;++i) {
        const auto a=points[i?i-1:i],b=points[std::min(i+1,count-1)];
        const float dx=b.x-a.x,dy=b.y-a.y,n=std::max(.0001f,std::hypot(dx,dy));
        const float u=float(i)/(count-1),delta=u-head;

        const float pulse=animate ? std::exp(-delta*delta/(delta>0?.000066667f:.000888889f)) : 0.f;


        const float radius=width*(5.5f+pulse*4.f);
        for(int j=0;j<lanes;++j) {
            const float core=1-std::abs(offsets[j]);
            const float white=std::clamp((core>.8f?.28f:0.f)+pulse*.65f*core,0.f,.9f);
            auto channel=[&](int shift) { const int c=(rgb>>shift)&255; return int(c+(255-c)*white); };
            const float alpha=std::clamp(fade*opacity[j]*(.8f+pulse*.65f),0.f,1.f);
            draw->PrimWriteVtx({points[i].x-dy/n*offsets[j]*radius,points[i].y+dx/n*offsets[j]*radius},
                              uv,IM_COL32(channel(16),channel(8),channel(0),int(alpha*255)));
        }
    }
    for(int i=0;i<count-1;++i) for(int j=0;j<lanes-1;++j) {
        const unsigned a=base+i*lanes+j,b=a+lanes;
        draw->PrimWriteIdx(ImDrawIdx(a));draw->PrimWriteIdx(ImDrawIdx(b));draw->PrimWriteIdx(ImDrawIdx(a+1));
        draw->PrimWriteIdx(ImDrawIdx(a+1));draw->PrimWriteIdx(ImDrawIdx(b));draw->PrimWriteIdx(ImDrawIdx(b+1));
    }


    auto cap=[&](bool end) {
        const auto center=end?points.back():points.front();
        const auto neighbour=end?points[count-2]:points[1];
        const float dx=center.x-neighbour.x,dy=center.y-neighbour.y;
        const float n=std::hypot(dx,dy);
        if(n<.0001f)return;
        const float delta=(end?1.f:0.f)-head;
        const float pulse=animate ? std::exp(-delta*delta/(delta>0?.000066667f:.000888889f)) : 0.f;
        const float radius=width*(5.5f+pulse*4.f);
        constexpr int steps=24,rings=5;
        draw->PrimReserve((rings-1)*steps*6,rings*(steps+1));
        const unsigned start=draw->_VtxCurrentIdx;
        for(int ring=0;ring<rings;++ring) {
            const float radial=offsets[4+ring],core=1-radial;
            const float white=std::clamp((core>.8f?.28f:0.f)+pulse*.65f*core,0.f,.9f);
            auto channel=[&](int shift) {const int c=(rgb>>shift)&255;return int(c+(255-c)*white);};
            const auto col=IM_COL32(channel(16),channel(8),channel(0),
                int(std::clamp(fade*opacity[4+ring]*(.8f+pulse*.65f),0.f,1.f)*255));
            for(int j=0;j<=steps;++j) {
                const float angle=-1.5707963268f+3.1415926536f*j/steps;
                const float forward=std::cos(angle)*radius*radial,side=std::sin(angle)*radius*radial;
                draw->PrimWriteVtx({center.x+(dx*forward-dy*side)/n,
                                   center.y+(dy*forward+dx*side)/n},uv,col);
            }
        }
        for(int ring=0;ring<rings-1;++ring)for(int j=0;j<steps;++j) {
            const unsigned a=start+ring*(steps+1)+j,b=a+steps+1;
            draw->PrimWriteIdx(ImDrawIdx(a));draw->PrimWriteIdx(ImDrawIdx(b));draw->PrimWriteIdx(ImDrawIdx(b+1));
            draw->PrimWriteIdx(ImDrawIdx(a));draw->PrimWriteIdx(ImDrawIdx(b+1));draw->PrimWriteIdx(ImDrawIdx(a+1));
        }
    };
    cap(false);cap(true);
}



inline void trajectory_visible_glow(ImDrawList* draw,const std::vector<ImVec2>& curve,
                                    unsigned rgb,float fade,float width,double time,ImVec2 display,bool animate = true) {
    const float margin=std::max(32.f,width*12.f);
    std::vector<ImVec2> visible;
    auto flush=[&] {
        trajectory_glow(draw,visible,rgb,fade,width,time,animate);
        visible.clear();
    };
    for(size_t i=1;i<curve.size();++i) {
        const auto a=curve[i-1],b=curve[i];
        const double dx=double(b.x)-a.x,dy=double(b.y)-a.y;
        double lo=0,hi=1;
        auto plane=[&](double p,double q) {
            if(std::abs(p)<1e-12)return q>=0;
            const double t=q/p;
            if(p<0)lo=std::max(lo,t);else hi=std::min(hi,t);
            return lo<=hi;
        };
        if(!plane(-dx,double(a.x)+margin) || !plane(dx,double(display.x)+margin-a.x)
            || !plane(-dy,double(a.y)+margin) || !plane(dy,double(display.y)+margin-a.y)) {
            flush();continue;
        }
        const ImVec2 p{float(a.x+dx*lo),float(a.y+dy*lo)},q{float(a.x+dx*hi),float(a.y+dy*hi)};
        if(!visible.empty() && std::hypot(visible.back().x-p.x,visible.back().y-p.y)>.01f)flush();
        if(visible.empty())visible.push_back(p);
        if(std::hypot(visible.back().x-q.x,visible.back().y-q.y)>.001f)visible.push_back(q);
        if(hi<1)flush();
    }
    flush();
}
inline void draw_trajectory(ImDrawList* draw, const OnyxTrajectory* world,
                            const TrajectorySnapshot& config, ImVec2 display) {
    if (!draw || !world || !world->valid || !world->points || !world->paths || !config.active()) return;
    boxes::Matrix matrix;
    std::copy_n(world->view_projection, 16, matrix.m);
    const boxes::Vec2 screen{display.x, display.y};
    auto project = [&](uint32_t index) {
        const auto& p = world->points[index].position;
        return boxes::transform(matrix, {static_cast<float>(p[0]-world->camera[0]),
            static_cast<float>(p[1]-world->camera[1]), static_cast<float>(p[2]-world->camera[2])});
    };
    for (uint32_t i=0;i<world->path_count;++i) {
        const auto& path=world->paths[i];
        if (path.count<2 || path.first>world->point_count || path.count>world->point_count-path.first) continue;
        const unsigned rgb=path.impact==2 ? config.hit_color : config.color;


        std::vector<ImVec2> stroke;
        auto flush = [&] {
            if (stroke.size() < 2) { stroke.clear(); return; }
            std::vector<ImVec2> handles(stroke.size());
            for (size_t j=0; j<stroke.size(); ++j) {
                const auto p=stroke[j ? j-1 : j], q=stroke[std::min(j+1,stroke.size()-1)];
                const float length=std::hypot(q.x-p.x,q.y-p.y);
                const float before=j ? std::hypot(stroke[j].x-p.x,stroke[j].y-p.y) : length;
                const float after=j+1<stroke.size() ? std::hypot(q.x-stroke[j].x,q.y-stroke[j].y) : length;
                const float scale=length>1e-5f ? std::min(before,after)/(3*length) : 0;
                handles[j]={(q.x-p.x)*scale,(q.y-p.y)*scale};
            }
            std::vector<ImVec2> curve{stroke.front()};
            auto tessellate = [&](auto&& self,ImVec2 a,ImVec2 b,ImVec2 c,ImVec2 d,int depth) -> void {
                const float dx=d.x-a.x,dy=d.y-a.y;
                const float length=std::hypot(dx,dy);
                const float error=length>1e-5f
                    ? std::max(std::abs(dx*(b.y-a.y)-dy*(b.x-a.x)),
                               std::abs(dx*(c.y-a.y)-dy*(c.x-a.x)))/length
                    : std::max(std::hypot(b.x-a.x,b.y-a.y),std::hypot(c.x-a.x,c.y-a.y));
                if (error<=.05f || depth>=10) { curve.push_back(d); return; }
                auto mid=[](ImVec2 p,ImVec2 q) { return ImVec2((p.x+q.x)*.5f,(p.y+q.y)*.5f); };
                const auto ab=mid(a,b),bc=mid(b,c),cd=mid(c,d),abc=mid(ab,bc),bcd=mid(bc,cd),m=mid(abc,bcd);
                self(self,a,ab,abc,m,depth+1); self(self,m,bcd,cd,d,depth+1);
            };
            for (size_t j=1;j<stroke.size();++j) {
                const auto a=stroke[j-1],d=stroke[j];
                tessellate(tessellate,a,{a.x+handles[j-1].x,a.y+handles[j-1].y},
                           {d.x-handles[j].x,d.y-handles[j].y},d,0);
            }

            trajectory_visible_glow(draw,curve,rgb,std::clamp(config.fade,0.f,1.f),config.width,ImGui::GetTime(),display,path.preview != 0);
            stroke.clear();
        };
        for (uint32_t j=1;j<path.count;++j) {
            boxes::Clip a,b;
            if (!boxes::clip_segment(project(path.first+j-1),project(path.first+j),a,b)) { flush(); continue; }
            const auto p=boxes::to_screen(a,screen), q=boxes::to_screen(b,screen);
            if (!stroke.empty() && std::hypot(stroke.back().x-p.x,stroke.back().y-p.y)>.01f) flush();
            if (stroke.empty()) stroke.push_back({p.x,p.y});
            if (std::hypot(stroke.back().x-q.x,stroke.back().y-q.y)>.001f) stroke.push_back({q.x,q.y});
        }
        flush();
    }
}
}
