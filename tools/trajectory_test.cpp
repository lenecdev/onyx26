#include "trajectory_ui.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <cstdio>

int main() {
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr; io.DisplaySize={800,600}; io.DeltaTime=1.0f/60;
    unsigned char* pixels; int width,height;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    onyx::TrajectorySnapshot config; config.fade=1;
    OnyxTrajectoryPoint points[]={{{-0.5,0,1}},{{0.5,0,1}},{{0,0,-1}}};
    OnyxTrajectoryPath path{0,2,1};
    OnyxTrajectory world{};
    world.valid=1; world.points=points; world.paths=&path; world.path_count=1; world.point_count=3;
    world.view_projection[0]=1; world.view_projection[5]=1; world.view_projection[11]=1;
    auto draw=[&] {
        ImGui::NewFrame();
        auto* list=ImGui::GetBackgroundDrawList();
        onyx::draw_trajectory(list,&world,config,io.DisplaySize);
        const int vertices=list->VtxBuffer.Size;
        for (const auto& vertex:list->VtxBuffer) assert(std::isfinite(vertex.pos.x) && std::isfinite(vertex.pos.y));
        ImGui::Render();
        return vertices;
    };
    const int marked=draw(); assert(marked>0);
    path.impact=0;
    const int line=draw(); assert(line>0 && line==marked);
    path.count=3; assert(draw()>0);
    points[0].position[2]=points[1].position[2]=-1;
    assert(draw()==0);
    path.first=std::numeric_limits<uint32_t>::max(); assert(draw()==0);
    path.first=0; path.count=4; assert(draw()==0);
    config.fade=0; path.count=2; assert(draw()==0);


    ImGui::NewFrame();
    auto* ribbon=ImGui::GetBackgroundDrawList();
    onyx::trajectory_visible_glow(ribbon,{{700,400},{450,200},{350,180},{300,230},{300,1e8f}},
        0x9966ff,1,2,1,io.DisplaySize);
    assert(ribbon->VtxBuffer.Size>1000 && ribbon->VtxBuffer.Size<12000);
    for(const auto& v:ribbon->VtxBuffer) {
        assert(std::isfinite(v.pos.x) && std::isfinite(v.pos.y));
        assert(v.pos.x>=-60 && v.pos.x<=860 && v.pos.y>=-60 && v.pos.y<=660);
    }
    ImGui::Render();

    auto glowAt=[&](double time,bool preview) {
        ImGui::NewFrame();
        auto* list=ImGui::GetBackgroundDrawList();
        onyx::trajectory_glow(list,{{100,100},{700,100}},0x9966ff,1,2,time,preview);
        std::vector<ImDrawVert> vertices(list->VtxBuffer.begin(),list->VtxBuffer.end());
        ImGui::Render();return vertices;
    };
    const auto stillA=glowAt(1,false),stillB=glowAt(2,false),pulse=glowAt(1,true);
    assert(stillA.size()==stillB.size() && pulse.size()==stillA.size());
    bool changed=false;
    for(size_t i=0;i<stillA.size();++i) {
        assert(stillA[i].col==stillB[i].col && stillA[i].pos.x==stillB[i].pos.x && stillA[i].pos.y==stillB[i].pos.y);
        changed |= pulse[i].col!=stillA[i].col || pulse[i].pos.y!=stillA[i].pos.y;
    }
    assert(changed);
    ImGui::DestroyContext();
    std::puts("Trajectory rendering checks passed");
}
