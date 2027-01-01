#pragma once
#include "traversal.hpp"
#include "peak.hpp"
#include "walk_input.hpp"

namespace zh {
// Offscreen replay, independent of the capture rate. No scripted altitude,
// collision exemptions or stamina refills. Still shots, benchmarks and the
// film use the same button edges as a player arriving from the pavilion.
constexpr int ascentSeconds=74;
class AscentReel {
    WalkInput walk;
    int next=0;
    void tick(Camera& c,const World& w,const Weather& wind){
        constexpr float dt=1.f/60;
        float t=next*dt;
        auto smooth=[&](float a,float b){return glm::smoothstep(a,b,t);};
        auto press=[&](float stamp){return next==int(std::round(60*stamp));};
        TraverseInput input{};
        if(next==0){
            peakTrip(c,false);
            c.followDistance=3.89f;
        }
        auto& m=c.traverse;
        if(t<30.f){
            bool ready=m.stamina>.97f&&m.phase==Traverse::Walk;
            bool moving=t>=.57f&&c.feet().y<peak::summit.y-.035f;
            input.grip=moving&&ready&&m.nearby;
            if(moving&&(ready||m.climbing()))input.axis.y=1;
            c.pitch=16.4f-12.2f*smooth(.45f,3.5f)+6.4f*sinf(.55f*t);
            float orbit=m.phase==Traverse::Climb?
                glm::smoothstep(0.f,2.15f,m.age)*glm::smoothstep(1.32f,3.85f,m.reach):0.f;
            c.yaw=-90.f+22.f*sinf(.86f*t)*orbit;
        }else if(t<48.f){
            c.yaw=-90.f+180.f*smooth(30,32.96f);
            c.pitch=16.4f-12.2f+6.4f*sinf(.55f*30.f);
            c.pitch=glm::mix(c.pitch,-18.4f,smooth(30.f,32.7f));
            c.followDistance=3.89f-.64f*smooth(31.f,33.f);
            if(t>=33.22f&&t<34.21f)input.axis.y=1;
            input.leap=press(33.59f)||press(34.f);
            // Orbit the camera freely, leaving the wing on course.
            c.yaw+=35.f*smooth(35.1f,37.6f)-60.f*smooth(37.6f,41.5f)+25.f*smooth(41.5f,44.6f);
            c.pitch+=6.6f*smooth(35.2f,37.6f)-9.f*smooth(39.2f,43.f);
            if(t>=44.06f&&t<44.81f)input.axis.y=1;
            c.yaw-=119.f*smooth(44.81f,47.96f);
            c.pitch+=16.f*smooth(44.81f,47.83f);
        }else if(t<55.f){
            if(press(48.f)){
                c.jump(startView);
                c.thirdPerson=true;
                c.eye={.562f,bridgeHeight(.562f,0)+eyeHeight,.86f};
                c.yaw=c.bodyYaw=180.f;
                c.followDistance=3.04f;
                walk.reset();
            }
            c.pitch=-8.f-8.f*smooth(49,51);
            c.yaw=180.f-54.f*smooth(48.f,51.2f)-58.f*smooth(51.46f,54.4f);
            input.grip=press(48.6f);
            if(t>48.57f&&t<49.05f)input.axis.y=1;
            input.leap=press(51.6f);
            if(t>=51.6f&&t<52.15f)input.axis={-.82f,.57f};
        }else if(t<62.f){
            if(press(55.f)){
                c.jump(startView);
                c.thirdPerson=true;
                c.eye={6.20f,lane+eyeHeight,18.80f};
                c.yaw=c.bodyYaw=90.f;
                c.followDistance=3.54f;
                walk.reset();
            }
            c.yaw=90.f-63.f*smooth(55.63f,57.5f)-89.f*smooth(57.6f,60.1f);
            c.pitch=10.f-18.f*smooth(57.42f,58.8f);
            input.grip=press(55.53f);
            if(t>=55.53f&&t<57.49f)input.axis.y=1;
            input.leap=press(57.52f);
        }else{
            // A second take uses a neutral launch, a banked turn,
            // deliberate folding and a late catch before the landing.
            if(press(62)){
                peakTrip(c,true);
                walk.reset();
            }
            c.pitch=-16.f-6.f*smooth(66.f,68.6f);
            input.leap=press(62.69f)||press(63.02f)||press(68.11f)||press(68.64f);
            input.axis.x=.66f*(smooth(64.10f,64.51f)-smooth(64.72f,65.25f))
                         -.782f*(smooth(65.66f,66.32f)-smooth(66.59f,67.23f));
            if(m.flying()){
                // Let the kite gather speed gently before the first
                // bank, then ease back on the bar after reopening.
                input.axis.y=.29f*(smooth(63.43f,64.39f)-smooth(66.6f,67.6f))
                             -.14f*smooth(69.f,70.6f);
            }
        }
        TravelEvent event{};
        auto previous=c.eye;
        if(traverse(c,w,wind,input,dt,event))walk.reset();
        else{
            walk.move(w,c,input.axis,2.15f,false,false,dt,true);
            trackFoot(c,w,previous,dt);
        }
        ++next;
    }
public:
    void seek(Camera& c,const World& w,const Weather& wind,float seconds){
        int frame=int(std::round(60*glm::clamp(seconds,0.f,float(ascentSeconds))));
        if(frame<next-1){next=0;walk.reset();}
        while(next<=frame)tick(c,w,wind);
    }
};
} // namespace zh
