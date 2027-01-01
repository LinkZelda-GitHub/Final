#include "pointer_walk.hpp"
#include "walk_input.hpp"
#include "traversal.hpp"
#include "pagoda_layout.hpp"
#include "peak.hpp"
#include "ridge_layout.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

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

    // Both ends of a steep triangle support the feet. The player can
    // descend it, but walking uphill would require a climb command.
    World slope;
    slope.terrain.push_back({{20,0},{4,0},{0,4},{lane,8,0},1.f/16.f});
    vec3 bottom{20.1f,1.2f,.5f},top{21,3,.5f};
    c.eye=bottom+up(eyeHeight);
    require(route.start(slope,c,top),"mountain target");
    for(int i=0;i<64&&route.active();i++)
        require(route.direction(slope,c,.016f)==vec2{},"directed walker into a steep bank");
    require(route.blocked(),"walked up steep bank");
    c.eye=top+up(eyeHeight);
    require(route.start(slope,c,bottom)&&route.direction(slope,c,.016f).x<-.95f,
            "downhill path incorrectly rejected");

    // A 14 mm sliver between regular samples is enough to stop a slow
    // stride. A deck over the very same triangle is a different layer.
    World seam;
    seam.terrain.push_back({{20.143f,-8},{.028f,0},{0,16},{lane,.1f,0},1.f/(.028f*16)});
    seam.indexPaths();
    c.eye={20,lane+eyeHeight,0};
    require(route.start(seam,c,{21,lane,0}),"target past seam");
    for(int i=0;i<64&&route.active();i++)
        require(route.direction(seam,c,.016f)==vec2{},"route crossed a sliver of steep ground");
    require(route.blocked(),"unwalkable terrain seam");
    // A horizontal shelf can present the same narrow obstruction even
    // though the slope of its top is zero. Stop before starting the walk.
    seam.terrain.front().y={lane+.42f,0,0};
    seam.indexPaths();
    require(route.start(seam,c,{21,lane,0}),"target past shelf");
    for(int i=0;i<64&&route.active();i++)
        require(route.direction(seam,c,.016f)==vec2{},"route crossed a vertical rock face");
    require(route.blocked()&&!route.active(),"unbounded shelf search");
    seam.terrain.front().y={lane,.1f,0};
    seam.deck({20.5f,1.5f,0},1.4f,1.4f,"covered passage");
    seam.indexPaths();
    c.eye.y=1.5f+eyeHeight;
    require(route.start(seam,c,{21,1.5f,0})&&route.direction(seam,c,.016f).x>.95f,
            "steep soil under a level deck blocked passage");
}
struct Trip {
    World& w;
    float dt,base;
    bool sprint,precise=false;
    int frames=0,arrived=0;
    void go(vec2 a,float low,vec2 b,float high,bool trail=false){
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
            float rise=std::abs(previous.y-c.feet().y);
            if(trail){
                require(rise<.222f&&std::abs(c.feet().y-w.floorAt(xz(c.eye),c.feet().y))<.001f,
                        "left the trail or skipped a ledge");
            }else require(rise<moved*.85f+.01f,"jumped floors");
            ++frames;
        }
        if(route.active()||route.blocked()||glm::distance(target,c.feet())>.068f){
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
        go({-50.11f,-8.32f},peak::summit.y,{-48.20f,-9.61f},peak::summit.y);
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
void trails(World& w){
    struct Path {vec3 from,to;};
    const Path paths[]={
        // An inside cut of 13 mm at either bend can hit the next terrace.
        {{-30.214989f,3.903024f,8.537918f},{-31.859131f,5.409146f,6.868360f}},
        {{-29.898352f,6.258211f,2.835266f},{-35.404781f,9.833855f,3.107653f}},
        // A narrow crossing between rocks falls between two grid columns.
        {{-30.026533f,6.496733f,2.593327f},{-32.408161f,5.683268f,5.490334f}},
        // A hairpin and two oblique uphill approaches beside steep soil.
        {{-35.629162f,11.572382f,-13.650513f},{-33.170200f,10.671673f,-12.330938f}},
        {{-34.261154f,9.692585f,-14.509588f},{-33.795933f,9.518513f,-14.582665f}},
        {{-33.518021f,9.501863f,-14.901697f},{-35.415985f,11.641764f,-13.432251f}},
        // Horizontal proximity alone used to stop the walker one step high.
        {{-35.412453f,11.752376f,-11.411781f},{-34.818882f,11.689666f,-11.873960f}},
        {{13.190482f,1.158f,-42.316910f},{13.527633f,lane,-43.063236f}}
    };
    for(auto trip:{Trip{w,1.f/20,2.15f,false},Trip{w,1.f/60,3.4f,true},
                   Trip{w,1.f/144,1.2f,false,true}})
        for(auto path:paths)
            trip.go(xz(path.from),path.from.y,xz(path.to),path.to.y,true);
    // At minimum walking speed the vertical component of a short step
    // matters, as does recovering from contact with the lip of a rock.
    Trip{w,1.f/20,1.2f,false,true}.go({-34.753876f,-19.395947f},10.327499f,
                                      {-36.236759f,-18.379206f},10.430337f,true);
    Trip{w,1.f/144,1.2f,false,true}.go({-33.638470f,-11.475054f},11.486938f,
                                       {-36.483154f,-16.357574f},11.653779f,true);
}
// Optional, takes longer than the regular route checks. Give the same
// static world to the planner and the character controller. A door or a
// drop can prevent a plan, but an accepted route should run to completion.
void sweep(World& w,int count,int hz,bool open,unsigned seed){
    for(auto& door:w.doors){door.opening=open;door.progress=open?1.f:0.f;}
    std::mt19937 random(seed);
    auto sample=[&](float a,float b){return a+(b-a)*float(random()>>8)/16777216.f;};
    auto supported=[&](vec2 p,float y){
        return w.canStand(p,y)&&ordinaryFoot(w,p,y)&&y>=w.terrainAt(p)-.001f;
    };
    int arrived=0,unreachable=0;
    const float dt=1.f/hz;
    for(int attempt=0;arrived+unreachable<count;++attempt){
        require(attempt<100*count,"not enough legal starts");
        vec2 p{sample(-19,19),sample(-46,46)};
        float y=lane;
        int zone=attempt%10;
        if(zone<3){
            float x=sample(3.85f,7.1f);
            p.x=random()%2?x:-x;
        }else if(zone==5||zone==6)p={sample(-56,-18),sample(-43,16)};
        else if(zone==7){
            const auto& s=w.steps[random()%w.steps.size()];
            float t=sample(-.1f,s.run*s.count+.1f);
            p=xz(s.lower)+s.forward*t+sample(-.45f,.45f)*vec2(-s.forward.y,s.forward.x);
            y=s.height(t,true);
        }else if(zone>=8){
            const auto& deck=w.decks[random()%w.decks.size()];
            vec2 axis(deck.area.c,-deck.area.s);
            float across=sample(-.98f,.98f);
            float along=sample(-.98f,.98f);
            p=deck.area.center+along*axis*deck.area.half.x+across*vec2(-axis.y,axis.x)*deck.area.half.y;
            y=deck.height;
        }
        y=w.floorAt(p,y);
        if(y<.21f||!supported(p,y))continue;
        bool sprint=random()%2;
        float angle=glm::radians(sample(-180,180)),distance=sample(.41f,5.95f);
        vec2 q=p+distance*vec2(sinf(angle),-cosf(angle));
        float h=w.floorAt(q,y);
        if(h<.25f||std::abs(h-y)>.92f*distance||!supported(q,h))continue;
        Camera c;
        c.eye={p.x,y+eyeHeight,p.y};c.thirdPerson=true;
        c.bodyYaw=glm::degrees(angle);c.yaw=0;
        PointerWalk route;
        WalkInput walk;
        require(route.start(w,c,{q.x,w.footing(q,h),q.y}),"rejected valid terrain hit");
        bool moved=false;
        for(int i=0;route.active()&&i<45*hz;++i){
            vec2 v=route.direction(w,c,dt);
            walk.move(w,c,{v.x,-v.y},2.15f,sprint,false,dt,false);
            if(glm::distance(xz(c.eye),p)>.0001f)moved=true;
            require(w.canStand(xz(c.eye),c.feet().y),"walk left supported ground");
        }
        if(route.blocked()&&!moved)++unreachable;
        else if(!route.blocked()&&!route.active()&&glm::distance(c.feet(),vec3(q.x,h,q.y))<=.111f)++arrived;
        else{
            std::cerr.precision(9);
            std::cerr<<"Stuck on route "<<arrived+unreachable<<" at "<<hz<<" Hz, seed "<<seed
                     <<" from "<<p.x<<" "<<y<<" "<<p.y<<" to "<<q.x<<" "<<h<<" "<<q.y<<"\n";
            throw std::runtime_error("planned walk failed to finish");
        }
    }
    std::cout<<hz<<" Hz, seed "<<seed<<(open?", open":", closed")<<" doors, "
             <<arrived<<" arrived, "<<unreachable<<" unreachable"<<std::endl;
    // Catch a planner which avoids all stalls simply by rejecting walks.
    require(arrived*5>count*4,"too many rejected routes");
}
}
int main(int argc,char** argv){
    try{
        World w;w.build();
        if(argc==2&&std::string(argv[1])=="--sweep"){
            for(int hz:{20,30,60,144})sweep(w,3000,hz,true,7281392);
            sweep(w,3000,60,false,7281392);
            sweep(w,5000,30,false,438721);
            sweep(w,5000,60,true,438721);
            sweep(w,5000,20,true,703992);
            return 0;
        }
        require(argc==1,"usage: pointer_checks [--sweep]");
        validation(w);
        for(auto& d:w.doors){d.progress=1;d.opening=true;}
        trails(w);
        Trip{w,1.f/20,3.4f,true}.replay();
        Trip{w,1.f/24,3.4f,false}.replay();
        Trip{w,1.f/60,2.15f,false}.replay();
        Trip{w,1.f/120,1.2f,false}.replay();
        Trip{w,1.f/60,1.2f,false,true}.replay();
        // At high frame rates this diagonal brushes the last 6 mm of
        // the dock clearance before reaching the lane.
        Trip{w,1.f/144,2.15f,false}.go({2.570487f,-15.898695f},.405243f,
                                      {4.071244f,-17.480776f},lane);
    }catch(const std::exception& ex){
        std::cerr<<ex.what()<<"\n";
        return 1;
    }
}
