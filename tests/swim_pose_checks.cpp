#include "traveler.hpp"
#include "traversal.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace zh;
using Pose=Traveler::Palette;
void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
vec3 point(const Pose& p,int joint,vec3 reference){
    return vec3(p.joints[joint]*vec4(reference,1));
}
float mouth(const Pose& p){
    return point(p,2,{0,1.518f,-.106f}).y;
}
float displacement(const Pose& a,const Pose& b){
    float worst=0;
    for(size_t j=0;j<a.joints.size();j++){
        auto r=glm::mat3(b.joints[j])/travelerScale;
        check(std::abs(glm::determinant(r)-1)<.001f,"deformed swim joint");
        auto delta=glm::transpose(glm::mat3(a.joints[j])/travelerScale)*r;
        float cosine=(delta[0][0]+delta[1][1]+delta[2][2]-1.f)*.5f;
        worst=std::max(worst,glm::degrees(acosf(glm::clamp(cosine,-1.f,1.f))));
    }
    return worst;
}
Camera afloat(float speed=0,float yaw=0,vec2 position={0,6}){
    Camera c;
    c.eye={position.x,eyeHeight-floatDepth,position.y};
    c.bodyYaw=c.yaw=yaw;
    c.thirdPerson=true;
    auto& t=c.traverse;
    t.phase=Traverse::Swim;
    t.immersion=floatDepth;
    t.waterDepth=-waterBed(position);
    t.swimBlend=1;
    t.velocity=c.forward()*speed;
    return c;
}
void strokes(Traveler& actor){
    std::vector<Traveler::SkinVertex> hands;
    for(const auto& v:actor.skinVertices())
        if(v.weights.x==13||v.weights.x==14)hands.push_back(v);
    check(!hands.empty(),"missing hand geometry");
    for(float speed:{0.f,.85f,1.62f,2.42f,3.4f}){
        Camera c=afloat(speed);
        actor.reset(c.feet(),c.bodyYaw);
        auto& t=c.traverse;
        float low=1,high=-1,back=-1,front=1,up=0,down=0;
        Pose previous{};
        for(int i=0;i<=144;i++){
            t.age=i/72.f;
            t.cycle=(i%72)/72.f;
            t.stroke=speed>3.f?1.f-t.cycle:0.f;
            actor.traversal(c,i?1/72.f:0.f);
            Pose p=actor.palette();
            if(i)check(displacement(previous,p)<12.f,"stroke snapped at a recovery or wrap");
            previous=p;
            check(mouth(p)>.055f&&mouth(p)<.202f,"head sank or rose out of the water");
            check(actor.wing().v.empty(),"fabric canopy left in the water");
            float center=point(p,1,{0,1.385f,0}).x;
            for(const auto& v:hands){
                int joint=int(v.weights.x);
                vec3 q=point(p,joint,v.position+p.expression.y*v.shift);
                check((joint==13?center-q.x:q.x-center)>.006f,"fingers crossed during recovery");
            }
            auto boots=actor.boots();
            for(int k=0;k<2;k++){
                float s=k?1.f:-1.f;
                auto seam=[&](int a,int b,vec3 pivot){
                    check(glm::distance(point(p,a,pivot),point(p,b,pivot))<.001f,
                          "disconnected joint in swim pose");
                };
                seam(3+k,5+k,{s*.091f,.510f,0});
                seam(5+k,7+k,{s*.091f,.078f,0});
                seam(9+k,11+k,{s*.169f,1.087f,0});
                seam(11+k,13+k,{s*.169f,.834f,0});
                auto fore=vec3(p.joints[11+k][1])/travelerScale;
                auto hand=vec3(p.joints[13+k][1])/travelerScale;
                check(glm::dot(fore,hand)>.73f,"excessive wrist bend on recovery");
                check(!boots[k].planted,"foot locked in deep water");
                vec3 tips=point(p,13+k,{s*.137f,.69f,-.027f});
                low=std::min(low,tips.y);
                high=std::max(high,tips.y);
                float z=point(p,7+k,{s*.091f,.078f,0}).z-c.eye.z;
                back=std::max(back,z);
                front=std::min(front,z);
            }
            float split=point(p,7,{-.091f,.078f,0}).y-point(p,8,{.091f,.078f,0}).y;
            up=std::max(up,split);
            down=std::min(down,split);
            if(i==76){
                c.thirdPerson=false;
                actor.traversal(c,0.f);
                check(displacement(p,actor.palette())<.1f,"changing view reset a filtered stroke");
                check(glm::length(actor.firstPersonLean())<.001f,"camera distorted the stroke");
            }
        }
        check(low<-.116f&&high-low>.088f,"hands did not scull");
        if(speed==0)check(high<-.028f&&up>.12f&&down<-.12f,"idle tread lost its alternating kick");
        if(speed>1.5f)check(high>.006f&&back>.69f&&back-front>.2f,"no reach, recovery or kick");
    }
}
void quay(Traveler& actor){
    World w;
    actor.setWorld(&w);
    constexpr float edge=.185f;
    w.faceBarrier({edge+.5f,-.3f,6.f},{1,4,4});
    for(float d:{.186f,.44f,.81f})for(int yaw=0;yaw<360;yaw+=30){
        Camera c=afloat(2.42f,float(yaw),{edge-d,6});
        actor.reset(c.feet(),c.bodyYaw);
        for(int i=0;i<8;i++){
            c.traverse.cycle=i/8.f;
            actor.traversal(c,i?1/8.f:0.f);
            for(const auto& vertex:actor.mesh().v)
                check(vertex.p.x<edge+.004f,"extended kick or sweeping hand entered a wall");
        }
    }
    actor.setWorld(nullptr);
}
void crossing(Traveler& actor,const World& w,int hz,bool first,bool sprint,float z=6.f){
    Camera c=afloat(0,90,{0,z});
    c.thirdPerson=!first;
    actor.reset(c.feet(),c.bodyYaw);
    actor.traversal(c,0);
    Pose previous=actor.palette();
    bool ford=false,returning=false;
    for(int i=0;i<6*hz;i++){
        TraverseInput input;
        input.axis={0,i>3*hz?-1.f:1.f};
        input.sprint=sprint;
        TravelEvent event{};
        float dt=1.f/hz;
        traverse(c,w,{},input,dt,event);
        actor.traversal(c,dt);
        const auto& t=c.traverse;
        Pose p=actor.palette();
        if(i%5==0&&t.swimming()){
            Camera opposite=c;
            opposite.thirdPerson=!c.thirdPerson;
            actor.traversal(opposite,0);
            check(displacement(p,actor.palette())<.1f,"paused view changed a contact pose");
            actor.traversal(c,0);
        }
        if(t.wading()&&t.swimBlend>.7f)ford=true;
        if(ford&&t.swimming())returning=true;
        check(mouth(p)>t.waterLevel+.035f,"steep underwater slope pulled the head down");
        check(displacement(previous,p)<std::max(30.f,1400.f*dt),"joint flipped while finding the bottom");
        previous=p;
        if(hz==60&&sprint&&i%4==0&&t.inWater()){
            const auto& mesh=actor.mesh();
            for(const auto& v:mesh.v)if(int(v.tint.w)==ActorBoot)
                check(v.p.y>waterBed({v.p.x,v.p.z})-.008f,"boot or knee passed through riverbed");
            // Turning back past a bridge pier used to take the hand through
            // the post even when both the start and end poses were clear.
            vec2 root(c.eye.x,c.eye.z);
            for(const auto& face:w.nearFaces(root)){
                if(!face.area.contains(root,.58f))continue;
                for(const auto& v:mesh.v){
                    if(v.p.y>face.top-.012f||v.p.y<face.bottom+.012f)continue;
                    check(!face.area.contains({v.p.x,v.p.z},-.012f),"body passed through a post");
                }
            }
        }
    }
    check(ford&&returning,"did not cross the shore in both directions");
}
void mooredBoat(Traveler& actor,const World& w){
    Camera c=afloat(0,90,{0,33.428f});
    c.boat.center={1.767f,32};
    actor.reset(c.feet(),c.bodyYaw);
    actor.traversal(c,0);
    bool passed=false;
    for(int i=0;i<150;i++){
        TraverseInput input;
        input.axis={0,1};input.sprint=true;
        TravelEvent event{};
        if(!traverse(c,w,{},input,1/60.f,event))break;
        actor.traversal(c,1/60.f);
        if(!c.traverse.wading()||i%2)continue;
        passed=true;
        for(const auto& v:actor.mesh().v)if(v.p.y>-.08f)
            check(v.p.y>canoeTop(c.boat,{v.p.x,v.p.z}),"sleeve crossed the gunwale");
    }
    check(passed,"boat test did not reach shallows");
}
void shallowCut(Traveler& actor){
    Camera c;
    c.eye={2.82f,eyeHeight+waterBed({2.82f,6}),6};
    c.bodyYaw=c.yaw=90;
    c.thirdPerson=true;
    c.traverse.immersion=-c.feet().y;
    actor.reset(c.feet(),c.bodyYaw);
    actor.traversal(c,0);
    auto explicitReset=actor.palette();
    actor.reset({0,0,0},0);
    actor.traversal(c,0);
    check(displacement(explicitReset,actor.palette())<.1f,"camera cut reset the wading pose");
}
void hillside(Traveler& actor,const World& w){
    // When a long uphill step pins the rear heel down, the bent front
    // knee can be the first part of the outfit to touch the ground.
    Camera c;
    c.thirdPerson=true;
    c.bodyYaw=c.yaw=270;
    int samples=0;
    for(int i=-30;i<=30;i++){
        vec2 p(-35.f-i*.024f,-30.f);
        float y=w.terrainAt(p);
        if(y<=0||!w.canStand(p,y))continue;
        c.eye={p.x,y+eyeHeight,p.y};
        if(!samples)actor.reset(c.feet(),c.bodyYaw);
        actor.traversal(c,samples++?1/60.f:0.f);
        if(i%2)continue;
        for(const auto& v:actor.mesh().v)if(int(v.tint.w)==ActorBoot)
            check(v.p.y>w.terrainAt({v.p.x,v.p.z})-.009f,"knee armour crossed the hillside");
    }
    check(samples>32,"hillside missing");
}
void entry(Traveler& actor,const World& w,vec2 position,bool deep){
    Camera c;
    c.eye={position.x,eyeHeight+2.6f,position.y};
    c.thirdPerson=true;
    auto& t=c.traverse;
    t.phase=Traverse::Air;
    t.velocity=vec3(0,-4,0);
    actor.reset(c.feet(),c.bodyYaw);
    actor.traversal(c,0);
    Pose previous=actor.palette();
    for(int i=0;i<120;i++){
        TravelEvent event{};
        traverse(c,w,{},{},1/60.f,event);
        actor.traversal(c,1/60.f);
        Pose p=actor.palette();
        check(displacement(previous,p)<28.f,"limb snapped on entering water");
        previous=p;
        if(t.inWater())check(mouth(p)>t.waterLevel+.035f,"mouth submerged on entry");
    }
    check(deep?t.swimming():t.wading(),"incorrect entry pose");
}
}
int main(){
    try{
        Traveler actor(Traveler::Output::Palette);
        strokes(actor);
        quay(actor);
        World w;
        w.build();
        actor.setWorld(&w);
        for(int hz:{20,60,144})for(bool first:{false,true})for(bool sprint:{false,true})
            crossing(actor,w,hz,first,sprint);
        crossing(actor,w,60,true,true,26.06f);
        crossing(actor,w,60,true,true,-18.22f);
        mooredBoat(actor,w);
        shallowCut(actor);
        hillside(actor,w);
        entry(actor,w,{0,6},true);
        entry(actor,w,{3.26f,6},false);
        entry(actor,w,pondCenter,false);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
