#pragma once
#include <cmath>
#include <algorithm>
#include <limits>
#include <cstdint>

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
    Vec3 operator-() const { return { -x, -y, -z }; }
    float length() const { return std::sqrt(x * x + y * y + z * z); }
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};

inline Vec3 operator*(float s, const Vec3& v) { return v * s; }

struct Quat {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;

    
    Vec3 rotate(const Vec3& v) const {
        const float xx = x * x, yy = y * y, zz = z * z;
        const float xy = x * y, xz = x * z, yz = y * z;
        const float wx = w * x, wy = w * y, wz = w * z;
        Vec3 r;
        r.x = (1.0f - 2.0f * (yy + zz)) * v.x + 2.0f * (xy - wz) * v.y + 2.0f * (xz + wy) * v.z;
        r.y = 2.0f * (xy + wz) * v.x + (1.0f - 2.0f * (xx + zz)) * v.y + 2.0f * (yz - wx) * v.z;
        r.z = 2.0f * (xz - wy) * v.x + 2.0f * (yz + wx) * v.y + (1.0f - 2.0f * (xx + yy)) * v.z;
        return r;
    }

    Quat conj() const { return { -x, -y, -z, w }; }
    float norm() const { return std::sqrt(x * x + y * y + z * z + w * w); }
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) && std::isfinite(w); }
    Quat normalized() const {
        const float n = norm();
        if (n < 1e-6f) return { 0, 0, 0, 1 };
        return { x / n, y / n, z / n, w / n };
    }
};

inline Quat operator*(const Quat& a, const Quat& b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
        a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
}

inline Vec3 compose_parent_position(const Vec3& child,const Vec3& scale,const Quat& rotation,const Vec3& translation) {
    return rotation.rotate({child.x*scale.x,child.y*scale.y,child.z*scale.z})+translation;
}

struct Camera {
    Vec3 pos;
    Quat rot;
    float fov = 90.0f;
    bool valid = false;
};

inline bool world_to_screen(const Vec3& world, const Camera& cam, int width, int height, float& sx, float& sy) {
    if (!cam.valid || width <= 0 || height <= 0 || !world.finite() || !cam.pos.finite() ||
        !cam.rot.finite() || cam.rot.norm()<0.5f || !std::isfinite(cam.fov) || cam.fov<=1.f || cam.fov>=179.f) return false;
    const Vec3 rel = world - cam.pos;
    const Vec3 local = cam.rot.conj().normalized().rotate(rel);
    if (local.z <= 0.05f) return false;
    const float f = 1.0f / std::tan(cam.fov * 3.14159265358979323846f / 360.0f);
    const float half_h = height * 0.5f;
    sx = width * 0.5f + (local.x * f / local.z) * half_h;
    sy = height * 0.5f - (local.y * f / local.z) * half_h;
    return std::isfinite(sx) && std::isfinite(sy);
}

struct ScreenBounds {float left=0,top=0,right=0,bottom=0;};
inline bool project_body_bounds(const Vec3& feet,const Vec3& head,float radius,const Camera& camera,int width,int height,ScreenBounds& bounds) {
    if(!camera.valid || !feet.finite() || !head.finite() || !camera.pos.finite() || !camera.rot.finite() ||
       width<=0 || height<=0 || !std::isfinite(camera.fov) || camera.fov<=1 || camera.fov>=179) return false;
    const float minX=std::min(feet.x,head.x)-radius,maxX=std::max(feet.x,head.x)+radius;
    const float minY=std::min(feet.y,head.y),maxY=std::max(feet.y,head.y);
    const float minZ=std::min(feet.z,head.z)-radius,maxZ=std::max(feet.z,head.z)+radius;
    if(maxY-minY<.1f || radius<=0) return false;
    Vec3 vertices[8]; const auto inverse=camera.rot.normalized().conj();
    for(int i=0;i<8;i++) vertices[i]=inverse.rotate(Vec3{i&1?maxX:minX,i&2?maxY:minY,i&4?maxZ:minZ}-camera.pos);
    constexpr float nearPlane=.051f;
    const float focal=height*.5f/std::tan(camera.fov*3.14159265358979323846f/360.f);
    bounds={std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()};
    int count=0;
    auto add=[&](const Vec3& v) {
        if(v.z<nearPlane) return;
        const float x=width*.5f+v.x*focal/v.z,y=height*.5f-v.y*focal/v.z;
        if(!std::isfinite(x)||!std::isfinite(y)) return;
        bounds.left=std::min(bounds.left,x);bounds.right=std::max(bounds.right,x);
        bounds.top=std::min(bounds.top,y);bounds.bottom=std::max(bounds.bottom,y);++count;
    };
    for(const auto& v:vertices) add(v);
    for(int i=0;i<8;i++) for(int bit=1;bit<=4;bit*=2) if(!(i&bit)) {
        const auto& a=vertices[i];const auto& b=vertices[i|bit];
        if((a.z<nearPlane)!=(b.z<nearPlane)) {
            const float t=(nearPlane-a.z)/(b.z-a.z);auto v=a+(b-a)*t;v.z=nearPlane;add(v);
        }
    }
    if(!count || bounds.right<0 || bounds.left>width || bounds.bottom<0 || bounds.top>height) return false;
    bounds.left=std::clamp(bounds.left,0.f,float(width));bounds.right=std::clamp(bounds.right,0.f,float(width));
    bounds.top=std::clamp(bounds.top,0.f,float(height));bounds.bottom=std::clamp(bounds.bottom,0.f,float(height));
    return bounds.right-bounds.left>.1f && bounds.bottom-bounds.top>.1f;
}

struct ScreenLine {float x1,y1,x2,y2;};
inline bool project_bone_segment(const Vec3& from,const Vec3& to,const Camera& camera,int width,int height,ScreenLine& line) {
    if(!camera.valid || !from.finite() || !to.finite() || !camera.pos.finite() || !camera.rot.finite() ||
       width<1 || height<1 || !std::isfinite(camera.fov) || camera.fov<=1 || camera.fov>=179) return false;
    const auto inverse=camera.rot.normalized().conj();auto a=inverse.rotate(from-camera.pos),b=inverse.rotate(to-camera.pos);
    constexpr float nearPlane=.051f;
    if(a.z<nearPlane && b.z<nearPlane) return false;
    if(a.z<nearPlane) {a=a+(b-a)*((nearPlane-a.z)/(b.z-a.z));a.z=nearPlane;}
    if(b.z<nearPlane) {b=b+(a-b)*((nearPlane-b.z)/(a.z-b.z));b.z=nearPlane;}
    const float focal=height*.5f/std::tan(camera.fov*3.14159265358979323846f/360.f);
    const float x=width*.5f+a.x*focal/a.z,y=height*.5f-a.y*focal/a.z;
    const float dx=(b.x/b.z-a.x/a.z)*focal,dy=-(b.y/b.z-a.y/a.z)*focal;
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(dx)||!std::isfinite(dy)) return false;
    float first=0,last=1;
    auto clip=[&](float p,float q) {if(std::fabs(p)<1e-8f)return q>=0;const float t=q/p;if(p<0){if(t>last)return false;first=std::max(first,t);}else{if(t<first)return false;last=std::min(last,t);}return true;};
    if(!clip(-dx,x)||!clip(dx,width-x)||!clip(-dy,y)||!clip(dy,height-y))return false;
    line={x+dx*first,y+dy*first,x+dx*last,y+dy*last};return true;
}
