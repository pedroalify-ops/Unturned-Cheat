#include "../src/skeleton_snapshot.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
void require(bool condition,const char* message) {
    if(!condition) {
        std::fprintf(stderr,"FAIL: %s\n",message);
        std::exit(1);
    }
}

struct Fixture {
    std::vector<skeleton::Pose> poses;
    std::vector<std::int32_t> parents;
    skeleton::HumanoidRig rig{0,1,4,5,8,17};

    int add(int parent,Vec3 translation) {
        poses.push_back({translation,0,{},Vec3{1,1,1},0});
        parents.push_back(parent);
        return int(poses.size())-1;
    }

    Fixture() {
        add(-1,{0,0,0});
        add(0,{0,.9f,0});
        add(1,{0,.35f,0});
        add(2,{0,.2f,0});
        add(3,{0,.2f,0});
        add(2,{-.2f,.1f,0});
        add(5,{-.3f,-.1f,0});
        add(6,{-.3f,-.1f,0});
        add(2,{.2f,.1f,0});
        add(8,{.3f,-.1f,0});
        add(9,{.3f,-.1f,0});
        add(1,{-.15f,-.1f,0});
        add(11,{0,-.38f,0});
        add(12,{0,-.38f,0});
        add(1,{.15f,-.1f,0});
        add(14,{0,-.38f,0});
        add(15,{0,-.38f,0});
        add(10,{.1f,0,0});
        add(17,{.4f,0,0});
        add(18,{.2f,0,0});
        add(-1,{0,1,0});
        add(20,{.2f,0,0});
    }

    std::vector<BoneSegment> render() const {
        return skeleton::humanoid_segments(poses,parents,rig,{});
    }
};

bool near(const Vec3& a,const Vec3& b) {
    return (a-b).length()<.0001f;
}

bool has_edge(const std::vector<BoneSegment>& edges,const Vec3& from,const Vec3& to) {
    return std::any_of(edges.begin(),edges.end(),[&](const BoneSegment& edge) {
        return near(edge.from,from) && near(edge.to,to);
    });
}
}

int main() {
    Fixture complete;
    const auto edges=complete.render();
    require(edges.size()==16,"complete rig keeps intermediate joints and excludes equipment/siblings");
    require(has_edge(edges,{0,1.25f,0},{0,1.45f,0}),"neck is connected through its intermediate parent");
    require(has_edge(edges,{-.5f,1.25f,0},{-.8f,1.15f,0}),"left forearm reaches the hand");
    require(has_edge(edges,{.5f,1.25f,0},{.8f,1.15f,0}),"right forearm reaches the hand");
    require(has_edge(edges,{-.15f,.42f,0},{-.15f,.04f,0}),"left leg reaches the ankle");
    require(has_edge(edges,{.15f,.42f,0},{.15f,.04f,0}),"right leg reaches the ankle");

    Fixture partial;
    partial.poses.resize(5);
    partial.parents.resize(5);
    require(partial.render().size()==4,"partial snapshot emits only the captured torso/head");

    Fixture missingShoulders;
    missingShoulders.rig.leftShoulder=-1;
    missingShoulders.rig.rightShoulder=-1;
    require(missingShoulders.render().size()==16,"missing optional landmarks do not erase captured limbs");

    Fixture negativeParent;
    negativeParent.parents[6]=-1;
    require(negativeParent.render().size()==14,"disconnected arm branch is excluded");

    Fixture badParent;
    badParent.parents[12]=9999;
    require(badParent.render().size()==14,"out-of-range parent excludes its descendants");

    Fixture cycle;
    cycle.parents[12]=13;
    require(cycle.render().size()==14,"cycle is rejected without looping");

    Fixture nan;
    nan.poses[12].t.x=std::numeric_limits<float>::quiet_NaN();
    require(nan.render().size()==14,"non-finite branch is omitted");

    Fixture badSpine;
    badSpine.parents[1]=20;
    require(badSpine.render().empty(),"spine must belong to the selected rig");

    Fixture mismatched;
    mismatched.parents.pop_back();
    require(mismatched.render().empty(),"mismatched pose/parent arrays are rejected");

    Fixture invalidRoot;
    invalidRoot.rig.root=-1;
    require(invalidRoot.render().empty(),"invalid root is rejected");

    std::puts("skeleton geometry: 10 cases passed");
}
