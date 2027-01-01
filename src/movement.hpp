#pragma once
#include "showcase.hpp"
#include <stdexcept>

namespace zh {
constexpr StairShot movementStairs[]={{14,24,8}};
constexpr int movementSeconds=reelLength(40,movementStairs);

// A movement study. Each edit places the walker on an existing deck through
// landing(). Between edits the lens tracks the same player as the live game.
inline float movementStep(App& app,World& w,float t,float dt){
    Camera& c=app.camera;
    Options& opt=app.options;
    app.time=t;
    float previous=reelTime(t-dt,movementStairs);
    t=reelTime(t,movementStairs);
    // The caller owns the benchmark preset and any optional HUD. Recording
    // defaults to native resolution through the usual command-line settings.
    app.travel.centerDot=false;
    auto first=[&](float time){return t>=time-.00001f&&previous<time-.00001f;};
    auto smooth=[&](float start,float end){return glm::smoothstep(start,end,t);};
    // Integral of smoothstep, allowing speed ramps to overlap without
    // introducing a jump in either position or acceleration.
    auto integral=[](float start,float end,float time){
        if(time>=end)return time-.5f*(start+end);
        float x=std::max(0.f,(time-start)/(end-start));
        return (end-start)*x*x*x*(1.f-.5f*x);
    };
    auto travel=[&](float start,float end,float ramp){
        if(t<=start)return 0.f;
        if(t>=end)return 1.f;
        return (integral(start,start+ramp,t)-integral(end-ramp,end,t))/(end-start-ramp);
    };
    auto take=[&](vec2 start,float floor,float heading,float hour,int season,int style){
        c.jump(startView);
        c.eye=w.landing(start,floor)+up(eyeHeight);
        c.thirdPerson=true;
        c.bodyYaw=heading;
        opt.style=style;opt.aperture=0;
        app.clock.hour=hour;
        app.clock.season=app.clock.seasonTarget=float(season);
        opt.air.choose(0,true);
    };
    auto track=[&](float height,float range,float yaw,float pitch){
        opt.detailHeight=height;opt.detailDistance=range;
        opt.focus=range-.08f;
        c.yaw=yaw;c.pitch=pitch;
    };
    vec2 goal{};
    if(t<8){
        // Follow the west bank, leaving the shade at a run. Brake before
        // turning to the wine shop, then slide the doors open from outside.
        constexpr vec2 start{-4.78f,-5.969f};
        if(first(0)){
            take(start,lane,0,16.16f,0,0);
            for(auto& d:w.doors){d.opening=false;d.progress=0;}
        }
        float time=std::min(t,6.24f);
        float d=1.36f*integral(0,.6f,time)+2.69f*integral(2.10f,3.12f,time)
                -4.05f*integral(5.18f,6.24f,time);
        float turn=travel(6.35f,7.62f,.35f),look=smooth(5.87f,7.68f);
        goal=start-vec2(1.19f*turn,d-.093f*sinf(turn*PI));
        track(.972f+.204f*look,4.08f+.18f*smooth(2,4)-1.11f*look,
              -2.7f+5.4f*smooth(0,5)-91.8f*look,-7.f+6.f*look);
        if(first(7.25f)&&!w.toggleDoor(c.feet()))throw std::runtime_error("Wine shop door out of reach");
    }else if(t<14){
        // From inside the loft, follow the bow of the cast-iron balcony.
        // The slight orbit keeps the line of sight between the folded doors.
        constexpr vec2 front{-7.16728f,-21.6662f};
        constexpr float deck=4.56f;
        float x=.504f-1.029f*travel(10.08f,12.14f,.41f);
        float z=-.628f+1.93f*travel(8,10.62f,.56f)-.047f*x*x;
        goal=front+vec2(z,-x);
        if(first(8))take(goal,deck,90,16.59f,0,0);
        float push=smooth(9.84f,13.96f);
        track(.941f+.153f*push,4.02f-1.02f*push,90.f-19.8f*x,-6.7f+2.5f*push);
    }else if(t<24){
        // Both sides of the northern stone flight, one continuous stride.
        // A half-circle on the landing reverses direction without a pivot cut.
        constexpr float radius=.473f,edge=.584f,run=6.25f,arc=PI*radius;
        constexpr vec2 start{-5.457f+edge,-41.88f};
        if(first(14))take(start,lane,0,15.79f,1,0);
        float s=(2*run+arc)*travel(14,24,.62f);
        float angle=glm::clamp((s-run)/radius,0.f,PI);
        // Move inboard beneath the landing posts and away from the
        // waterside display at the far foot of the stairs.
        float inside=glm::smoothstep(run-1.27f,run,std::min(s,2*run+arc-s));
        float offset=glm::mix(edge,radius,inside)-.382f*smooth(22.45f,23.75f);
        goal={-5.457f+offset*cosf(angle),
              start.y-std::min(s,run)-radius*sinf(angle)+std::max(0.f,s-run-arc)};
        float boot=smooth(14.04f,15.36f)-smooth(16.59f,18.15f);
        float cuff=smooth(19.77f,21.28f)-smooth(22.42f,23.88f);
        track(.95f-.607f*boot-.096f*cuff,4.04f-2.29f*boot-2.22f*cuff,
              13.f*boot-4.f*cuff,-6.f-6.f*boot-3.f*cuff);
    }else if(t<32){
        // The same stretch of open paving in two seasons. Rain catches the
        // reflection on impact. In winter the camera rises to show the tread.
        bool snow=t>=28;
        float from=snow?28.f:24.f;
        constexpr vec2 start{5.16f,18.7f};
        if(first(from)){
            take(start,lane,0,snow?12.63f:18.01f,snow?3:0,0);
            if(!snow)opt.air.choose(3,true);
        }
        float u=travel(from,from+4.f,.43f);
        goal=start-vec2(0,(snow?5.23f:6.92f)*u);
        if(snow)track(.18f+.075f*u,3.51f+.86f*u,6.f+28.f*u,-30.f-17.f*u);
        else track(.32f-.09f*u,2.95f-.63f*u,10.f-14.f*u,-23.f+8.f*u);
    }else{
        // Stage left to stage right, with the river behind the performer.
        // Walk out of the edge light and face the audience for the last beat.
        constexpr vec2 start{-2.462f,45.463f};
        if(first(32))take(start,3.36f,90,17.7f,2,1);
        float u=travel(32,37.46f,.83f),turn=travel(36.87f,38.98f,.63f);
        goal=start+vec2(4.862f*u,1.28f*turn);
        float push=smooth(36.91f,40.f);
        track(.925f+.396f*push,4.04f-1.747f*push,-14.f+29.f*u-8.f*push,-4.1f+.5f*push);
    }
    float error=walkTo(c,w,goal);
    if(t>0)app.clock.tick(dt);
    opt.air.tick(dt);
    w.tickDoors(dt,c.feet());
    return error;
}

inline float movementReel(App& a,World& w,float t,float dt){
    int n=t==0.f?1:std::max(1,int(std::ceil(dt*60.f-.0001f)));
    float worst=0,h=dt/n;
    for(int i=n-1;i>=0;--i)
        worst=std::max(worst,movementStep(a,w,t-i*h,h));
    return worst;
}
} // namespace zh
