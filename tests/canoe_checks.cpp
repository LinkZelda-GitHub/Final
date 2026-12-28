#include "bell.hpp"
#include "canoe.hpp"
#include "camera_rig.hpp"
#include "guide.hpp"
#include "traveler.hpp"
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
        outlook();
        std::cout<<"All seven piers, switches, bell, oar and water passages OK\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
