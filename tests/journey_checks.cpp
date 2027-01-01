#include "journey.hpp"
#include "camera_rig.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <queue>
#include <stdexcept>

using namespace zh;
namespace {
void require(bool b,const char* why){
    if(!b)throw std::runtime_error(why);
}
void guideChecks(const World& w){
    App a;
    auto& c=a.camera;
    auto& guide=a.guide;
    const auto& tower=highlights.front();
    guide.set(tower);
    auto position=tower.point+up(eyeHeight);
    c.eye=position;
    c.fly=true;guide.visit(c);
    c.fly=false;c.eye.y-=pagoda::Plan::storey;guide.visit(c);
    require(!guide.count(),"passing below a goal marked it as visited");
    c.eye=position;guide.visit(c);guide.visit(c);
    require(guide.count()==1&&guide.pin.title==tower.title,"lost the pin on arrival");
    guide.clear();
    require(!guide.pin.title&&guide.count()==1&&position==c.eye,"clearing a mark moved the player");
    c.eye={0,eyeHeight,0};guide.visit(c);
    require(guide.count()==1,"crossing on foot counted as a boat ride");

    // Resolve every map pin against the actual floors, including the two
    // covered bridges between houses. A label must be within walking reach
    // even if the marker itself points at a column, garden or pond.
    FieldGuide visits;
    for(size_t i=0;i<highlights.size();++i){
        const auto& mark=highlights[i];
        vec2 target{mark.point.x,mark.point.z};
        if(mark.water){
            require(navigable(w,target,0),"waterway pin outside the channel");
            c.boat.state=Canoe::Paddling;
            c.boat.center=target;
            c.eye=mark.point+up(eyeHeight);
        }else{
            c.boat.leave();
            vec3 foot=w.landing(target,mark.point.y);
            require(w.canStand({foot.x,foot.z},foot.y),"no support near a map pin");
            c.eye=foot+up(eyeHeight);
        }
        visits.set(mark);
        c.tour=true;visits.visit(c);c.tour=false;
        c.inspecting=true;visits.visit(c);c.inspecting=false;
        require(!visits.seen[i],"non-walking camera awarded a visit");
        visits.visit(c,7.f);
        visits.visit(c,9.f);
        if(visits.newest!=int(i)||visits.count()!=int(i)+1||visits.discoveredAt!=7.f){
            std::cerr<<"Unreachable landmark: "<<mark.title<<"\n";
            throw std::runtime_error("guide failed to register exactly once");
        }
    }
}
void reachAllLevels(World& w,bool openDoors){
    // The street test checks every entrance with shutters closed. With
    // those doors open, walk a 20 cm lattice from the actual spawn. Save
    // each height separately so a low lane cannot stand in for its balcony.
    for(auto& d:w.doors){d.opening=openDoors;d.progress=openDoors?1.f:0.f;}
    constexpr int nx=605,nz=665;
    auto xy=[](int i){return vec2((i%nx-nx/2)*.2f,(i/nx-nz/2)*.2f);};
    auto index=[](vec2 p){return (nz/2+int(roundf(p.y*5)))*nx+nx/2+int(roundf(p.x*5));};
    std::vector<std::vector<float>> visited(nx*nz);
    std::queue<std::pair<int,float>> frontier;
    std::vector<bool> run(w.steps.size());
    auto add=[&](int p,float y){
        auto& levels=visited.at(p);
        if(std::any_of(levels.begin(),levels.end(),[&](float h){return std::abs(y-h)<.04f;}))return;
        levels.push_back(y);
        frontier.push({p,y});
    };
    Camera c;c.jump(startView);
    int origin=index({c.eye.x,c.eye.z});
    vec2 start=xy(origin);
    require(w.canStand(start,c.feet().y),"blocked spawn");
    add(origin,c.feet().y);
    FieldGuide guide;
    int states=0;
    bool connected=false;
    vec2 trailhead(peak::approach.x,peak::approach.z);
    while(!frontier.empty()){
        auto [i,y]=frontier.front();
        frontier.pop();
        ++states;
        auto p=xy(i);
        vec3 eye(p.x,y+eyeHeight,p.y);
        c.eye=eye;guide.visit(c);
        if(i==index(trailhead)&&std::abs(y-peak::approach.y)<.04f){
            // Cover the last few centimetres from the sample to the
            // actual starting point of the four-stage climbing test.
            auto foot=c;foot.yaw=0;
            foot.move(w,vec3(trailhead.x-p.x,0,p.y-trailhead.y),1.f);
            connected=glm::distance(foot.feet(),peak::approach)<.005f;
            if(connected&&!openDoors)break;
        }
        if(auto s=w.stepAt(p,y)){
            float a=s->local(p).y/(s->count*s->run);
            if(a>.12f&&a<.88f)run[s-w.steps.data()]=true;
        }
        require(i>nx&&i+nx<nx*nz&&i%nx>0&&i%nx<nx-1,"walkable surface exceeds town grid");
        for(int offset:{1,-1,-nx,nx}){
            vec2 to=xy(i+offset);
            c.eye=eye;c.yaw=0;
            c.move(w,{(to.x-p.x)*5,0,(p.y-to.y)*5},.2f);
            if(glm::distance(vec2(c.eye.x,c.eye.z),to)<.00025f)add(i+offset,c.feet().y);
        }
    }
    require(connected,"no continuous walk from the street to the climbing trailhead");
    if(!openDoors){
        std::cout<<"West trailhead reachable with all shutters closed\n";
        return;
    }
    for(size_t i=0;i<run.size();++i)
        if(w.steps[i].count>1)require(run[i],"disconnected flight of stairs");
    for(size_t i=0;i<highlights.size();++i)
        require(guide.seen[i]==!highlights[i].water,"landmark inaccessible or wrong travel mode");
    std::cout<<states<<" reachable floor samples, "<<guide.count()<<" landmarks on foot\n";
}
void replay(World& w,int rate){
    for(auto& door:w.doors){door.opening=false;door.progress=0;}
    App app;
    CameraRig rig(w);
    auto& c=app.camera;
    vec3 previous{};
    float peak=0;
    for(int n=0;n<rate*journeySeconds;n++){
        float t=float(n)/rate;
        try{
            float error=journeyReel(app,w,t,1.f/rate);
            require(error<.002f,"walk obstructed");
            auto frame=rig.evaluate(c,app.options,t,16.f/9);
            if(!frame.cut){
                float v=glm::distance(previous,frame.view.eye)*rate;
                require(v<9.f,"camera snapped under a gate or on the staircase");
                peak=std::max(peak,v);
            }
            previous=frame.view.eye;
            if(t>=28&&t<46)
                require(c.boat.state==Canoe::Paddling||
                        (c.boat.state==Canoe::Landing&&c.boat.destination==0&&c.eye.z<=-38.6f),
                        "unexpected loss of control on the water");
            if(t>49.5f)
                require(!c.boat.active()&&w.canStand({c.eye.x,c.eye.z},c.feet().y),"lost footing after the crossing");
            if(t>journeySeconds-8&&t<journeySeconds-6)
                require(nearBell(c)&&app.options.bellStrike>journeySeconds-9,"bell out of reach");
        }catch(const std::exception& ex){
            std::cerr<<rate<<" Hz at "<<t<<" s: ";
            throw;
        }
    }
    for(int index:{0,2,3,5,7})
        require(app.guide.seen[index],"missed a stop in the field guide");
    std::cout<<rate<<" Hz, "<<app.guide.count()<<" stops, peak camera speed "<<peak<<" m/s\n";
}
}
int main(){
    try{
        World w;w.build();
        guideChecks(w);
        reachAllLevels(w,false);
        reachAllLevels(w,true);
        for(int rate:{24,60,120})replay(w,rate);
    }catch(const std::exception& ex){
        std::cerr<<ex.what()<<"\n";
        return 1;
    }
}
