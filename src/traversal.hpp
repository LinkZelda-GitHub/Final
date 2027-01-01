#pragma once
#include "world.hpp"

namespace zh {
// The weather slider drives vegetation as well as the kite. Convert
// those wind units once for the aerodynamic and suspension models.
constexpr float gliderWindScale=.495f;
struct TraverseInput {
    vec2 axis{}; // Right and forward, independent of camera pitch.
    bool leap=false,grip=false,cruise=false;
    bool sprint=false,precise=false,steerToView=false;
};
enum class TravelEvent { None, Miss, Tired, Water, NoRoom };

// A frame is handled either by this solver or by the regular walk controller.
// The latter calls trackFoot after moving for a clean running take-off.
bool traverse(Camera&,const World&,const Weather&,TraverseInput,float dt,TravelEvent&);
void trackFoot(Camera&,const World&,vec3 oldEye,float dt);
void peakTrip(Camera&,bool summit);
void riverTrip(Camera&);
void resumeFromFlight(Camera&,const World&);
void walkPerch(Camera&,const World&,vec3 delta);
bool steepDrop(const World&,vec2 from,float height,vec2 to,float floor);
constexpr float maxWalkGrade=1.43f;
constexpr float pathProbeInterval=.065f;
bool walkableGrade(const World&,vec2 at,float floor,vec2 direction,vec2* normal=nullptr);
bool balanceOnRail(const World&,vec3 feet,vec2& direction);
float perchHeight(const World&,vec2 p,float foot,float other);
bool ordinaryFoot(const World&,vec2 p,float height);
inline float barrierTop(const Obstacle& area,float top,vec2 p){
    // Each bay of the arched handrail has a flat blocking envelope, but
    // the actual surface under the boots is the inclined stone coping.
    if(std::abs(p.x)<=reach+.003f&&std::abs(area.half.y-.059f)<.0005f)
        for(float z:bridges)if(std::abs(std::abs(area.center.y-z)-bridgeWidth(z))<.002f)
            return bridgeHeight(p.x,z)+.889f;
    return top;
}
} // namespace zh
