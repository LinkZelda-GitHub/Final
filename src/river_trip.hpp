#pragma once
#include "traversal.hpp"
#include "walk_input.hpp"
#include "waterway.hpp"

namespace zh {
// The two demonstration takes are ordinary input sequences. The second
// starts on a bridge, as if a player had picked the scenic view again.
constexpr int riverSeconds=38;
class RiverReel {
    WalkInput walk;
    int next=0;
    void tick(Camera& c,const World& w,const Weather& air){
        constexpr float dt=1.f/60;
        float t=next*dt;
        auto ease=[&](float a,float b){return glm::smoothstep(a,b,t);};
        auto key=[&](float at){return next==int(std::round(at*60));};
        auto drive=[&](float yaw){
            float a=glm::radians(yaw-c.yaw);
            return vec2(std::sin(a),std::cos(a));
        };
        if(next==0){riverTrip(c);walk.reset();}
        TraverseInput in;
        auto& tr=c.traverse;
        if(t<23){
            c.yaw=90-58*ease(.43f,4.94f)+58*ease(5.15f,6.92f)-90*ease(6.94f,8.98f);
            c.yaw-=84*ease(15.64f,18.41f);
            c.pitch=-12-9*ease(.6f,3.46f)+15*ease(4.14f,5.88f)+5.7f*ease(6.3f,8.9f)-12*ease(15.15f,17.8f);
            c.followDistance=3.1f-.55f*ease(4.8f,6.38f)+.75f*ease(16.04f,18.4f);
            // Pause on the gravel shelf before pushing off. Glance down
            // at the first-person stroke as the arch passes overhead.
            c.pitch-=19.5f*(ease(11.81f,12.65f)-ease(13.31f,14.09f));
            // Stop on the gravel by position. A fixed walk duration would
            // leave the swimmer aimed at a moored boat after a pace change.
            if(t>.54f&&t<16.5f){
                if(c.eye.x<(t<6.02f?-1.68f:-.18f))in.axis=drive(90);
                else if(t>7.62f)in.axis=drive(0);
            }
            in.leap=key(8.93f);
            in.sprint=t>10.26f&&t<13.f;
            if(key(11.74f)||key(14.12f))c.perspective(w,!c.thirdPerson);
            if(t>16.73f&&t<21.52f&&c.eye.x>-5.26f){
                in.axis=drive(-90);
                in.grip=tr.inWater()&&tr.nearby;
                if(tr.climbing())in.axis={0,1};
            }
        }else{
            if(key(23)){
                c.jump(startView);
                c.eye={.562f,bridgeHeight(.562f,0)+eyeHeight,.86f};
                c.yaw=c.bodyYaw=180.f;c.thirdPerson=true;
                walk.reset();
            }
            c.yaw=180.f-31.f*ease(23.08f,25.51f)-35.f*ease(25.76f,27.42f)
                  +97.f*ease(27.62f,31.27f)-119.f*ease(31.64f,35.71f);
            c.pitch=-7.f-17.f*ease(23.69f,25.76f)+23.f*ease(25.76f,27.45f)-14.f*ease(31.68f,35.71f);
            c.followDistance=3.35f-.86f*ease(26.f,28.97f)+.91f*ease(32.f,35.f);
            in.grip=key(23.51f);
            if(t>23.51f&&t<24.2f)in.axis.y=1;
            in.leap=key(25.17f);
            if(t>=25.17f&&t<25.62f)in.axis=drive(180);
            if(t>28.11f&&t<31.04f)in.axis=drive(180);
            if(t>32.8f&&t<36.46f){
                in.axis=drive(90);
                in.grip=tr.inWater()&&tr.nearby;
                if(tr.climbing())in.axis={0,1};
            }
        }
        auto prev=c.eye;
        TravelEvent event{};
        if(traverse(c,w,air,in,dt,event))walk.reset();
        else{
            walk.move(w,c,in.axis,2.15f,in.sprint,false,dt,true,true);
            trackFoot(c,w,prev,dt);
        }
        ++next;
    }
public:
    void seek(Camera& c,const World& w,const Weather& air,float seconds){
        int frame=int(std::round(glm::clamp(seconds,0.f,float(riverSeconds))*60));
        if(frame<next-1){next=0;walk.reset();}
        while(next<=frame)tick(c,w,air);
    }
};
} // namespace zh
