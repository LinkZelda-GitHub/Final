#pragma once
#include "world.hpp"
#include <cmath>

namespace zh {
inline bool nearBell(const Camera& c){
    if(c.fly||c.tour||c.inspecting||c.boat.active())return false;
    auto p=c.feet();
    return std::abs(p.y-23.94f)<.29f&&p.x> -3.1f&&
           sq(p.x+1.42f)+sq(p.z+59.f)<sq(1.91f);
}
constexpr float bellImpact=.24f;
inline vec4 bellRotation(float time,const Options& o){
    // Angle around each suspension point. Pull the log back slightly
    // before the strike. The two pendulums have different natural periods.
    float age=time-o.bellStrike;
    float sway=.009f*std::min(2.1f,o.air.speed())*std::sin(time*2.3f);
    float body=sway,log=.45f*sway;
    if(age>=0&&age<9.f){
        if(age<bellImpact){
            float t=age/bellImpact;
            log+=.116f*t*t-.055f*std::sin(PI*t);
        }else{
            float t=age-bellImpact;
            log+=.116f*std::exp(-1.49f*t)*std::cos(6.18f*t);
            body+=.089f*std::exp(-.78f*t)*std::sin(4.46f*t);
        }
    }
    return {std::cos(body),std::sin(body),std::cos(log),std::sin(log)};
}
void prepareBell();
void strikeBell();
} // namespace zh
