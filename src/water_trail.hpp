#pragma once
#include "world.hpp"
#include <algorithm>

namespace zh {
// Accumulate a few short-lived surface disturbances. These are world
// positions, not offsets applied to the current shoulders. A wake stays
// behind if the swimmer stops, turns or pulls up onto the bank.
class WaterTrail {
public:
    static constexpr int capacity=8;
    struct Data {
        vec4 motion{}; // chest axis, forward speed, stroke phase
        vec4 water{};  // plane, immersion, reach, power stroke
        vec4 impact{}; // entry point XYZ, time remaining
        vec4 state{};  // damp garment height, splash energy, count, wetness
        std::array<vec4,capacity> ripples{}; // XY on plane, radius, strength
    };
    static_assert(sizeof(Data)==(4+capacity)*sizeof(vec4));
    void sample(Data& out,const Camera& c,float time,bool reset){
        const auto& t=c.traverse;
        float dt=time-last;
        bool cut=reset||!ready||dt<0||dt>.35f;
        bool contact=t.inWater()&&!c.fly&&!c.tour&&!c.boat.active();
        if(cut){
            count=0;wet=ceiling=0.f;
            splash=t.impact;
            previous=t.cycle;
            dt=0;
        }
        ready=true;
        last=time;
        float a=glm::radians(c.bodyYaw);
        vec2 forward{std::sin(a),-std::cos(a)};
        vec2 side{-forward.y,forward.x};
        vec2 center{c.eye.x,c.eye.z};
        float speed=glm::length(vec2(t.velocity.x,t.velocity.z));
        if(t.spray>priorSpray||cut)splash=t.impact*(t.spring?glm::smoothstep(.008f,.36f,t.immersion):1.f);
        priorSpray=t.spray;
        int next=0;
        for(int i=0;i<count;i++){
            auto m=marks[i];
            m.age+=dt;
            if(m.age>=1.04f)continue;
            marks[next++]=m;
        }
        count=next;
        if(contact){
            float line=t.immersion+.11f+.41f*t.swimBlend;
            if(line>=ceiling||wet<.008f)ceiling=line;
            else ceiling=std::max(line,ceiling-dt*.084f);
            wet=std::max(std::min(1.f,t.immersion*6.f),wet-dt*.07f);
            auto crossed=[&](float gate){
                return dt>0&&wasWet&&(previous<=t.cycle?
                    previous<gate&&t.cycle>=gate:previous<gate||t.cycle>=gate);
            };
            auto ring=[&](vec2 p,float power){
                if(count==capacity){
                    for(int i=1;i<count;i++)marks[i-1]=marks[i];
                    --count;
                }
                marks[count++]={p,0,power};
            };
            float pull=glm::smoothstep(.05f,1.78f,speed);
            if(t.spring&&!wasWet&&!cut)ring(center,.28f+.36f*pull);
            if(t.swimBlend>.46f){
                if(crossed(.27f)){
                    for(float s:{-1.f,1.f})
                        ring(center+(.21f+.27f*pull)*forward+side*s*(.31f+.13f*pull),
                             .35f+.46f*pull+.17f*t.stroke);
                }
                if(crossed(.74f)&&speed>.22f)ring(center-forward*.55f,.53f+.23f*pull);
            }else if(speed>.12f){
                for(float s:{-1.f,1.f})if(crossed(s<0?.19f:.69f))
                    ring(center+forward*.14f+side*s*.134f,.51f+.43f*pull);
            }
            plane=t.waterLevel;
            out.motion={forward,speed,t.cycle};
            out.water={plane,t.immersion,t.swimBlend,t.stroke};
        }else{
            wet=std::max(0.f,wet-dt*.078f);
            out.water.x=plane;
        }
        previous=t.cycle;
        wasWet=contact;
        out.impact=vec4(t.splash,t.spray);
        out.state={ceiling,splash,float(count),wet};
        for(int i=0;i<count;i++){
            const auto& m=marks[i];
            float radius=.061f+m.age*(1.24f-.36f*m.age);
            float strength=m.power*(1.f-glm::smoothstep(.036f,1.04f,m.age));
            out.ripples[i]={m.p,radius,strength};
        }
    }
private:
    struct Ring {vec2 p;float age,power;};
    std::array<Ring,capacity> marks{};
    float previous=0,wet=0,ceiling=0,priorSpray=0,splash=0,plane=0,last=0;
    bool ready=false,wasWet=false;
    int count=0;
};
} // namespace zh
