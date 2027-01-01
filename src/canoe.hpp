#pragma once
#include "world.hpp"

namespace zh {
// Only seven stone landings have steps low enough to board.
// The east market has a stall instead of a landing.
struct Pier {
    float side,z;
    const char* name;
    vec2 berth() const {return {side*1.767f,z};}
    vec2 shore() const {return {side*2.58f,z};}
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
// Match the eye and the skeleton while stepping across the rail,
// sitting down and standing back up. The hips travel before the
// chest settles. Don't pull the camera down through the collar.
inline float crossGunwale(float u){return glm::smoothstep(.073f,.71f,u);}
inline float settleOnSeat(float u){return glm::smoothstep(.514f,.921f,u);}
inline float turnToKeel(float u){return glm::smoothstep(.174f,.749f,u);}
// The oar, wrists and boarding cue share the same point of contact
// with the gunwale, in either direction of the transfer.
inline constexpr float paddleAtRest=.747f,paddleInHand=.991f;
inline float paddleLift(float seatWeight){
    return glm::smoothstep(paddleAtRest,paddleInHand,seatWeight);
}
struct RowPose {
    mat4 hull{1},oar{1};
    vec3 seat{},left{},right{};
    vec3 dip{}; // world x/z of the blade at the waterline, then immersion
    float lean=0,reach=0;
};
RowPose rowingPose(const Canoe& boat,float time);
Mesh canoeMesh();
Mesh paddleMesh();
// Only the few wish lights near a hull move. Each entry pairs the
// original centre with its displacement, in horizontal world metres.
using LightDrift=std::array<vec4,4>;
void driftLights(const World& w,LightDrift& lights,const Canoe& boat,float dt);
} // namespace zh
