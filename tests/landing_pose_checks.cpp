#include "canoe.hpp"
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
enum class Trip { Walk, Sprint, Careful, Side, Back, Pause, Turn, Reverse, Pivot };
void stairTrip(const World& world,Traveler& actor,const StairRun& s,float hz,float sign,Trip trip){
    // Use the actual input ramp and rendered skeleton together. Testing
    // either in isolation missed skipped treads after a running approach.
    bool sprint=trip==Trip::Sprint,slow=trip==Trip::Careful;
    bool side=trip==Trip::Side,back=trip==Trip::Back,turn=trip==Trip::Turn;
    bool stop=trip==Trip::Pause||turn;
    bool pivot=trip==Trip::Pivot,reverse=trip==Trip::Reverse||pivot,returning=false;
    bool straight=!side&&!back&&!stop&&!reverse;
    float dt=1.f/hz,length=s.run*s.count;
    float approach=sprint?.62f:.23f;
    float from=sign>0?-approach:length+approach;
    vec2 start=vec2(s.lower.x,s.lower.z)+from*s.forward,dir=sign*s.forward;
    Camera c;
    c.eye={start.x,eyeHeight+s.height(from,true),start.y};
    c.yaw=c.bodyYaw=glm::degrees(atan2f(dir.x,-dir.y))-(side?90.f:back?180.f:0.f);
    c.thirdPerson=!side&&!back;
    WalkInput input;
    actor.reset(c.feet(),c.bodyYaw);
    auto previous=actor.boots();
    float a=from,pause=-1,oldHeight=0,oldKnee[2]={};
    float low=1,high=0,left=1,right=-1,roll=0;
    int contacts=0,last=-1,board=0,flat=0;
    float yaw=c.yaw;
    for(int k=0;k<18*hz;++k){
        if(stop&&pause<0&&sign*(a-length*.5f)>-.2f*s.run)pause=0;
        bool still=stop&&pause>=0&&(turn||pause<.61f);
        if(turn&&still)c.bodyYaw=c.yaw=yaw+170.f*glm::smoothstep(.61f,1.06f,pause);
        // Reverse without ever releasing movement. The airborne foot
        // must turn back with the torso instead of chasing its old goal.
        if(reverse&&!returning&&sign*(a-length*.5f)>=0){
            returning=true;
            if(pivot)pause=0;
        }
        // Keep forward held as the camera swings through a half-turn.
        if(pivot&&returning)c.yaw=yaw+180.f*glm::smoothstep(0.f,.23f,pause);
        vec2 walk=side?vec2(1,0):vec2(0,back||(returning&&!pivot)?-1:1);
        vec3 prior=c.eye;
        input.move(world,c,still?vec2{}:walk,2.15f,sprint,slow,dt,true,true);
        trackFoot(c,world,prior,dt);
        actor.traversal(c,dt);
        vec3 feet=c.feet();
        a=s.local({feet.x,feet.z}).y;
        auto pose=actor.palette();
        auto boots=actor.boots();
        float height=local(pose,0,{0,.956f,0},feet).y;
        if(a>.05f&&a<length-.05f){
            check(height>.68f,"pelvis collapsed between treads");
            check(std::min(boots[0].clearance,boots[1].clearance)<.017f,"both feet above stairs");
        }
        if(still&&((pause>.46f&&pause<.60f)||pause>2.24f)){
            for(int i:{0,1})
                check(boots[i].planted&&glm::distance(boots[i].center,previous[i].center)<.003f,
                      "feet still moving after a stop");
        }
        if(straight&&a>.62f&&a<length-.62f){
            float cadence=glm::dot(dir,vec2(c.eye.x-prior.x,c.eye.z-prior.z))*hz/s.run;
            check(cadence>(slow?1.f:sprint?2.6f:1.78f)&&cadence<(slow?1.36f:sprint?3.2f:2.28f),
                  "wrong stair cadence");
            low=std::min(low,height);high=std::max(high,height);
            vec3 wrist=local(pose,13,{-.169f,.834f,0},feet);
            float swing=glm::dot(dir,vec2(wrist.x,wrist.z));
            left=std::min(left,swing);right=std::max(right,swing);
            if(oldHeight!=0)check(sign*(feet.y+height-oldHeight)>-.04f*dt,"reversed vertical weight transfer");
            for(int i:{0,1}){
                float x=i?.091f:-.091f;
                vec3 hip=local(pose,0,{x,.956f,0},feet);
                vec3 knee=local(pose,5+i,{x,.51f,0},feet);
                vec3 ankle=local(pose,7+i,{x,.078f,0},feet);
                float cosine=glm::dot(glm::normalize(hip-knee),glm::normalize(knee-ankle));
                float bend=glm::degrees(acosf(glm::clamp(cosine,-1.f,1.f)));
                check(bend>16.f&&bend<112.f,"locked or folded knee");
                if(oldHeight!=0)check(std::abs(bend-oldKnee[i])*hz<(sprint?805.f:595.f),"knee snapped");
                oldKnee[i]=bend;
                if(boots[i].planted&&previous[i].planted){
                    vec3 shift=boots[i].center-previous[i].center;
                    check(glm::length(vec2(shift.x,shift.z))<.003f,"stance foot slipped");
                }
                if(boots[i].planted&&!previous[i].planted){
                    int n=int(roundf((boots[i].center.y-s.lower.y)/s.rise));
                    check(last<0||(i!=last&&n-board==sign),"wrong foot or skipped tread");
                    board=n;last=i;++contacts;
                }
                vec3 heel=local(pose,7+i,{x,0,.03f},feet);
                vec3 toe=local(pose,7+i,{x,0,-.128f},feet);
                if(boots[i].planted&&std::abs(heel.y-toe.y)<.004f)++flat;
                // Uphill the heel rises at take-off. Downhill it is
                // still off the tread at the first forefoot contact.
                if(boots[i].planted!=previous[i].planted&&boots[i].planted==(sign<0))
                    roll=std::max(roll,heel.y-toe.y);
            }
            oldHeight=height+feet.y;
        }
        previous=boots;
        if(pause>=0)pause+=dt;
        if(turn&&pause>2.47f)break;
        if(returning&&(sign>0?a<=0:a>=length))return;
        if(sign>0?a>=length:a<=0)break;
    }
    if(turn){check(pause>2.46f,"missed turn on stairs");return;}
    check(!reverse,"did not complete stair reversal");
    check(sign>0?a>=length:a<=0,"could not finish staircase");
    if(straight){
        check(contacts>=4&&high-low<.055f,"uneven support or head bob on stairs");
        check(right-left>.19f&&roll>.012f&&flat>=contacts,"rigid wrists or ankles on stairs");
    }
}
void stairs(const World& world,Traveler& actor){
    const StairRun *wood=nullptr,*tower=nullptr,*stone=nullptr;
    for(const auto& s:world.steps){
        if(!wood&&s.build==StairRun::Timber&&s.count>=13)wood=&s;
        if(!tower&&s.build==StairRun::Timber&&s.lower.y>17)tower=&s;
        if(!stone&&s.run>.35f&&s.count>=12)stone=&s;
    }
    check(wood&&tower&&stone,"missing stairs for movement tests");
    for(auto s:{wood,tower,stone})for(float sign:{1.f,-1.f}){
        for(float hz:{20.f,60.f,144.f})for(auto trip:{Trip::Walk,Trip::Sprint,Trip::Careful,Trip::Pivot})
            stairTrip(world,actor,*s,hz,sign,trip);
        for(auto trip:{Trip::Side,Trip::Back,Trip::Pause,Trip::Turn,Trip::Reverse})
            stairTrip(world,actor,*s,60,sign,trip);
    }
}
void canoeBoards(Traveler& actor){
    // The collision envelope spans the skiff. Use the rendered cross
    // planks to check the lower heel boards and the narrow brace.
    auto hull=canoeMesh();
    auto top=[&](float z){
        float height=-1;
        for(size_t i=0;i<hull.idx.size();i+=3){
            vec3 a=hull.v[hull.idx[i]].p,b=hull.v[hull.idx[i+1]].p,c=hull.v[hull.idx[i+2]].p;
            if(a.y!=b.y||a.y!=c.y)continue;
            vec3 lo=glm::min(a,glm::min(b,c)),hi=glm::max(a,glm::max(b,c));
            if(lo.x<-.1f&&hi.x>.1f&&lo.z<z&&hi.z>z)height=std::max(height,a.y);
        }
        check(height>0,"missing board in canoe mesh");
        return height;
    };
    struct Board {float z,low,high,yaw=0;};
    const Board boards[]={{.10f,.236f,.258f},{.48f,.089f,.117f},
                          {-.66f,top(-.707f),.196f},{-.49f,top(-.52f),.098f,90.f}};
    for(bool third:{false,true})for(auto b:boards){
        Camera c;c.thirdPerson=third;
        c.traverse.perched=true;
        vec2 p=c.boat.center+vec2(0,b.z);
        c.eye={p.x,canoeTop(c.boat,p)+eyeHeight,p.y};
        c.bodyYaw=c.yaw=b.yaw;
        actor.reset(c.feet(),c.yaw);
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
        stairs(world,actor);
        catchWall(actor);
        release(actor);
        std::cout<<"Eave, sill, skiff, hillside, stairs, wall grab and release checks passed\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
