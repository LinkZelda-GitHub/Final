#pragma once
#include "interface.hpp"
#include <algorithm>

namespace zh {
constexpr int showcaseSeconds=56;
// Authored camera cues share their timeline with the paths. Give the
// stairs longer to cover the same ground. Only the path and camera cues
// use this time. The pose, weather, physics and exposure keep real time.
struct StairShot {
    float begin,end;
    int extraSeconds;
};
template<size_t N> constexpr int reelLength(int duration,const StairShot (&shots)[N]){
    for(const auto& shot:shots)duration+=shot.extraSeconds;
    return duration;
}
template<size_t N> inline float reelTime(float elapsed,const StairShot (&shots)[N]){
    for(const auto& shot:shots){
        if(elapsed<=shot.begin)break;
        if(elapsed<shot.end+shot.extraSeconds){
            float length=shot.end-shot.begin;
            return shot.begin+(elapsed-shot.begin)*(length/(length+shot.extraSeconds));
        }
        elapsed-=shot.extraSeconds;
    }
    return elapsed;
}

// Center line and viewing angles around the stone bridge. Share this part
// of the walk between the town tour and the last shot of the gait study.
inline vec2 bridgeWalk(Camera& camera,float t){
    auto smooth=[t](float start,float stop){return glm::smoothstep(start,stop,t);};
    auto ramp=[t](float start,float stop){return glm::clamp((t-start)/(stop-start),0.f,1.f);};
    auto blend=[&](float start,float end){
        float x=ramp(start,end);
        return glm::mix(x,glm::smoothstep(0.f,1.f,x),.47f);
    };
    const View& start=views[startView];
    // Keep the follow camera on the walking side of the awning. Turn
    // towards the bridge only after clearing the last basket.
    camera.yaw=glm::mix(start.yaw,2.4f,smooth(.2f,2.8f))-24.9f*smooth(5.68f,6.98f)
                -67.5f*smooth(6.91f,9.18f)
                +75.f*smooth(9.66f,11.89f)-75.f*smooth(11.95f,14.07f);
    camera.pitch=glm::mix(start.pitch,-6.3f,smooth(.3f,5.7f))+8.5f*smooth(6.9f,9.1f)
                 -5.1f*smooth(9.1f,11.5f)-4.f*smooth(14.1f,15.3f)+8.f*smooth(16.f,18.f);
    return glm::mix(vec2(start.eye.x,start.eye.z),vec2(4.8f,3.04f),ramp(0,6.8f))
             +vec2(1.13f,-1.1f)*smooth(6.8f,7.61f)+vec2(.0f,-1.94f)*blend(7.61f,8.65f)
             -vec2(9.59f,0)*blend(8.65f,14.07f)-vec2(9.79f,0)*blend(14.07f,20.f);
}
inline float walkTo(Camera& camera,const World& world,vec2 goal){
    vec2 delta=goal-vec2(camera.eye.x,camera.eye.z);
    float yaw=glm::radians(camera.yaw);
    vec2 right(cosf(yaw),sinf(yaw)),forward(sinf(yaw),-cosf(yaw));
    if(glm::length(delta)>.00001f){
        vec3 input(glm::dot(delta,right),0,glm::dot(delta,forward));
        camera.move(world,glm::normalize(input),glm::length(delta));
    }
    return glm::distance(goal,vec2(camera.eye.x,camera.eye.z));
}
// Deterministic input replay for recording/testing only. The live loop never invokes it.
// Until the cut at 20 s, every footstep uses the same movement & collision code as WASD.
inline float showcase(App& a,const World& world,float t,float dt){
    Camera& camera=a.camera;
    auto& air=a.options.air;
    auto smooth=[t](float start,float stop){return glm::smoothstep(start,stop,t);};
    auto ramp=[t](float start,float stop){return glm::clamp((t-start)/(stop-start),0.f,1.f);};
    a.time=t;
    float error=0;
    if(t<20){
        if(t==0){camera.jump(startView);camera.fov=defaultFov;}
        bool follow=t>=2.18f&&(t<11.98f||t>=14.07f);
        if(camera.thirdPerson!=follow)camera.perspective(world,follow);
        a.options.style=t>=8.65f&&t<15.94f?1:0;
        vec2 goal=bridgeWalk(camera,t);
        // Cut to the walking eye on the descent. Continue the same stride
        // over the wet stone, then return to the follow camera at the gate.
        if(t>=11.98f&&t<14.07f){
            camera.yaw=-90;
            camera.pitch=-72.f+13.f*smooth(12.64f,14.07f);
        }
        error=walkTo(camera,world,goal);
        air.choose(t<6?0:t<9?2:3);
        a.clock.hour=17.35f+1.73f*smooth(0.f,16.f);
    }else if(t<32){
        if(t-dt<20.0001f){
            camera.jump(0);camera.perspective(world,false);air.choose(0,true);
            a.options.style=0;
        }
        a.clock.hour=fmodf(5.06f+24.f*ramp(20.f,32.f),24.f);
        a.clock.season=a.clock.seasonTarget=1;
        camera.fov=59.f-7.f*smooth(20,32);
    }else if(t<37){
        a.options.style=3;
        if(t-dt<32.0001f){camera.jump(6);camera.fov=58.f;}
        a.clock.hour=14.6f+2.99f*smooth(32,37);
        a.clock.season=a.clock.seasonTarget=2;
        camera.eye.x=12.5f-7.2f*ramp(32,37);
        camera.eye.y=18.4f-2.8f*ramp(32,37);
        camera.yaw=-17.f+8.8f*ramp(32,37);
    }else if(t<44){
        a.options.style=2;
        if(t-dt<37.0001f)camera.jump(3);
        a.clock.hour=17.43f+2.92f*smooth(37,43);
        a.clock.season=a.clock.seasonTarget=3;
        camera.fov=60.f-8.f*smooth(37,44);
    }else{
        // Same character, same bridge, same daylight. The ink lens moves
        // under the same optical correction as in a live style change.
        if(t-dt<44.0001f){
            camera.jump(0);camera.perspective(world,true);
            camera.fov=defaultFov;camera.bodyYaw=-32.f;
            air.choose(0,true);
        }
        a.clock.hour=16.7f;
        a.clock.season=a.clock.seasonTarget=1;
        a.options.style=(int((t-44)/3.f)+1)%4;
    }
    air.tick(dt);
    return error;
}

// Short, HUD-free painting study. The two street segments replay movement
// on the walkable path. Only the overview and boat shots use flying cameras.
constexpr int paintingSeconds=16;
inline float paintingReel(App& a,const World& w,float t,float dt){
    auto& camera=a.camera;
    auto& air=a.options.air;
    a.options.style=t<8?2:3;
    a.clock.season=a.clock.seasonTarget=0;
    a.time=t;
    float error=0;
    if(t<5||t>=11){
        bool night=t>=11;
        float u=t-(night?11.f:0.f);
        if(t==0.f||(night&&t-dt<11.f)){
            camera.jump(startView);
            camera.perspective(w,night);
            air.choose(0,true);
        }
        a.clock.hour=night?20.72f:17.22f;
        camera.fov=defaultFov;
        float look=glm::smoothstep(.6f,5.f,u);
        auto goal=bridgeWalk(camera,u*(night?.78f:.528f));
        camera.yaw=-.8f-(night?14.f:13.f)*look;
        camera.pitch=-4.f+(night?2.5f:18.f)*look;
        error=walkTo(camera,w,goal);
    }else if(t<8){
        if(t-dt<5.f)camera.jump(6);
        float u=(t-5.f)/3.f;
        camera.fov=72.f;
        a.clock.hour=16.f;
        camera.eye.x=12.5f-3.2f*u;
        camera.yaw=-17.f+3.f*u;
    }else{
        if(t-dt<8.f)camera.jump(2);
        float u=(t-8.f)/3.f;
        camera.fov=71.f;
        a.clock.hour=21.f;
        camera.eye.z=10.85f-.72f*u;
        camera.yaw=5.3f+4.f*u;
        camera.pitch=4.4f-1.4f*u;
    }
    air.tick(dt);
    return error;
}

// Close inspection of the same player and walk cycle. Shot changes are cuts,
// all motion within a shot goes through Camera::move and town collision.
constexpr int travelerSeconds=24;
inline float travelerReel(App& a,const World& world,float t,float dt){
    auto& camera=a.camera;
    auto& opt=a.options;
    auto smooth=[&](float start,float end){return glm::smoothstep(start,end,t);};
    auto ramp=[&](float start,float end){return glm::clamp((t-start)/(end-start),0.f,1.f);};
    auto place=[&](float start,vec2 p,float heading,int season,float hour,int weather){
        if(t-start>=dt-.00001f&&t>start)return;
        camera.jump(startView);
        camera.eye={p.x,ground(p)+eyeHeight,p.y};
        camera.bodyYaw=heading;
        camera.thirdPerson=true;
        camera.fov=defaultFov;
        opt.air.choose(weather,true);
        opt.style=0;opt.aperture=0;opt.detailDistance=0;
        a.clock.hour=hour;a.clock.season=a.clock.seasonTarget=float(season);
    };
    auto track=[&](float height,float range,float yaw,float pitch){
        opt.detailHeight=height;opt.detailDistance=range;
        camera.yaw=yaw;camera.pitch=pitch;
    };
    auto follow=[&](vec2 goal){return walkTo(camera,world,goal);};
    float error=0;
    a.time=t;
    if(t<4.f){
        place(0,{5.33f,17.63f},168,0,14.5f,0);
        float v=smooth(0,4);
        track(1.428f-.178f*v,1.43f+.93f*v,-18.f+26.f*v,-2.7f);
        opt.aperture=.248f;opt.focus=opt.detailDistance-.079f;
    }else if(t<10.f){
        // Walk out from beneath a canopy, come to rest, then accelerate.
        place(4,{5.26f,18.48f},0,1,14.f,0);
        float d=4.24f*(.59f*ramp(4,6.68f)+.41f*smooth(4,6.68f))+
                6.84f*(.52f*ramp(7.36f,10)+.48f*smooth(7.36f,10));
        camera.yaw=2.1f-5.f*smooth(5.8f,8.9f);
        camera.pitch=-8.6f;
        camera.followDistance=2.91f;
        error=follow({5.26f-.45f*smooth(4,6.53f),18.48f-d});
    }else if(t<15.f){
        place(10,{4.83f,-11.32f},0,0,16.63f,0);
        track(.863f,3.87f,90.f,-4.1f);
        error=follow({4.83f,-11.32f-8.55f*ramp(10,15)});
    }else if(t<19.f){
        place(15,{5.32f,18.35f},0,2,21.45f,3);
        track(.353f,1.78f,-8.f+19.f*smooth(15,19),-13.5f);
        error=follow({5.32f,18.35f-6.71f*ramp(15,19)});
    }else{
        constexpr float cut=5.72f;
        vec2 start=bridgeWalk(camera,cut);
        place(19,start,0,0,15.8f,0);
        opt.style=2;
        camera.followDistance=3.10f;
        error=follow(bridgeWalk(camera,cut+t-19.f));
    }
    opt.air.tick(dt);
    return error;
}
}

