#pragma once
#include "camera_rig.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace zh::test {
inline void require(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
inline vec2 xz(vec3 p){return {p.x,p.z};}

// Drive the same input path as free walking. Check continuous eye support,
// physical boot height and a live camera sample on every simulated frame.
struct WalkProbe {
    const World& w;
    Camera c;
    CameraRig boom;
    Options options;
    float dt,speed,time=0;
    int samples=0;
    WalkProbe(const World& world,vec2 start,bool third,float fps,float pace)
        :w(world),boom(w),dt(1.f/fps),speed(pace){
        c.thirdPerson=third;
        c.pitch=-8;
        c.eye=vec3(start.x,lane+eyeHeight,start.y);
    }
    void checkHeight(float y){
        require(std::abs(c.feet().y-y)<.002f,"wrong path height");
        require(!c.fly&&!c.tour,"left walking mode");
        if(y>lane)require(w.place(c.feet())!=nullptr,"unnamed landing");
    }
    void go(vec2 dest){
        while(glm::distance(xz(c.eye),dest)>.0003f){
            vec2 v=dest-xz(c.eye);
            c.yaw=glm::degrees(atan2f(v.x,-v.y));
            vec3 start=c.feet();
            float target=std::min(dt*speed,glm::length(v));
            c.move(w,{0,0,1},target);
            if(glm::distance(xz(c.eye),dest)>glm::length(v)-target+.00025f){
                std::cerr<<"Blocked at "<<start.x<<","<<start.y<<","<<start.z
                         <<" towards "<<dest.x<<","<<dest.y<<"\n";
                throw std::runtime_error("obstructed walk");
            }
            vec3 p=c.feet();
            require(w.canStand(xz(p),p.y),"invalid support");
            require(std::abs(p.y-start.y)<target*.754f+.002f,"sudden step in eye height");
            require(std::abs(w.footing(xz(p),p.y)-p.y)<.093f,"missing or mismatched tread");
            auto lens=boom.evaluate(c,options,time,16.f/9);
            require(std::isfinite(lens.arm)&&lens.arm>=0&&lens.view.eye.y>p.y+.62f,"bad camera");
            time+=dt;samples++;
        }
    }
    void checkRail(vec2 at,float y,vec2 direction,float limit){
        Camera probe=c;
        probe.eye=w.landing(at,y)+up(eyeHeight);
        require(glm::distance(xz(probe.eye),at)<.002f,"invalid viewpoint");
        probe.yaw=glm::degrees(atan2f(direction.x,-direction.y));
        probe.move(w,{0,0,1},limit+1.f);
        float distance=glm::dot(xz(probe.eye)-at,direction);
        if(!(distance>0.f&&distance<limit-.11f)){
            std::cerr<<"Guard at "<<at.x<<","<<y<<","<<at.y<<" moved "<<distance<<", limit "<<limit<<"\n";
            throw std::runtime_error("walked through a guard");
        }
        require(std::abs(probe.feet().y-y)<.003f,"walked off ledge");
    }
};
}
