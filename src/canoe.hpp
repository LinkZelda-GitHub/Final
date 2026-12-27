#pragma once
#include "world.hpp"

namespace zh {
// Only seven stone landings have steps low enough to board.
// The east market has a stall instead of a landing.
struct Pier {
    float side,z;
    const char* name;
    vec2 berth() const {return {side*1.767f,z};}
    vec2 shore() const {return {side*2.68f,z};}
};
constexpr std::array<Pier,7> piers{{
    {-1,-39,"栖霞西埠"},{1,-39,"栖霞东埠"},
    {-1,-16,"乌篷西埠"},{1,-16,"乌篷东埠"},
    {-1,9.8f,"桃花埠"},{-1,32,"听雨西埠"},{1,32,"听雨东埠"}
}};
int nearbyPier(const Camera& c);
bool navigable(const World& w,vec2 center,float yaw);
bool usePier(Camera& c,const World& w);
void paddle(Camera& c,const World& w,vec2 keys,float dt,bool sprint);
struct RowPose {
    mat4 hull{1},oar{1};
    vec3 seat{},left{},right{};
    float lean=0,reach=0;
};
RowPose rowingPose(const Canoe& boat,float time);
Mesh canoeMesh();
Mesh paddleMesh();
} // namespace zh
