#pragma once
#include "showcase.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include <stdexcept>

namespace zh {
// An optional, silent input replay for offscreen recording and benchmarks.
// Between edits it uses the same feet, doors, collision queries, steering
// and landing arcs as free play. Nothing in the interactive loop calls it.
constexpr StairShot journeyStairs[]={
    {51.4f,58.5f,7},{59.22f,64.32f,8},
    {65,68.55f,3},{69.88f,73.43f,3},{76,79.55f,3},{80.88f,84.43f,3}
};
constexpr int journeySeconds=reelLength(96,journeyStairs);
inline float journeyStep(App& a,World& w,float t,float dt){
    const auto& tower=pagoda::north;
    auto& c=a.camera;
    auto& o=a.options;
    float error=0;
    a.time=t;
    float previous=reelTime(t-dt,journeyStairs);
    t=reelTime(t,journeyStairs);
    auto on=[&](float when){return t>=when-.00001f&&previous<when-.00001f;};
    auto smooth=[&](float start,float end){return glm::smoothstep(start,end,t);};
    auto travel=[&](float start,float end,float ramp=.28f){
        float u=glm::clamp((t-start)/(end-start),0.f,1.f);
        float h=std::min(.5f,ramp/(end-start));
        float x=std::min(u,1-u);
        float d=(x<h?x*x/(2*h):x-.5f*h)/(1-h);
        return u<.5f?d:1-d;
    };
    auto take=[&](vec2 start,float height,float yaw,float hour,int season,bool third=true){
        c.jump(startView);
        c.thirdPerson=third;c.fov=defaultFov;c.followDistance=followDefault;
        c.eye=w.landing(start,height)+up(eyeHeight);
        c.yaw=c.bodyYaw=yaw;c.pitch=-3;
        if(glm::distance(start,vec2(c.eye.x,c.eye.z))>.013f)
            throw std::runtime_error("Blocked journey start "+std::to_string(t));
        a.clock.hour=hour;
        a.clock.season=a.clock.seasonTarget=float(season);
        o.air.choose(0,true);
    };
    auto step=[&](vec2 goal){error=std::max(error,walkTo(c,w,goal));};
    if(t<6){
        // Brake just short of the closed doors, let both soles settle,
        // then open them and walk all the way through to the back lane.
        if(on(0))take({5.781f,-5.7197f},lane,90,15.07f,0);
        if(on(1.10f)&&!w.toggleDoor(c.feet()))throw std::runtime_error("Tea room door");
        float approach=travel(0,.91f,.31f),u=travel(1.65f,5.94f,.48f);
        step({5.781f+.91f*approach+6.50f*u,-5.7197f});
        c.yaw=90-23.f*(1.f-smooth(.68f,2.34f))-8.f*sinf(PI*u);
        c.pitch=-8.4f+4.f*smooth(.5f,2.42f)+2.17f*u;
        c.followDistance=2.38f+.39f*smooth(.78f,2.37f);
    }else if(t<13){
        // A covered second-storey connection, open over the lane below.
        if(on(6))take({-8.70f,21.671f},4.56f,0,17.28f,0,false);
        float u=travel(6,12.9f,.82f);
        step({-8.70f,21.671f-8.1944f*u});
        c.pitch=-5.f-2.6f*smooth(8,10);
        c.yaw=62*smooth(7.68f,9.43f)-62*smooth(9.73f,11.35f);
    }else if(t<19){
        float z=ridge::stream-2.42f;
        if(on(13))take({ridge::passX,z},ridge::tea,180,14.8f,1);
        float u=travel(13,18.83f,.76f);
        step({ridge::passX,z+4.88f*u});
        c.yaw=180+20*smooth(13.7f,16.1f)-20*smooth(16.4f,18.9f);
        c.pitch=9.8f-12.f*u;
        c.followDistance=2.56f;
    }else if(t<25){
        float z=ridge::north.summit();
        if(on(19))take({ridge::passX,z-.19f},ridge::top,180,16.8f,2);
        vec2 corner{ridge::passX,ridge::summitZ};
        step({corner.x+3.71f*travel(22.05f,24.83f),glm::mix(z-.19f,corner.y,travel(19,22.05f))});
        c.yaw=180-96*smooth(20.97f,23.35f)-18*smooth(23.35f,25);
        c.pitch=-4-15*smooth(21,24.35f);
    }else if(t<49.5f){
        // A continuous crossing of all three bridges. Slew with A/D to
        // favour the western landing. Change only the viewing direction.
        if(on(25)){
            take({4.12f,32.f},lane,-90,17.51f,0);
            if(!usePier(c,w))throw std::runtime_error("Cannot board at east market");
        }
        auto& b=c.boat;
        if(b.state==Canoe::Paddling&&b.center.y<=-38.61f){
            if(!usePier(c,w)||b.destination!=0)throw std::runtime_error("West quay out of reach");
        }
        vec2 input(0,1);
        if(b.state==Canoe::Paddling){
            // Let the sideways push clear the dock. Hold the centre of
            // the fairway until the last bridge, then turn for the steps.
            float aim=-1.31f*glm::smoothstep(27.f,32.f,-b.center.y);
            float bearing=glm::degrees(atan2f(aim-b.center.x,3.83f));
            input.x=glm::clamp((bearing-b.yaw)*.062f-b.turnRate*.0037f,-1.f,1.f)*
                    glm::smoothstep(.41f,.84f,b.pushOff);
        }
        paddle(c,w,input,dt,true);
        if(on(34.5f))c.perspective(w,false);
        if(on(39.5f))c.perspective(w,true);
        if(b.state!=Canoe::Boarding)c.yaw=b.yaw-90*smooth(46.55f,49.34f);
        c.pitch=-12+10*smooth(25.8f,27.54f)-3*smooth(34.4f,35.5f);
        c.followDistance=2.78f+.89f*smooth(28,30)-.78f*smooth(43,45.5f);
        a.clock.hour=17.51f+.49f*smooth(27,46.9f);
    }else if(t<65){
        if(on(49.5f)&&(c.boat.active()||glm::distance(vec2(c.eye.x,c.eye.z),piers.front().shore())>.01f))
            throw std::runtime_error("Journey has not landed");
        float x=glm::mix(piers.front().shore().x,-5.457f,travel(49.5f,51.4f))+.297f*travel(58.5f,59.22f)
                -.25f*travel(64.32f,65);
        float z=-39.f-10.25f*travel(51.4f,58.5f,.51f)-7.69f*travel(59.22f,64.32f);
        step({x,z});
        c.yaw=-90+90*smooth(50.23f,52.53f);
        c.pitch=-4+11*smooth(51.5f,55.2f)-6*smooth(57.4f,59.2f);
        c.followDistance=3.16f-.89f*smooth(58.3f,61.2f);
    }else if(t<84.5f){
        // A complete flight, a look back over the water, then a cut to
        // the fifth landing. Each ascent includes the intermediate turn.
        bool last=t>=76.f;
        float base=last?76.f:65.f;
        if(on(76))take(tower.point(-.71f,2.18f),tower.floor(4),0,17.61f,0,false);
        float forward=travel(base,base+3.55f,.29f),cross=travel(base+3.55f,base+4.88f,.19f);
        float back=travel(base+4.88f,base+8.43f,.29f);
        step(tower.point(-.71f+1.42f*cross,2.18f-4.36f*(forward-back)));
        c.yaw=180*smooth(base+2.95f,base+5.48f);
        c.pitch=(last?7.f:1.6f)-9.5f*smooth(base+7.62f,base+8.94f);
        c.followDistance=2.32f;
        if(on(73.58f))c.perspective(w,false);
        if(!last)c.pitch-=11.26f*smooth(73.72f,75.95f);
    }else if(t<90){
        float side=travel(84.5f,85.79f),out=travel(85.79f,86.84f);
        step(tower.point(.71f+1.42f*side,2.18f-.85f*out));
        c.yaw=180-146*smooth(84.5f,87.32f);
        c.pitch=-3.6f+4.65f*smooth(85,87);
        if(on(87.71f)){
            if(!nearBell(c))throw std::runtime_error("Bell is beyond reach");
            o.bellStrike=a.time;
        }
    }else{
        if(on(90))take(tower.point(.71f,2.38f),tower.floor(5),175.f,17.71f,0);
        c.pitch=-17.8f;
        c.yaw=174.5f+4.f*smooth(90,96);
        c.followDistance=3.34f;
        a.clock.hour=17.71f+1.59f*smooth(90,95.6f);
    }
    w.tickDoors(dt,c.feet());
    a.guide.visit(c,a.time);
    o.air.tick(dt);
    return error;
}
inline float journeyReel(App& a,World& w,float t,float dt){
    int n=t==0.f?1:std::max(1,int(std::ceil(dt*60.f-.0001f)));
    float worst=0,h=dt/n;
    for(int i=n-1;i>=0;--i)
        worst=std::max(worst,journeyStep(a,w,t-i*h,h));
    return worst;
}
} // namespace zh
