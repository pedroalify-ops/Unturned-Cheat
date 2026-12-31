#pragma once
#include "math.hpp"
#include <span>
#include <vector>
struct BoneSegment {Vec3 from,to;};
namespace skeleton {
struct Pose {Vec3 t;std::uint32_t pad0;Quat q;Vec3 s;std::uint32_t pad1;};
static_assert(sizeof(Pose)==0x30);
inline std::vector<BoneSegment> segments(std::span<const Pose> poses,std::span<const std::int32_t> parents,int root,const Vec3& anchor,std::span<const std::uint8_t> allowed={}) {
    std::vector<BoneSegment> result;
    if(poses.size()!=parents.size() || root<0 || root>=int(poses.size())) return result;
    auto world=[&](int index,Vec3& output) {
        output=poses[index].t;int parent=parents[index],depth=0;
        while(parent>=0 && depth++<64) {
            if(parent>=int(poses.size())) return false;
            const auto& pose=poses[parent];
            if(!pose.t.finite() || !pose.s.finite() || !pose.q.finite() || std::fabs(pose.q.norm()-1.f)>.3f) return false;
            output=compose_parent_position(output,pose.s,pose.q,pose.t);parent=parents[parent];
        }
        return parent<0 && output.finite() && (output-anchor).length()<4.f;
    };
    for(int i=0;i<int(poses.size()) && result.size()<64;i++) {
        if(i==root || parents[i]<0 || parents[i]>=int(poses.size())) continue;
        if(!allowed.empty() && (allowed.size()!=poses.size() || !allowed[i] || !allowed[parents[i]])) continue;
        int ancestor=i,depth=0;
        while(ancestor>=0 && ancestor<int(parents.size()) && ancestor!=root && depth++<32) ancestor=parents[ancestor];
        if(ancestor!=root) continue;
        Vec3 from{},to{};if(!world(parents[i],from)||!world(i,to)) continue;
        const float length=(to-from).length();
        if(length>=.02f && length<=1.3f) result.push_back({from,to});
    }
    return result;
}
struct HumanoidRig {int root=-1,spine=-1,skull=-1,leftShoulder=-1,rightShoulder=-1,hook=-1;};
inline std::vector<BoneSegment> humanoid_segments(std::span<const Pose> poses,std::span<const std::int32_t> parents,const HumanoidRig& rig,const Vec3& anchor) {
    const int count=int(poses.size());
    if(parents.size()!=poses.size() || rig.root<0 || rig.root>=count || rig.spine<0 || rig.spine>=count) return {};
    std::vector<std::uint8_t> allowed(count,0);
    auto belongs_to_rig=[&](int index) {
        for(int depth=0;depth<64 && index>=0 && index<count;++depth) {
            if(index==rig.hook) return false;
            if(index==rig.root) return true;
            index=parents[index];
        }
        return false;
    };
    if(!belongs_to_rig(rig.spine)) return {};
    
    
    for(int i=0;i<count;++i) allowed[i]=belongs_to_rig(i)?1:0;
    return segments(poses,parents,rig.root,anchor,allowed);
}

}
