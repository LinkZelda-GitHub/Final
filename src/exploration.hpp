#pragma once
#include "showcase.hpp"
#include <stdexcept>

namespace zh {
// Reproducible, silent in-engine walk. Only the establishing shots use a
// flying lens. In particular, do not place the camera directly on the loft.
constexpr StairShot explorationStairs[]={{18.25f,20.94f,2},{21.01f,25.07f,4},{36,41.89f,5}};
constexpr int explorationSeconds=reelLength(48,explorationStairs);
inline float explorationStep(App& a,World& w,float t,float dt){
    Camera& c=a.camera;
    Weather& air=a.options.air;
    a.options.style=0;
    a.time=t;
    float previous=reelTime(t-dt,explorationStairs);
    t=reelTime(t,explorationStairs);
    auto smooth=[&](float start,float stop){return glm::smoothstep(start,stop,t);};
    auto travel=[&](float start,float stop){
        float x=glm::clamp((t-start)/(stop-start),0.f,1.f);
        constexpr float shoulder=.13f;
        float v=std::min(x,1.f-x);
        float s=v<shoulder?.5f*v*v/shoulder:v-.5f*shoulder;
        s/=1.f-shoulder;
        return x>.5f?1.f-s:s;
    };
    auto first=[&](float start){return t>=start-.00001f&&previous<start-.00001f;};
    auto begin=[&](float hour,int season,int weather){
        c.jump(startView);
        c.thirdPerson=false;c.fov=defaultFov;c.followDistance=followDefault;
        a.clock.hour=hour;
        a.clock.season=a.clock.seasonTarget=float(season);
        air.choose(weather,true);
    };
    auto startWalk=[&](vec2 p,float heading){
        c.eye=w.landing(p,lane)+up(eyeHeight);
        c.yaw=c.bodyYaw=heading;
        c.thirdPerson=true;
    };
    float error=0;
    if(t<5){
        if(first(0)){begin(21.3f,0,0);c.fly=true;c.fov=78;}
        float k=travel(0,5);
        c.eye={.39f-.37f*k,2.15f-.1f*k,17.46f-2.52f*k};
        c.yaw=-9.2f+2.4f*k;c.pitch=.24f+1.68f*k;
    }else if(t<10){
        if(first(5)){begin(8.91f,1,0);c.jump(0);air.choose(4);}
        c.yaw=-6.f+9.f*smooth(5,10);c.pitch=-1.59f;
    }else if(t<13){
        if(first(10)){begin(15.37f,1,0);startWalk({7.03f,36.49f},45.f);}
        c.yaw=42.f+9.f*smooth(10,13);c.pitch=-11.f;
        float r=2.97f*(1.f-travel(10,12.82f));
        error=walkTo(c,w,{10.f-r,33.52f+r});
    }else if(t<33){
        if(first(13)){
            begin(16.26f,0,0);
            // Start the demonstration from a closed doorway even if the
            // application was launched with the photo option --open-doors.
            for(auto& d:w.doors){d.opening=false;d.progress=0.f;}
            startWalk({4.89f,21.28f},90.f);
        }
        // Approach the silk shop, slide the doors apart, then turn left to
        // the stair. The player keeps the same feet through both lens cuts.
        if(first(14)&&!w.toggleDoor(c.feet()))
            throw std::runtime_error("Missing silk shop entrance");
        float x=4.89f+1.084f*travel(13,14)+2.679f*travel(14.43f,16.33f)
                +3.003f*travel(18.25f,20.94f)-2.147f*travel(25.16f,26.73f)
                -3.345f*travel(27.78f,30.12f);
        float z=21.28f-2.71f*travel(16.36f,18.35f)+4.779f*travel(21.01f,25.07f)
                -2.069f*travel(26.68f,27.93f);
        if(first(16))c.perspective(w,false);
        if(first(19))c.perspective(w,true);
        if(first(25))c.perspective(w,false);
        c.yaw=90.f-90.f*smooth(15.88f,17.09f)+90.f*smooth(17.47f,18.89f)
              +90.f*smooth(20.21f,21.75f)+90.f*smooth(24.7f,25.96f)
              +43.f*smooth(26.13f,27.23f)-43.f*smooth(27.29f,28.74f)
              +41.f*smooth(29.23f,32.66f);
        c.pitch=-4.f-7.f*smooth(15.74f,17.26f)+14.f*smooth(17.47f,18.89f)
                -6.f*smooth(23.43f,25.3f)-6.f*smooth(26.53f,29.54f)+6.f*smooth(30.f,32.85f);
        error=walkTo(c,w,{x,z});
    }else if(t<36){
        if(first(33)){begin(19.27f,2,5);c.fly=true;c.fov=65;}
        float s=travel(33,36);
        c.eye={1.64f-3.24f*s,3.35f+.75f*s,38.06f+1.12f*s};
        c.yaw=189.5f-18.f*s;c.pitch=3.95f-3.66f*s;
    }else{
        if(first(36)){begin(18.92f,0,0);startWalk({5.457f,41.258f},180.f);}
        float x=5.457f*(1.f-travel(41.76f,44.36f));
        float z=41.258f+7.992f*travel(36,41.89f)-2.856f*travel(44.19f,45.88f);
        c.pitch=-6.7f+4.9f*smooth(36,40)-5.2f*smooth(43,46);
        c.yaw=180.f+90.f*smooth(40.98f,42.57f)+88.f*smooth(43.38f,45.37f)-3.5f*smooth(45.89f,48.f);
        error=walkTo(c,w,{x,z});
    }
    air.tick(dt);
    w.tickDoors(dt,c.feet());
    return error;
}
inline float explorationReel(App& a,World& w,float t,float dt){
    // A low video frame rate must still evaluate the threshold and the
    // turning points before it samples the next frame of the staircase.
    int n=t==0.f?1:std::max(1,int(std::ceil(dt*60.f-.0001f)));
    float worst=0,h=dt/n;
    for(int i=n-1;i>=0;--i)
        worst=std::max(worst,explorationStep(a,w,t-i*h,h));
    return worst;
}
} // namespace zh
