#include "bell.hpp"
#include "canoe.hpp"
#include "camera_rig.hpp"
#include "guide.hpp"
#include "traveler.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace zh;

namespace {
void require(bool valid,const char* why){
    if(!valid)throw std::runtime_error(why);
}
vec2 flat(vec3 p){return {p.x,p.z};}
constexpr float dt=1.f/60.f;
void setOut(Camera& c,vec2 p,float yaw){
    c=Camera{};
    c.eye={p.x,1.068f,p.y};
    c.thirdPerson=true;
    auto& b=c.boat;
    b.state=Canoe::Paddling;
    b.weight=1;
    b.center=p;
    b.yaw=c.bodyYaw=c.yaw=yaw;
}
void piersAndRecall(const World& w){
    Camera c;
    auto& b=c.boat;
    for(int i=0;i<int(piers.size());i++){
        const Pier& dock=piers[i];
        auto land=dock.shore();
        require(navigable(w,dock.berth(),0),"blocked berth");
        require(w.canStand(land,w.floorAt(land,lane)),"blocked landing");
        c.eye={dock.side*4.12f,lane+eyeHeight,dock.z-.61f};
        c.yaw=c.bodyYaw=-dock.side*90;
        require(nearbyPier(c)==i,"hidden landing");
        vec3 start=c.eye;
        require(usePier(c,w)&&b.state==Canoe::Calling,"call at another pier");
        require(!usePier(c,w),"should not recall mid-trip");
        for(int n=0;n<=1200&&b.state==Canoe::Calling;n++){
            paddle(c,w,{},dt,false);
            require(navigable(w,b.center,b.yaw),"recall crosses obstruction");
            require(c.eye==start,"recall displaced walker");
        }
        require(b.state==Canoe::Moored&&glm::distance(b.center,dock.berth())<.002f,"missing canoe");
        require(usePier(c,w)&&b.state==Canoe::Boarding,"failed to board");
        for(int n=0;n<180&&b.state!=Canoe::Paddling;n++){
            vec3 prev=c.eye;
            paddle(c,w,{},dt,false);
            require(glm::length(c.eye-prev)<.102f,"jump onto boat");
            require(!c.fly&&!c.tour&&b.active(),"left boarding sequence");
        }
        require(b.seated()&&b.state==Canoe::Paddling&&nearbyPier(c)==i,"boat state");
        // One unsteered forward or reverse launch must clear even the
        // short reach between Peach Landing and the fruit merchant.
        for(float stroke:{-1.f,1.f}){
            auto launch=c;
            auto& vessel=launch.boat;
            float start=vessel.center.y;
            float direction=-stroke*vessel.forward().y;
            float room=43.19f+direction*start;
            float far=std::min(10.f,room);
            for(int f=0;f<520;f++){
                paddle(launch,w,{0,stroke},dt,true);
                require(navigable(w,vessel.center,vessel.yaw),"hit object casting off");
                if((start-vessel.center.y)*direction>=far)break;
            }
            require((start-vessel.center.y)*direction>=far-.07f,"blocked on first stroke");
        }
        c.perspective(w,true);
        c.inspect();
        require(c.following()&&!c.inspecting,"invalid portrait in boat");
        c.perspective(w,false);
        require(!c.following()&&b.active(),"switch to first person");
        // Approach at an angle from the centre instead of stepping directly back.
        setOut(c,{dock.side*.44f,dock.z+.31f},i%2?174.f:12.f);
        require(nearbyPier(c)==i&&usePier(c,w),"cannot moor at selected side");
        for(int n=0;n<196&&b.active();n++){
            vec3 prev=c.eye;
            paddle(c,w,{1,1},dt,true);
            require(navigable(w,b.center,b.yaw),"swept through pier");
            require(glm::distance(c.eye,prev)<.081f,"jump from boat");
        }
        require(!b.active()&&!b.seated()&&glm::distance(flat(c.eye),land)<.004f,"landing position");
        require(w.canStand(land,c.feet().y)&&!c.traverse.inWater()&&
                std::abs(c.feet().y-w.floorAt(land,ground(land)))<.001f,"unstable first tread");
        c.yaw=dock.side*90;
        for(int n=0;n<40;n++)c.move(w,{0,0,1},.043f);
        require(c.eye.x*dock.side>4.25f&&std::abs(c.feet().y-lane)<.014f,"cannot walk up quay");
    }
    c.eye={4.24f,lane+eyeHeight,9.8f};
    require(nearbyPier(c)<0,"phantom east market pier");
    setOut(c,{0,2},0);
    require(!usePier(c,w),"disembark in open water");
    c.toggleTour(w);
    require(!b.active()&&c.tour,"tour retains boat");
    setOut(c,{0,2},0);c.jump(startView);
    require(!b.active()&&!b.seated(),"jump retains boat");
    setOut(c,{0,2},0);c.toggleFlight(w);
    require(!b.active()&&c.fly,"flight retains boat");
    c.toggleFlight(w);
    require(c.traverse.swimming()&&flat(c.eye)==vec2(0,2)&&!b.active(),
            "flying off the canoe did not restore swimming at the current position");
}
void passage(const World& w){
    Camera c;auto& b=c.boat;
    CameraRig rig(w);
    Options opt;
    float time=0,boomStep=0;
    int samples=0;
    for(float sign:{-1.f,1.f}){
        setOut(c,{0,-sign*42.f},sign<0?0.f:180.f);
        ++c.relocation;
        c.pitch=-4.f;
        float oldArm=0;
        for(int n=0;n<1390;n++){
            paddle(c,w,{0,1},dt,true);
            require(navigable(w,b.center,b.yaw),"unpassable bridge");
            auto lens=rig.evaluate(c,opt,time,16.f/9);
            require(lens.view.eye.y>.265f&&lens.view.eye.y<3.6f,"submerged camera");
            if(n>0)boomStep=std::max(boomStep,std::abs(lens.arm-oldArm));
            oldArm=lens.arm;
            ++samples;time+=dt;
        }
        require(sign*b.center.y>43.15f&&sign*b.center.y<43.27f,"end gate");
        paddle(c,w,{0,-1},.05f,false);
        require(b.speed<0,"cannot reverse at end gate");
        for(int i=0;i<60;i++)paddle(c,w,{},dt,false);
        require(b.speed==0,"perpetual drift");
    }
    std::cout<<samples<<" bridge frames. Largest boom change "<<boomStep<<" m\n";
    require(boomStep<.07f,"camera snapped at a bridge");
    setOut(c,{0,0},0);
    std::mt19937 gen(542);
    std::uniform_int_distribution<int> axis(-1,1);
    for(int n=0;n<1700;n++){
        vec2 intent{axis(gen),axis(gen)};
        for(int t=0;t<12;t++){
            paddle(c,w,intent,.036f,n%3);
            require(navigable(w,b.center,b.yaw),"steered into scenery");
            require(glm::distance(flat(c.eye),b.center)<.001f,"detached eye");
        }
    }
}
void contact(const World& w){
    Traveler rig(Traveler::Output::Palette);
    rig.setWorld(&w);
    Camera c;
    float error=0,high=0;
    for(float yaw:{0.f,127.f,-73.f})for(float z:{-28.f,4.f})for(int i=0;i<120;i++){
        setOut(c,{0,z},yaw);
        c.boat.cycle=i*PI/60.f;
        c.boat.drive=1.f;
        float t=i/60.f;
        auto p=rowingPose(c.boat,t);
        rig.row(p.seat,yaw,p.left,p.right,p.reach,p.lean,t);
        auto pose=rig.palette();
        for(int side:{0,1}){
            vec3 hand=pose.joints[13+side]*vec4(side?.137f:-.137f,.751f,-.005f,1);
            error=std::max(error,glm::distance(hand,side?p.right:p.left));
        }
        if(yaw==0.f&&z<0&&i%5==0)for(auto& v:rig.mesh().v)high=std::max(high,v.p.y);
    }
    std::cout<<"Grip separation error "<<error<<" m, seated top "<<high<<" m\n";
    require(error<.002f&&high<1.15f,"rowing contact");
    for(float yaw:{-90.f,90.f,178.f}){
        vec3 pier(2.68f,.46f,32.f);
        for(int i=0;i<=100;i++){
            Canoe b;b.weight=i*.01f;
            auto p=rowingPose(b,3);
            rig.row(p.seat,0,p.left,p.right,0,p.lean,3,pier,b.weight,yaw);
            for(auto& t:rig.palette().joints)
                require(std::abs(glm::determinant(glm::mat3(t))-travelerScale*sq(travelerScale))<.001f,
                        "non-rigid boarding pose");
        }
    }
}
void bladeForces(const World& w){
    // Integrate at the contact solver's own step. A visible frame can
    // contain both the end of a pull and the start of a dry recovery.
    constexpr int rate=120;
    constexpr float step=1.f/rate;
    for(auto command:{vec2(1,0),vec2(1,1),vec2(-1,0),vec2(.45f,0)}){
        Camera c;
        setOut(c,{0,12},0);
        auto& b=c.boat;
        float direction=glm::sign(command.x);
        float slip=0,load=0,wet=0;
        int recoveries[2]{},gains[2]{};
        auto previous=rowingPose(b,0);
        for(int i=1;i<=6*rate;i++){
            auto trails=b.blade.eddies;
            float speed=b.speed;
            paddle(c,w,{0,command.x},step,command.y!=0);
            auto p=rowingPose(b,i*step);
            vec3 shaft=p.oar[0];
            float side=shaft.y>0?-1.f:1.f;
            vec3 tip=vec3(p.oar[3])+1.094f*side*shaft;
            if(tip.y>.001f)require(p.dip.z==0&&b.blade.load==0,"dry blade added thrust");
            if(i>2*rate&&tip.y<-.015f)wet++;
            if((b.speed-speed)*direction>.0001f){
                // Measure against the river using the actual rendered
                // shaft, one metre from the midpoint of the paddle.
                vec3 blade=vec3(p.oar[3])+side*shaft;
                vec3 old=vec3(previous.oar[3])+side*vec3(previous.oar[0]);
                float drift=glm::dot(flat(blade-old),b.forward())*direction/step;
                require(p.dip.z>0&&drift<.045f,"acceleration while dragging blade forward");
                if(i>2*rate){
                    ++gains[side>0];
                    slip+=std::abs(drift*b.blade.load);
                    load+=std::abs(b.blade.load);
                }
            }
            for(int j:{0,1}){
                vec4 mark=b.blade.eddies[j];
                if(mark.w<=0)continue;
                if(mark.z==0){
                    require(glm::distance(vec2(mark),vec2(previous.dip))<.032f,"eddy at wrong blade");
                    recoveries[j]++;
                }else require(vec2(mark)==vec2(trails[j]),"wake moved with the hull");
            }
            previous=p;
        }
        require(gains[0]>24&&gains[1]>24&&recoveries[0]>1&&recoveries[1]>1,"missing stroke");
        require(wet>rate*1.8f&&wet<rate*2.8f,"missing catch or recovery");
        require(slip/load<.83f,"excessive blade slip");
        std::cout<<"Power-weighted slip "<<slip/load<<" m/s, wet "<<wet/(4*rate)<<"\n";
        for(int i=0;i<rate*2;i++)paddle(c,w,{},step,false);
        require(b.drive==0&&b.blade.load==0&&b.blade.eddies[0].w==0&&b.blade.eddies[1].w==0,
                "water effect lasted past the recovery");
    }
}
// The local hand axis is offset from the grip. Measure the player at
// the actual elbow, wrist and palm instead of comparing mesh axes.
template<class Pose>float wristFlex(const Pose& joints,int side){
    float s=side?1.f:-1.f;
    vec3 palm=joints[13+side]*vec4(s*.137f,.751f,-.005f,1);
    vec3 wrist=joints[13+side]*vec4(s*.169f,.834f,0,1);
    vec3 elbow=joints[11+side]*vec4(s*.169f,1.087f,0,1);
    float along=glm::dot(glm::normalize(wrist-palm),glm::normalize(elbow-wrist));
    return acosf(glm::clamp(along,-1.f,1.f));
}
void seatedPosture(const World& w){
    Traveler rig(Traveler::Output::Palette);
    rig.setWorld(&w);
    const auto skin=rig.skinVertices();
    auto paddleHead=paddleMesh(),hull=canoeMesh();
    // Take the actual heights of the heel boards and front foot brace.
    auto support=[&](float z){
        float level=-1;
        for(size_t i=0;i<hull.idx.size();i+=3){
            vec3 a=hull.v[hull.idx[i]].p;
            vec3 b=hull.v[hull.idx[i+1]].p;
            vec3 c=hull.v[hull.idx[i+2]].p;
            if(a.y!=b.y||a.y!=c.y)continue;
            vec3 lo=glm::min(a,glm::min(b,c)),hi=glm::max(a,glm::max(b,c));
            if(lo.z<z&&hi.z>z&&lo.x<-.1f&&hi.x>.1f)level=std::max(level,a.y);
        }
        return level;
    };
    float heel=support(-.51f),toe=support(-.7f);
    float clearance=1,headroom=1,contact=0,wristBend=0;
    Camera c;
    // Reach, sweep and back paddle on open water and by the beams.
    for(float z:{4.f,-28.f,27.f})for(int stroke:{0,1,2,3}){
        setOut(c,{stroke==3?1.38f:0.f,z},0);
        auto& b=c.boat;
        b.bankSide=stroke==3?1.f:0.f;
        b.drive=1;
        b.blade.pull=stroke==1?-1.f:stroke==2?0.f:1.f;
        b.blade.sweep=stroke==2?1.f:0.f;
        for(int i=0;i<60;i++){
            b.cycle=2*PI*i/60.f;
            auto p=rowingPose(b,i*dt);
            rig.row(p.seat,b.yaw,p.left,p.right,p.reach,p.lean,i*dt);
            const auto& joints=rig.palette().joints;
            for(int side:{0,1}){
                vec3 grip=joints[13+side]*vec4(side?.137f:-.137f,.751f,-.005f,1);
                require(glm::distance(grip,side?p.right:p.left)<.002f,"lost the grip in a sweep");
                wristBend=std::max(wristBend,wristFlex(joints,side));
            }
            if(z!=4)for(auto& v:paddleHead.v){
                vec3 point=p.oar*vec4(v.p,1);
                headroom=std::min(headroom,underpass(flat(point))-point.y);
            }
            if(i%5)continue;
            float rear[2]{1,1},front[2]{1,1};
            for(auto& v:skin){
                int joint=int(v.weights.x);
                if(joint==13||joint==14)continue;
                vec4 q(v.position,1);
                vec3 point=glm::mix(joints[joint]*q,joints[int(v.weights.y)]*q,v.weights.z);
                vec3 local=glm::transpose(glm::mat3(p.oar))*(point-vec3(p.oar[3]));
                if(std::abs(local.x)<.69f)
                    clearance=std::min(clearance,glm::length(vec2(local.y,local.z))-.0166f);
                if(joint==7||joint==8){
                    vec3 boot=glm::transpose(glm::mat3(p.hull))*(point-vec3(p.hull[3]));
                    if(boot.z<-.68f)front[joint-7]=std::min(front[joint-7],boot.y);
                    else rear[joint-7]=std::min(rear[joint-7],boot.y);
                }
            }
            for(int side:{0,1})
                contact=std::max({contact,std::abs(front[side]-toe),std::abs(rear[side]-heel)});
        }
    }
    require(clearance>.003f&&headroom>.004f,"shaft or blade strikes clothing or bridge");
    require(contact<.002f,"boots slipping off the brace");
    require(wristBend<glm::radians(58.f),"wrist folded against paddle on exit");
    std::cout<<"Minimum shaft gap "<<clearance<<" m, beam gap "<<headroom
             <<" m, footrest error "<<contact<<" m, wrist bend "<<glm::degrees(wristBend)<<" deg\n";
}
void changesOfStroke(const World& w){
    Camera c;
    setOut(c,{0,12},0);
    auto& b=c.boat;
    Traveler rig(Traveler::Output::Palette);
    rig.setWorld(&w);
    auto rest=rowingPose(b,-dt);
    rig.row(rest.seat,b.yaw,rest.left,rest.right,rest.reach,rest.lean,-dt);
    auto old=rig.palette().joints;
    float time=0,worst=0;
    for(auto move:{vec3(0,1,82),vec3(0,-1,79),vec3(1,0,24),vec3(-1,0,35),
                   vec3(-.14f,1,31),vec3(0,-1,14),vec3(.4f,0,22),vec3(0,0,70)}){
        for(int frame=0;frame<int(move.z);frame++){
            paddle(c,w,vec2(move),dt,false);
            auto p=rowingPose(b,time);
            rig.row(p.seat,b.yaw,p.left,p.right,p.reach,p.lean,time);
            auto joints=rig.palette().joints;
            for(int j=0;j<15;j++){
                glm::mat3 r=glm::mat3(joints[j])*glm::transpose(glm::mat3(old[j]))/sq(travelerScale);
                float step=acosf(glm::clamp(.5f*(r[0][0]+r[1][1]+r[2][2]-1),-1.f,1.f));
                worst=std::max(worst,step);
            }
            old=joints;
            time+=dt;
        }
        if(move.y<0&&move.z>60)require(b.speed<-.7f,"never entered reverse");
    }
    require(worst<glm::radians(17.f),"arm jerked at the catch, brake or change of stroke");
    // Keeping the key down against a closed gate must not leave the
    // character bobbing in place. A turning stroke can still free it.
    for(float sign:{-1.f,1.f}){
        setOut(c,{0,sign*42.f},0);
        for(int i=0;i<270;i++)paddle(c,w,{0,-sign},dt,false);
        vec2 rest=b.center;
        for(int i=0;i<30;i++){
            paddle(c,w,{0,-sign},dt,false);
            require(glm::distance(rest,b.center)<.0001f&&b.drive==0&&b.blade.load==0&&
                    rowingPose(b,i*dt).dip.z==0,"paddling into a closed gate");
        }
        require(b.blockedEnd()==-sign,"gate should indicate bow or stern");
        paddle(c,w,{},dt,false);
        require(!b.blockedEnd(),"released stroke retained the gate cue");
        for(int i=0;i<10;i++)paddle(c,w,{0,-sign},dt,false);
        require(!b.blockedEnd(),"gate cue on a momentary bump");
        for(int i=0;i<40;i++)paddle(c,w,{1,0},dt,false);
        require(b.yaw>12&&navigable(w,b.center,b.yaw),"unable to turn away from gate");
    }
    std::cout<<"Largest change of stroke at 60 Hz "<<glm::degrees(worst)<<" deg\n";
}
void inertia(const World& w){
    for(bool sprint:{false,true}){
        float reference=0;
        for(int rate:{20,24,60,144}){
            float step=1.f/rate;
            Camera c;setOut(c,{0,25},0);
            for(int i=0;i<3*rate;i++)paddle(c,w,{0,1},step,sprint);
            auto launch=c;
            auto& b=c.boat;
            float cruising=b.speed;
            require(std::abs(cruising-(sprint?3.91f:2.22f))<.09f,"stroke speed");
            for(int i=0;i<5*rate;i++){
                float previous=b.speed;
                paddle(c,w,{},step,false);
                require(b.speed>=0&&b.speed<=previous,"drag added energy");
                if(i==rate-1)require(b.speed>.3f*cruising&&b.drive<.02f,"coast cut short");
            }
            float distance=launch.boat.center.y-b.center.y;
            require(b.speed==0&&distance>.9f*cruising&&distance<1.1f*cruising,"coasting range");
            if(reference>0)require(std::abs(reference-distance)<.014f,"frame-dependent glide");
            reference=distance;
            c=launch;
            int stroke=0;
            while(b.speed>0&&stroke<rate){
                paddle(c,w,{0,-1},step,false);
                ++stroke;
            }
            float stop=launch.boat.center.y-b.center.y;
            require(b.speed<=0&&stroke*step>.42f&&stop>.19f*distance&&stop<.41f*distance,
                    "reverse stroke should brake before changing direction");
            setOut(c,{0,-3},0);
            b.speed=cruising;
            for(int i=0;i<rate/2;i++)paddle(c,w,{1,0},step,false);
            float angle=b.yaw,spin=b.turnRate;
            require(angle>20&&angle<29&&b.drift<-.32f,"turn lost lateral momentum");
            for(int i=0;i<rate;i++)paddle(c,w,{},step,false);
            require(b.yaw>angle+14&&b.yaw<angle+23&&std::abs(b.turnRate)<.08f*spin&&
                    std::abs(b.drift)<.13f,"turn damping");
            if(rate==60)std::cout<<"At "<<cruising<<" m/s, coasting "<<distance<<" m, braking "
                <<stop<<" m in "<<stroke*step<<" s. Turn "<<angle<<" + "<<b.yaw-angle<<" deg\n";
        }
    }
    // A half-strength turn in place still has to put both blades in
    // the water. The wake origin must lie on the shaft at water level.
    Camera c;setOut(c,{0,-3},0);
    bool port=false,starboard=false;
    for(int i=0;i<4*60;i++){
        paddle(c,w,{.5f,0},dt,false);
        auto r=rowingPose(c.boat,i*dt);
        if(r.dip.z<=0)continue;
        vec3 hit(r.dip.x,0,r.dip.y),arm=hit-vec3(r.oar[3]);
        require(glm::length(glm::cross(arm,vec3(r.oar[0])))<.0001f&&glm::length(arm)<1.095f,
                "wake detached from blade");
        if(r.oar[0].y>0)port=true;else starboard=true;
    }
    require(port&&starboard,"steering stroke misses surface");
}
void mooring(const World& w){
    struct Entry {
        int pier;
        vec2 center;
        float yaw;
    };
    // The first two approaches graze the outer step. The third is
    // wedged between a barge and the post at the southern landing.
    const Entry corners[]={{1,{.817666f,-39.0855f},96.9868f},
                           {2,{-.846548f,-15.0825f},-99.1397f},
                           {1,{1.42165f,-40.9907f},78.5382f},
                           {4,{-.440378f,8.21714f},91.8818f}};
    for(auto start:corners)for(int hz:{24,60,144}){
        Camera c;setOut(c,start.center,start.yaw);
        auto& b=c.boat;
        b.speed=3.1f;b.drift=.25f;b.turnRate=-54;
        require(navigable(w,b.center,b.yaw)&&nearbyPier(c)==start.pier&&usePier(c,w),
                "no safe line to a nearby landing");
        require(b.speed==3.1f&&b.center==start.center,"instant stop on mooring");
        for(int i=0;i<4*hz&&b.state==Canoe::Landing;i++){
            vec3 old=c.eye;
            paddle(c,w,{},1.f/hz,false);
            require(navigable(w,b.center,b.yaw),"mooring clipped a step or barge");
            require(glm::distance(c.eye,old)*hz<4.35f,"snapped to pier");
        }
        require(b.state==Canoe::Moored&&glm::distance(flat(c.eye),piers[start.pier].shore())<.001f,
                "could not complete side approach");
    }
}
void stepping(const World& w){
    Traveler rig(Traveler::Output::Palette);
    rig.setWorld(&w);
    auto skin=rig.skinVertices();
    float worst=0,clearance=1,wristBend=0;
    // Cover both directions on each bank, including the half-turn when
    // boarding in first person with the camera looking away.
    for(int index:{5,6})for(float yaw:{0.f,180.f})for(bool first:{false,true}){
        auto& dock=piers[index];
        Camera c;
        c.thirdPerson=!first;
        auto& b=c.boat;
        b.center=b.target=dock.berth();b.yaw=yaw;
        c.eye={dock.side*4.12f,lane+eyeHeight,dock.z+.48f};
        c.yaw=c.bodyYaw=first?yaw-180.f:-dock.side*90;
        rig.reset(c.feet(),c.yaw);
        auto old=rig.palette().joints;
        for(bool boarding:{true,false}){
            require(usePier(c,w),"cannot start step across gunwale");
            bool looked=false;
            for(int frame=0;frame<180;frame++){
                if(boarding&&!looked&&b.weight>.43f){c.yaw+=14;looked=true;}
                paddle(c,w,{},dt,false);
                if(!b.seated()){
                    if(!boarding)break;
                    rig.update(c.feet(),first?c.yaw:c.bodyYaw,dt,first);
                    old=rig.palette().joints;
                    continue;
                }
                auto r=rowingPose(b,frame*dt);
                rig.row(r.seat,b.yaw,r.left,r.right,r.reach,r.lean,frame*dt,b.pier,b.weight,b.beginBody);
                auto pose=rig.palette().joints;
                if(first){
                    // Check the entire open rim of the neck, including
                    // the turn to look away from the side of the boat.
                    float seat=glm::smoothstep(.05f,paddleAtRest,b.weight);
                    float base=glm::mix(b.pier.y,r.seat.y-.27f,b.weight);
                    float edge=glm::mix(base,r.seat.y+.035f,seat);
                    float tilt=tanf(glm::radians(pitchLimit+maxFov*.5f-90.f));
                    for(float turn:{-90.f,0.f,90.f,180.f}){
                        Camera view=c;view.yaw+=turn;
                        float angle=glm::radians(view.yaw);
                        vec3 back(-sinf(angle),0,cosf(angle));
                        float collar=rig.boatSetback(view,edge);
                        for(int k=0;k<18;k++){
                            float a=2*PI*k/18;
                            vec3 p=pose[2]*vec4(.06f*cosf(a),1.569f,.062f*sinf(a)-.013f,1);
                            float h=(p.y-edge)/travelerScale;
                            float lean=.31f*glm::smoothstep(.19f,1.37f,h)+.073f*glm::smoothstep(.13f,.65f,h);
                            float gap=glm::dot(p-c.eye,back)+(lean+collar)*travelerScale;
                            require(gap>tilt*(c.eye.y-p.y),"neck rim entered first-person view");
                        }
                    }
                }
                for(int j=0;j<15;j++){
                    glm::mat3 rot=glm::mat3(pose[j])*glm::transpose(glm::mat3(old[j]))/sq(travelerScale);
                    float angle=acosf(glm::clamp(.5f*(rot[0][0]+rot[1][1]+rot[2][2]-1),-1.f,1.f));
                    require(angle<glm::radians(18.f),"joint jerked while crossing gunwale");
                    worst=std::max(worst,angle);
                }
                for(int i=0;i<2;i++){
                    float s=i?1.f:-1.f;
                    bool far=s*dock.side*r.hull[0].x<0;
                    wristBend=std::max(wristBend,wristFlex(pose,i));
                    vec4 ankle(s*.091f,.078f,0,1);
                    require(glm::distance(pose[7+i]*ankle,pose[5+i]*ankle)<.001f,"detached ankle");
                    if(far&&b.weight>.444f&&b.weight<.725f){
                        vec3 foot=pose[7+i]*vec4(s*.091f,0,.047f,1);
                        require(std::abs(foot.y-r.hull[3].y-.0905f)<.002f,"no support on floorboard");
                    }
                    if(b.weight>(far?.747f:.976f)){
                        vec3 palm=pose[13+i]*vec4(s*.137f,.751f,-.005f,1);
                        require(glm::distance(palm,i?r.right:r.left)<.002f,"lost grip lifting paddle");
                    }
                }
                if(b.weight<.747f){
                    vec3 rest=glm::transpose(glm::mat3(r.hull))*(vec3(r.oar[3])-vec3(r.hull[3]));
                    require(std::abs(std::abs(rest.x)-.298f)<.001f&&std::abs(rest.y-.358f)<.001f,
                            "stowed paddle outside its cradles");
                }
                // Use the posed clothing to test the lift. Hands may
                // touch the shaft. Knees, sleeves and torso must clear it.
                if(!first&&yaw==0&&b.weight>.54f&&b.weight<1.f){
                    for(auto& v:skin){
                        int part=int(v.weights.x);
                        if(part==13||part==14)continue;
                        vec4 p(v.position,1);
                        vec3 local=glm::mix(pose[part]*p,pose[int(v.weights.y)]*p,v.weights.z);
                        vec3 delta=local-vec3(r.oar[3]);
                        if(std::abs(glm::dot(delta,vec3(r.oar[0])))<.69f){
                            float d=glm::length(glm::cross(delta,vec3(r.oar[0])))-.0166f;
                            if((part==7||part==8)&&b.weight<.74f)
                                require(d>.13f,"boot caught on stowed paddle");
                            clearance=std::min(clearance,d);
                        }
                    }
                }
                old=pose;
                if(boarding&&b.state==Canoe::Paddling)break;
            }
            if(boarding){
                require(b.state==Canoe::Paddling&&looked&&std::abs(std::remainder(c.yaw-yaw-14.f,360.f))<.01f,
                        "boarding overrode free look");
            }else require(b.state==Canoe::Moored,"failed to stand and disembark");
        }
    }
    require(clearance>.008f,"paddle struck body during transfer");
    require(wristBend<glm::radians(66.f),"wrist folded while bracing on knee or taking paddle");
    std::cout<<"Shaft to clothing clearance "<<clearance<<" m, transfer wrist bend "
             <<glm::degrees(wristBend)<<" deg\n";
    std::cout<<"Largest 60 Hz boarding or landing joint step "<<glm::degrees(worst)<<" deg\n";
}
void wishLights(const World& w){
    // A west-bank lantern previously passed through the floorboards.
    // Check the whole push-off, the subsequent drift and the resting pose.
    for(int rate:{24,60,144}){
        Camera c;setOut(c,piers[5].berth(),0);
        auto& b=c.boat;
        b.destination=5;b.pushOff=0;
        float step=1.f/rate;
        LightDrift lights{};
        auto point=[](vec2 root,const LightDrift& drift){
            for(auto item:drift)if(vec2(item)==root)return root+vec2(item.z,item.w);
            return root;
        };
        driftLights(w,lights,b,-1);
        require(lights[0].x!=0,"missing lantern motion at west pier");
        float peak=0,gap=1;
        for(int i=0;i<5*rate;i++){
            auto previous=lights;
            if(i>=rate)paddle(c,w,{0,1},step,false);
            driftLights(w,lights,b,step);
            vec2 f=b.forward();
            for(auto& lamp:w.lights)if(lamp.hook.y==-2){
                vec2 home=flat(lamp.p),p=point(home,lights);
                float along=glm::clamp(glm::dot(p-b.center,f),-.96f,.96f);
                gap=std::min(gap,glm::distance(p,b.center+along*f));
                float speed=glm::distance(p,point(home,previous))*rate;
                peak=std::max(speed,peak);
            }
        }
        require(gap>.66f,"floating lantern crossed hull");
        require(peak<6.f,"floating lantern jumped during launch");
    }
}
void outlook(){
    Camera c;c.eye=highlights.front().point+up(eyeHeight);
    FieldGuide g;
    c.fly=true;
    g.visit(c);require(!nearBell(c)&&!g.count(),"flying rings the bell");
    c.fly=false;g.visit(c);g.visit(c);
    require(nearBell(c)&&g.count()==1,"missed east gallery");
    c.eye.y-=3.54f;
    require(!nearBell(c),"bell on floor below");
    setOut(c,{0,0},0);g.visit(c);
    require(g.count()==2,"water and stone bridges must be distinct");
    auto mark=highlights[1];
    g.set(mark);require(g.pin.title==mark.title&&g.pin.level,"map pin");
    g.clear();require(!g.pin.title,"clear pin");
    Options opt;
    opt.bellStrike=0;
    auto a=bellRotation(bellImpact,opt),b=bellRotation(bellImpact+.225f,opt);
    require(a.w>.106f&&b.y>.048f,"bell motion");
}
}
int main(){
    try{
        World world;
        world.build();
        piersAndRecall(world);
        passage(world);
        contact(world);
        bladeForces(world);
        seatedPosture(world);
        changesOfStroke(world);
        inertia(world);
        wishLights(world);
        mooring(world);
        stepping(world);
        outlook();
        std::cout<<"All seven piers, switches, bell, oar and water passages OK\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
