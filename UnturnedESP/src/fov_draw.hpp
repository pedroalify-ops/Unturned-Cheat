#pragma once
#include "aim_assist.hpp"
#include "imgui.h"
#include <vector>
namespace aim_visual {
inline void draw(ImDrawList* draw,const Config& cfg,ImVec2 center,float radius,double time) {
    std::vector<ImVec2> points;
    if(cfg.aim_fov_shape==1 || cfg.aim_fov_shape==2) {
        const auto outline=aim_assist::polygon(cfg.aim_fov_shape);
        for(int i=0;i<outline.count;i++) points.emplace_back(center.x+outline.vertices[i].x*radius,center.y+outline.vertices[i].y*radius);
    } else {
        for(int i=0;i<128;i++) {const float angle=i*6.28318530718f/128;points.emplace_back(center.x+std::cos(angle)*radius,center.y+std::sin(angle)*radius);}
    }
    const float alpha=aim_assist::finite_clamp(cfg.aim_fov_color.a,0,1,1);
    auto fixed=cfg.aim_fov_color;fixed.r=aim_assist::finite_clamp(fixed.r,0,1,.67f);
    fixed.g=aim_assist::finite_clamp(fixed.g,0,1,.43f);fixed.b=aim_assist::finite_clamp(fixed.b,0,1,1);fixed.a=alpha;
    if(!cfg.aim_fov_rgb) {draw->AddPolyline(points.data(),static_cast<int>(points.size()),ImGui::ColorConvertFloat4ToU32(ImVec4(fixed.r,fixed.g,fixed.b,fixed.a)),ImDrawFlags_Closed,1.5f);return;}
    float perimeter=0;
    for(std::size_t i=0;i<points.size();i++) {auto a=points[i],b=points[(i+1)%points.size()];perimeter+=std::hypot(b.x-a.x,b.y-a.y);}
    if(perimeter<=0)return;
    const float speed=aim_assist::finite_clamp(cfg.aim_rgb_speed,.05f,3,.25f);float walked=0;
    for(std::size_t i=0;i<points.size();i++) {
        const auto a=points[i],b=points[(i+1)%points.size()];const float length=std::hypot(b.x-a.x,b.y-a.y);
        const int pieces=std::clamp(int(std::ceil(length/5.f)),1,128);
        for(int j=0;j<pieces;j++) {
            const float start=float(j)/pieces,end=float(j+1)/pieces;
            float hue=std::fmod((walked+length*(start+end)*.5f)/perimeter-time*speed*(cfg.aim_rgb_direction==1?-1.:1.),1.);if(hue<0)hue+=1;
            float r,g,blue;ImGui::ColorConvertHSVtoRGB(hue,.85f,1,r,g,blue);
            draw->AddLine(ImVec2(a.x+(b.x-a.x)*start,a.y+(b.y-a.y)*start),ImVec2(a.x+(b.x-a.x)*end,a.y+(b.y-a.y)*end),ImGui::ColorConvertFloat4ToU32(ImVec4(r,g,blue,alpha)),1.5f);
        }
        walked+=length;
    }
}

}
