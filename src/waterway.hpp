#pragma once
#include "world.hpp"

namespace zh {
// Water, stairs and land use the same XZ coordinates in metres. Keep the
// river independent of the deck above it, including the three bridges.
constexpr float riverEnd=50.41f;
constexpr float floatDepth=1.32f,swimStart=1.23f,swimStop=1.11f;
constexpr vec2 pondCenter{15.33f,-6.45f};
constexpr float pondLevel=1.277f;
inline bool inRiver(vec2 p){
    return std::abs(p.x)<bank&&std::abs(p.y)<riverEnd;
}
inline bool inPond(vec2 p){
    vec2 d=glm::abs(p-pondCenter);
    return d.x<1.465f&&d.y<2.422f;
}
float waterBed(vec2 p);
float waterSurface(vec2 p);
float dockFloor(vec2 p);
// The sole can rest on the gunwale before the centre of the ankle
// reaches the edge. Use the same margin for support and boot IK.
constexpr float canoeSole=.018f;
// The optional vector runs from the closest point on the gunwale to p.
float canoeTop(const Canoe& boat,vec2 p,float radius=0.f,vec2* separation=nullptr);
float underpass(vec2 p);
bool atWaterStair(vec2 p,float margin=0.f);
bool waterClear(const World&,const Canoe&,vec2 p,float radius,float feet=-1000.f);
void buildWaterway(World&);
} // namespace zh
