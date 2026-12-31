#pragma once
#include "config.hpp"
#include "math.hpp"
#include <span>
#include <array>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <limits>
namespace aim_assist {
struct Candidate {std::uint64_t id=0;Vec3 point{};};
struct MouseStep {int x=0,y=0;};
enum class State {Disabled,Paused,NoTarget,Reaction,Tracking,Settled,InputBlocked};
inline float finite_clamp(float value,float low,float high,float fallback) {
    return std::isfinite(value)?std::clamp(value,low,high):fallback;
}
struct OutlinePoint {float x=0,y=0;};
struct Outline {std::array<OutlinePoint,6> vertices{};int count=0;};
inline Outline polygon(int shape) {
    Outline result;result.count=shape==2?5:6;
    for(int i=0;i<result.count;i++) {
        const int index=shape==2?(i*2)%5:i;
        const float angle=-1.57079632679f+index*6.28318530718f/result.count;
        result.vertices[i]={std::cos(angle),std::sin(angle)};
    }
    return result;
}
inline bool inside_outline(int shape,float x,float y) {
    if(!std::isfinite(x)||!std::isfinite(y)) return false;
    if(shape!=1 && shape!=2) return x*x+y*y<=1.f;
    const auto outline=polygon(shape);int winding=0;
    for(int i=0;i<outline.count;i++) {
        const auto a=outline.vertices[i],b=outline.vertices[(i+1)%outline.count];
        const float cross=(b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
        if(std::fabs(cross)<1e-5f && x>=std::min(a.x,b.x)-1e-5f && x<=std::max(a.x,b.x)+1e-5f &&
           y>=std::min(a.y,b.y)-1e-5f && y<=std::max(a.y,b.y)+1e-5f) return true;
        if(a.y<=y) {if(b.y>y && cross>0) ++winding;}
        else if(b.y<=y && cross<0) --winding;
    }
    return winding!=0;
}
class Controller {
    std::uint64_t target=0;
    float age=0,time=0,remainderX=0,remainderY=0;
    State state=State::Disabled;
public:
    void reset(State next=State::Paused) {target=0;age=0;remainderX=0;remainderY=0;state=next;}
    void blocked() {reset(State::InputBlocked);}
    const char* status() const {
        switch(state) {
        case State::Disabled:return "Desligado";case State::Paused:return "Pausado";
        case State::NoTarget:return "Sem alvo";case State::Reaction:return "Reacao";
        case State::Tracking:return "Acompanhando";case State::Settled:return "Dentro da margem";
        default:return "Entrada recusada";
        }
    }
    MouseStep step(const Camera& camera,std::span<const Candidate> candidates,float dt,bool held,bool allowed,const Config& cfg) {
        if(!cfg.aim_enabled) {reset(State::Disabled);return {};}
        if(!held || !allowed || !camera.valid || !camera.pos.finite() || !camera.rot.finite() || camera.rot.norm()<.5f) {reset();return {};}
        dt=finite_clamp(dt,.001f,.05f,.016f);time=std::fmod(time+dt,1000.f);
        const float fov=finite_clamp(cfg.aim_fov,.1f,15.f,3.f);
        const float range=finite_clamp(cfg.aim_distance,1.f,2000.f,150.f);
        const auto inverse=camera.rot.normalized().conj();
        float bestScore=std::numeric_limits<float>::max(),yaw=0,pitch=0,error=0;
        std::uint64_t chosen=0;
        for(const auto& candidate:candidates) {
            if(!candidate.id || !candidate.point.finite()) continue;
            const Vec3 relative=candidate.point-camera.pos;
            const float distance=relative.length();if(!std::isfinite(distance)||distance<.1f||distance>range)continue;
            const auto local=inverse.rotate(relative);if(local.z<=.05f)continue;
            constexpr float degrees=57.29577951308232f;
            const float dx=std::atan2(local.x,local.z)*degrees;
            const float dy=-std::atan2(local.y,std::hypot(local.x,local.z))*degrees;
            const float angle=std::hypot(dx,dy);
            const float radius=std::tan(fov*.017453292519943f);
            if(!std::isfinite(angle)||!inside_outline(cfg.aim_fov_shape,local.x/(local.z*radius),-local.y/(local.z*radius)))continue;
            const float score=cfg.aim_priority==1?distance:angle;
            if(score<bestScore) {bestScore=score;chosen=candidate.id;yaw=dx;pitch=dy;error=angle;}
        }
        if(!chosen) {reset(State::NoTarget);return {};}
        if(chosen!=target) {target=chosen;age=0;remainderX=0;remainderY=0;}
        age+=dt;
        const float reaction=finite_clamp(cfg.aim_reaction_ms,0,500,100)*.001f;
        if(age<reaction) {state=State::Reaction;return {};}
        const float margin=finite_clamp(cfg.aim_deadzone,.02f,.5f,.08f);
        if(error<=margin) {state=State::Settled;remainderX=0;remainderY=0;return {};}
        const float smooth=finite_clamp(cfg.aim_smooth_ms,50,1500,300)*.001f;
        const float acceleration=finite_clamp(cfg.aim_acceleration,0,3,.7f);
        float response=(1-std::exp(-dt/smooth))*std::pow(std::clamp(error/fov,.001f,1.f),acceleration);
        if(cfg.aim_humanize) {
            const float strength=finite_clamp(cfg.aim_humanize_strength,0,1,.25f);
            const float phase=float((target>>4)%1000)*.0062831853f;
            response*=1-strength*.35f*(.5f+.5f*std::sin(time*3.f+phase));
        }
        const float speed=finite_clamp(cfg.aim_speed,1,180,25);
        const float movement=std::min({error*response,speed*dt,error-margin});
        if(!(movement>0))return {};
        const float gain=movement/error;
        const float countsX=finite_clamp(cfg.aim_counts_x,.1f,2000,20);
        const float countsY=finite_clamp(cfg.aim_counts_y,.1f,2000,20);
        float x=yaw*gain*countsX*(cfg.aim_invert_x?-1.f:1.f);
        float y=pitch*gain*countsY*(cfg.aim_invert_y?-1.f:1.f);
        const float maxStep=finite_clamp(cfg.aim_max_step,1,30,6);
        const float countLength=std::hypot(x,y);
        if(countLength>maxStep) {x*=maxStep/countLength;y*=maxStep/countLength;}
        remainderX+=x;remainderY+=y;
        const int maxInteger=int(std::ceil(maxStep));
        MouseStep result{std::clamp(int(remainderX),-maxInteger,maxInteger),std::clamp(int(remainderY),-maxInteger,maxInteger)};
        remainderX-=result.x;remainderY-=result.y;state=State::Tracking;return result;
    }
};
}
