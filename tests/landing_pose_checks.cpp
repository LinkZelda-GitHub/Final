#include "traveler.hpp"
#include "traversal.hpp"
#include "walk_input.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace zh;
using Pose=Traveler::Palette;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
vec3 local(const Pose& pose,int joint,vec3 point,vec3 feet){
    return vec3(pose.joints[joint]*vec4(point,1))-feet;
}
void vault(const World& world,Traveler& actor,float hz){
    // The right heel lands just over a projecting eave. A second sheet of
    // tiles is visible through that gap, about 60 cm below the ledge.
    Camera c;
    c.eye=vec3(-5.450910f,3.398419f,18.230684f)+up(eyeHeight);
    c.yaw=c.bodyYaw=-36.096436f;
    c.pitch=-4.f;
    c.thirdPerson=true;
    c.traverse.perched=true;
    WalkInput walk;
    actor.reset(c.feet(),c.bodyYaw);
    bool over=false,landed=false;
    float dt=1.f/hz;
    vec3 chest{},head{};
    for(int i=0;i<int(hz*1.15f);++i){
        TraverseInput in;
        in.axis={0,1};
        in.grip=i==int(hz/12.f);
        if(in.grip)walk.reset();
        TravelEvent event{};
        vec3 oldEye=c.eye;
        if(traverse(c,world,{},in,dt,event))walk.reset();
        else{
            walk.move(world,c,in.axis,2.15f,false,false,dt,true,true);
            trackFoot(c,world,oldEye,dt);
            if(c.traverse.controlling())walk.reset();
        }
        actor.traversal(c,dt);
        auto p=actor.palette();
        vec3 a=local(p,1,{0,1.33f,0},c.feet()),b=local(p,2,{0,1.69f,.026f},c.feet());
        if(over&&c.traverse.phase==Traverse::Walk){
            check(c.traverse.perched&&b.y>1.32f,"lost support at an overlapping eave");
            check(glm::distance(chest,a)<.035f+2.55f*dt&&glm::distance(head,b)<.035f+2.55f*dt,
                  "torso dropped on first grounded frame");
            for(auto sole:actor.soles())check(sole.y>c.feet().y-.096f,"heel fell onto a lower roof");
            landed=true;
            break;
        }
        if(c.traverse.phase==Traverse::Mantle)over=true;
        chest=a;head=b;
    }
    check(landed,"failed to reach the roof in the vault fixture");
}
void ledges(Traveler& actor){
    // A low sill has the same street underneath it. The ends of two
    // moored cargo boats have the river bed beneath the boarding planks.
    for(vec3 feet:{vec3(-18.3904f,1.224f,10.63f),vec3(2.526385f,.3801f,12.748007f),
                   vec3(-2.050727f,.484468f,7.79378f)}){
        for(float yaw:{-179.f,-90.f,-3.97f,55.f,126.f}){
            actor.reset(feet,yaw);
            for(int i=0;i<=8;++i){
                if(i)actor.update(feet,yaw,1/60.f);
                for(vec3 s:actor.soles())
                    check(s.y>=feet.y-.006f&&s.y<feet.y+.042f,"wrong surface at low ledge");
                auto p=actor.palette();
                check(local(p,0,{0,.956f,0},feet).y>.73f,"pelvis below supporting leg");
            }
        }
    }
}
void ridges(const World& world,Traveler& actor){
    // A few centimetres either side of the root there can be another
    // row of tiles above the one carrying the traveller. It must take
    // the load even when the lower sheet is closer to the previous heel.
    auto seam=[&](vec3 p,float yaw){
        actor.reset(p,yaw);
        float highest=-1;
        for(auto sole:actor.soles()){
            vec2 q{sole.x,sole.z};
            for(const auto& sheet:world.nearTiles(q)){
                float top=sheet.at(q);
                if(top>p.y+.25f)continue;
                highest=std::max(highest,top-p.y);
                check(sole.y>=top-.012f,"boot sank through the upper row of tiles");
            }
        }
        check(highest>.105f,"fixture missed the overlapping tiles");
    };
    seam({-4.884313f,6.470150f,47.999840f},57.21f);
    seam({-10.058563f,4.704589f,-.709047f},-68.36f);
    seam({5.838019f,4.525961f,33.414177f},0.f);
}
void hillside(const World& world,Traveler& actor){
    // The approach is level all the way up to the first triangle of
    // grass. The leading toe must see it before the body starts climbing.
    float rise=0;
    for(float x:{-8.68f,-8.60f,-8.52f}){
        vec3 feet(x,1,-52.65f);
        actor.reset(feet,0);
        for(int i=0;i<65;++i){
            feet.z-=.020f;
            feet.y=world.terrainAt({feet.x,feet.z});
            actor.update(feet,0,1/60.f);
            for(auto sole:actor.soles()){
                float h=world.terrainAt({sole.x,sole.z});
                check(h<=sole.y+.016f,"leading toe crossed the hill");
                if(std::abs(feet.y-1)<.0001f)rise=std::max(rise,h-feet.y);
            }
        }
    }
    check(rise>.07f,"fixture missed the transition to grass");
}
void canoeBoards(Traveler& actor){
    // The broad navigation support spans the skiff, but the cushion,
    // short foot brace and inset boards are at three different heights.
    struct Board {float z,low,high;};
    constexpr Board boards[]={{.10f,.236f,.258f},{.48f,.089f,.117f},{-.66f,.173f,.196f}};
    for(bool third:{false,true})for(auto b:boards){
        Camera c;c.thirdPerson=third;
        c.traverse.perched=true;
        vec2 p=c.boat.center+vec2(0,b.z);
        c.eye={p.x,canoeTop(c.boat,p)+eyeHeight,p.y};
        c.bodyYaw=c.yaw=0;
        actor.reset(c.feet(),0);
        actor.traversal(c,0);
        for(int i=0;i<60;++i)actor.traversal(c,1/60.f);
        for(auto sole:actor.soles())
            check(sole.y>=b.low&&sole.y<=b.high,"boot missed its plank in the moored skiff");
    }
}
void catchWall(Traveler& actor){
    World wall;
    wall.barrier({7.5f,5.f,10.f},{.4f,6.f,5.f});
    actor.setWorld(&wall);
    // A diagonal jump can point the outgoing knee almost straight
    // through the new wall. The two solutions for a bent leg must
    // not exchange sides as the character turns to grab the ledge.
    for(float yaw:{-143.f,-112.f,-59.f,-37.f}){
        Camera c;
        c.thirdPerson=true;
        c.bodyYaw=c.yaw=yaw;
        c.eye={8,6,10};
        auto& t=c.traverse;
        t.phase=Traverse::Air;
        t.velocity=c.forward()*3.2f+up(4.f);
        t.altitude=2;
        actor.traversal(c,0);
        auto previous=actor.palette();
        vec3 last=c.feet();
        t.phase=Traverse::Climb;
        t.normal={1,0,0};
        t.grip=last-t.normal*.3f+up(3.4f);
        t.velocity=up(1.45f);
        for(int i=1;i<=22;++i){
            float rise=i*1.45f/60;
            t.cycle=rise/.776f;
            t.reach=3.4f-rise;
            c.eye=t.grip+t.normal*.30f+up(eyeHeight-t.reach);
            actor.traversal(c,1/60.f);
            auto pose=actor.palette();
            for(int j=0;j<2;++j){
                vec3 knee(j?.091f:-.091f,.510f,0);
                vec3 p=local(pose,5+j,knee,c.feet()),before=local(previous,5+j,knee,last);
                check(p.x+.3f>.10f,"knee penetrated a wall before a catch");
                check(glm::distance(p,before)<.19f,"knee switched sides while grabbing a wall");
            }
            previous=pose;
            last=c.feet();
        }
    }
    actor.setWorld(nullptr);
}
void release(Traveler& actor){
    // A descent can end with one boot still resting on the wall. The
    // loaded boot touches the pavement first, then the raised leg unfolds.
    Camera c;
    c.thirdPerson=true;
    auto& t=c.traverse;
    t.phase=Traverse::Climb;
    t.normal={0,0,1};
    t.grip={7,4.55f,10};
    t.reach=t.grip.y-lane;
    t.velocity=-up(1.2f);
    vec3 feet=t.grip+t.normal*.3f-up(t.reach);
    c.eye=feet+up(eyeHeight);
    for(int phase=0;phase<12;++phase){
        t.cycle=phase/12.f;
        actor.traversal(c,0);
        auto prev=actor.palette();
        for(int i=0;i<22;++i){
            actor.update(feet,0,1/60.f);
            auto pose=actor.palette();
            for(int j=0;j<2;++j){
                vec3 ankle(j?.091f:-.091f,.078f,0);
                vec3 step=local(pose,7+j,ankle,feet)-local(prev,7+j,ankle,feet);
                check(glm::length(step)<.12f,"raised boot snapped down on wall release");
            }
            prev=pose;
        }
        for(vec3 s:actor.soles())check(std::abs(s.y-feet.y)<.012f,"boot did not settle after release");
    }
}
}
int main(){
    try{
        World world;
        world.build();
        Traveler actor(Traveler::Output::Palette);
        actor.setWorld(&world);
        for(float hz:{30.f,60.f,144.f})vault(world,actor,hz);
        ledges(actor);
        canoeBoards(actor);
        ridges(world,actor);
        hillside(world,actor);
        catchWall(actor);
        release(actor);
        std::cout<<"Eave, sill, skiff, hillside, wall grab and release checks passed\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
