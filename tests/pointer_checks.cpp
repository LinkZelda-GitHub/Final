#include "pointer_walk.hpp"
#include "walk_input.hpp"
#include "pagoda_layout.hpp"
#include "ridge_layout.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace zh;
namespace {
void require(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
vec2 xz(vec3 p){return {p.x,p.z};}
void validation(const World& w){
    Camera c;c.jump(startView);
    PointerWalk route;
    for(auto hit:{vec3{4.84f,4.8f,9.f},vec3{0,0,9},vec3{0,lane,9},
                  vec3{4.84f,lane,-12.f},vec3{std::numeric_limits<float>::infinity(),0,0}})
        require(!route.start(w,c,hit)&&!route.active(),"invalid depth hit");
    for(auto& d:w.doors)require(!route.start(w,c,d.sill),"target inside a closed door");
    auto ahead=vec3{4.84f,lane,10.f};
    require(route.start(w,c,ahead),"clear lane");
    auto before=c.eye;
    require(route.direction(w,c,0)==vec2{}&&route.active(),"zero dt advanced route");
    require(glm::length(route.direction(w,c,.016f))>.99f&&before==c.eye,"planner moved eye");
    route.cancel();
    require(!route.active()&&!route.blocked(),"manual cancel");
    require(route.start(w,c,c.feet())&&!route.active(),"clicking at feet");
    c.fly=true;require(!route.start(w,c,ahead),"flying");
    c.fly=false;c.inspecting=true;require(!route.start(w,c,ahead),"inspection");
    c.inspecting=false;c.boat.state=Canoe::Paddling;require(!route.start(w,c,ahead),"aboard");
    c.jump(startView);
    require(route.start(w,c,ahead),"retry after leaving boat");
    c.jump(startView);
    require(route.direction(w,c,.016f)==vec2{}&&!route.active(),"replayed route after jump");

    // Insert a closed gate after planning. Collision remains authoritative.
    World room;
    require(route.start(room,c,ahead),"unobstructed route");
    room.barrier({4.84f,lane+.8f,18.f},{30,1.6f,.16f});
    for(int i=0;i<180&&route.active();++i){
        vec2 v=route.direction(room,c,1.f/60);
        c.yaw=0;
        c.move(room,{v.x,0,-v.y},2.15f/60);
    }
    require(route.blocked()&&!route.active()&&c.eye.z>18.24f,"closed gate did not stop route");
    c.jump(startView);
    require(route.start(room,c,ahead),"target past gate");
    for(int i=0;i<64&&route.active();i++)
        require(route.direction(room,c,.016f)==vec2{},"unreachable route was started");
    require(route.blocked()&&!route.active(),"unbounded path search");
}
struct Trip {
    World& w;
    float dt,base;
    bool sprint,precise=false;
    int frames=0,arrived=0;
    void go(vec2 a,float low,vec2 b,float high){
        Camera c;
        c.eye=w.landing(a,low)+up(eyeHeight);
        auto target=w.landing(b,high);
        require(glm::distance(a,xz(c.eye))<.01f&&glm::distance(b,xz(target))<.01f,
                "incorrect route endpoint");
        auto hit=target;
        hit.y=w.footing(b,target.y);
        PointerWalk route;
        require(route.start(w,c,hit)&&route.active(),"rejected floor");
        require(glm::distance(hit,route.goal())<.005f,"marker not on tread");
        WalkInput stride;
        vec2 last{};
        for(int i=0;i<90/dt&&route.active();i++){
            float time=i*dt;
            // Orbit the camera during the walk. The selected world point
            // and path stay fixed; input still travels through WalkInput.
            c.yaw=51.f*std::sin(2.f*time)+28.f;
            c.pitch=17.f*std::cos(time);
            c.thirdPerson=i%180<90;
            vec2 v=route.direction(w,c,dt);
            require(glm::length(v)<=1.0001f,"invalid input magnitude");
            if(v!=vec2{}&&last!=vec2{})
                require(glm::dot(glm::normalize(v),glm::normalize(last))>std::cos(8.1f*dt),"abrupt turn");
            last=v;
            float angle=glm::radians(c.yaw);
            vec2 right(cosf(angle),sinf(angle)),front(right.y,-right.x);
            vec3 previous=c.feet();
            stride.move(w,c,{glm::dot(v,right),glm::dot(v,front)},base,sprint,precise,dt,false);
            float moved=glm::distance(xz(previous),xz(c.eye));
            require(moved<=dt*base*(precise?.45f:sprint?1.72f:1.f)+.0001f,"speed jump");
            require(w.canStand(xz(c.eye),c.feet().y),"left walking surface");
            require(std::abs(previous.y-c.feet().y)<moved*.85f+.01f,"jumped floors");
            ++frames;
        }
        if(route.active()||route.blocked()||glm::distance(target,c.feet())>.10f){
            std::cerr<<"Stopped at "<<c.eye.x<<","<<c.feet().y<<","<<c.eye.z
                     <<" trying to reach "<<b.x<<","<<target.y<<","<<b.y<<"\n";
            throw std::runtime_error("target not reached");
        }
        ++arrived;
    }
    void replay(){
        go({4.84f,18.8f},lane,{4.84f,4.91f},lane);
        go({4.91f,4.86f},lane,{-3.9f,0},lane);
        go({5.781f,-5.7197f},lane,{13.19f,-5.7197f},lane);
        go({-8.70f,21.671f},4.56f,{-8.70f,13.485f},4.56f);
        for(const auto& tower:{pagoda::north,pagoda::south}){
            vec2 a=tower.point(-.71f,2.18f),b=tower.point(.71f,2.18f);
            go(a,tower.floor(0),b,tower.floor(1));
            go(b,tower.floor(1),a,tower.floor(0));
            go(b,tower.floor(1),tower.point(-2.13f,-3.28f),tower.floor(1));
        }
        for(auto side:{ridge::north,ridge::south}){
            auto q=ridge::ascent(side);
            go(q[0],lane,q[3],ridge::bridge);
            go(q[3],ridge::bridge,q[5],ridge::top);
        }
        // Exercise clicks on real treads (the depth buffer and the
        // walker's continuous eye ramp differ by up to half a riser).
        for(auto& flight:w.steps){
            if(flight.count<2)continue;
            vec2 a=xz(flight.lower)+flight.forward*.12f;
            vec2 b=xz(flight.lower)+flight.forward*(flight.count*flight.run-.10f);
            float low=flight.lower.y,high=low+flight.count*flight.rise;
            if(!w.canStand(a,w.floorAt(a,low))||!w.canStand(b,w.floorAt(b,high)))continue;
            go(a,low,b,high);
            go(b,high,a,low);
        }
        std::cout<<arrived<<" targets at "<<1/dt<<" Hz, "<<frames<<" samples\n";
    }
};
}
int main(){
    try{
        World w;w.build();
        validation(w);
        for(auto& d:w.doors){d.progress=1;d.opening=true;}
        Trip{w,1.f/20,3.4f,true}.replay();
        Trip{w,1.f/24,3.4f,false}.replay();
        Trip{w,1.f/60,2.15f,false}.replay();
        Trip{w,1.f/120,1.2f,false}.replay();
        Trip{w,1.f/60,1.2f,false,true}.replay();
    }catch(const std::exception& ex){
        std::cerr<<ex.what()<<"\n";
        return 1;
    }
}
