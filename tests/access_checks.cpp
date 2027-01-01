#include "exploration.hpp"
#include "camera_rig.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace zh;
namespace {
void check(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
}
vec2 xz(vec3 p){return {p.x,p.z};}
vec2 flat(const Camera& c){return xz(c.eye);}
vec2 end(const StairRun& r){return xz(r.lower)+r.forward*(r.run*r.count);}
void face(Camera& c,vec2 v){c.yaw=glm::degrees(atan2f(v.x,-v.y));}
struct Walk {
    World& world;
    Camera player;
    CameraRig eye;
    Options opt;
    float time=0;
    Walk(World& w):world(w),eye(w){}
    void start(vec2 p,float h=lane){
        vec3 base=world.landing(p,h);
        check(glm::distance(xz(base),p)<.005f,"blocked starting point");
        player.eye=base+up(eyeHeight);
        player.thirdPerson=true;
        player.pitch=-7;
        ++player.relocation;
    }
    void go(vec2 goal,float inc=.037f){
        int n=0;
        float maxJump=0.f;
        while(glm::distance(flat(player),goal)>.002f){
            vec3 p=player.feet();
            vec2 delta=goal-flat(player);
            face(player,delta);
            player.move(world,{0,0,1},std::min(inc,glm::length(delta)));
            float dy=std::abs(player.feet().y-p.y);
            maxJump=std::max(maxJump,dy);
            if((glm::distance(xz(p),flat(player))<.00001f)||++n>700){
                std::cerr<<"blocked at "<<p.x<<" "<<p.y<<" "<<p.z<<" on the way to "<<goal.x<<" "<<goal.y<<"\n";
                throw std::runtime_error("route blocked");
            }
            check(world.canStand(flat(player),player.feet().y),"entered a solid obstacle");
            time+=1.f/60;
            Lens lens=eye.evaluate(player,opt,time,16.f/9);
            check(std::isfinite(lens.arm)&&lens.arm>=0,"invalid camera arm");
            check(lens.view.eye.y>player.feet().y+.64f,"camera under floor");
        }
        check(maxJump<.082f,"height discontinuity on stairs");
    }
    void height(float h){
        if(std::abs(player.feet().y-h)>.003f){
            std::cerr<<player.feet().y<<" expected "<<h<<" at "<<player.eye.x<<" "<<player.eye.z<<"\n";
            throw std::runtime_error("wrong support height");
        }
    }
};
// Exercise the real two-sided door, both turns on the stairs and the opening
// in the upper facade. Every segment after the street is traversed with move().
void visit(Walk& route,Door& d){
    auto& w=route.world;
    auto& c=route.player;
    auto run=[&](int n)->const StairRun&{
        for(const auto& r:w.steps)
            if(r.count==n&&glm::distance(xz(r.lower),xz(d.sill))<8.f)return r;
        throw std::runtime_error("missing staircase");
    };
    const auto& low=run(6);
    const auto& high=run(13);
    vec2 out(-d.axis.y,d.axis.x);
    vec2 door=xz(d.sill),street=door+out*1.241f;
    vec2 turn=end(low)+.5f*high.width*low.forward;
    vec2 top=end(high)+.60f*high.forward;
    vec2 foyer=door-out*1.407f;
    vec2 aisle=xz(low.lower)-.48f*low.forward;
    vec2 view=door+out*.992f;
    vec2 hall=door-2.23f*out;
    vec2 exit=hall+d.axis*glm::dot(top-hall,d.axis);
    std::cout<<"Store "<<door.x<<", "<<door.y<<std::endl;
    route.start(street);
    auto normal=[&]{return d.local(flat(c)).y;};
    face(c,-out);
    c.move(w,{0,0,1},2.23f);
    check(normal()>.265f,"walked through a closed door at high speed");
    check(w.toggleDoor(c.feet()),"outside door interaction failed");
    w.tickDoors(.1f,c.feet());
    check(d.offset()>.005&&d.offset()<.19,"door did not slide");
    check(!w.canStand(door,d.sill.y),"early passage through moving leaf");
    w.tickDoors(.6f,c.feet());
    route.go(door);
    route.height(d.sill.y);
    check(!w.toggleDoor(c.feet()),"closed on player");
    route.go(foyer);
    check(w.toggleDoor(c.feet()),"inside door interaction failed");
    w.tickDoors(.12f,c.feet());
    route.go(door);
    w.tickDoors(.12f,c.feet());
    check(d.opening&&d.progress==1.f,"return through doorway did not stop closure");
    route.go(foyer);
    check(w.toggleDoor(c.feet()),"inside cannot close");
    w.tickDoors(1.f,c.feet());
    check(d.offset()==0.f,"incomplete closure");

    route.go(aisle);
    route.go(turn);
    route.height(high.lower.y);
    route.go(top);
    route.height(high.lower.y+high.rise*high.count);
    route.go(exit);route.go(hall);route.go(view);
    route.height(lane+3.56f);
    check(w.place(c.feet())!=nullptr,"missing balcony");
    check(std::abs(w.floorAt(view,lane)-lane)<.01f,"balcony lifted a passer-by");
    face(c,out);
    c.move(w,{0,0,1},4.f);
    check(normal()<1.47f,"balcony railing failed");
    route.height(lane+3.56f);
    route.go(hall);
    c.toggleFlight(w);c.toggleFlight(w);route.height(lane+3.56f);
    route.go(exit);route.go(top);route.go(turn);route.go(aisle);route.go(foyer);
    route.height(d.sill.y);
    check(w.toggleDoor(c.feet()),"trapped inside");
    w.tickDoors(1.f,c.feet());route.go(street);route.height(lane);
    check(w.toggleDoor(c.feet()),"cannot close from the street");
    w.tickDoors(1.f,c.feet());
}
void platforms(Walk& route){
    auto& w=route.world;
    int entries=0,quays=0;
    for(const auto& run:w.steps)if(run.count==2&&std::abs(run.lower.z)<40.f&&std::abs(run.lower.y-lane)<.001f&&std::abs(run.rise-.12f)<.001f){
        ++entries;
        auto p=xz(run.lower)-.324f*run.forward;
        route.start(p);route.height(lane);
        auto center=end(run)+run.forward*2.44f;
        route.go(center);route.height(lane+.24f);
        auto& c=route.player;
        c.perspective(w,false);route.height(lane+.24f);
        c.perspective(w,true);route.go(p);route.height(lane);
    }else if(run.count==7&&std::abs(run.lower.y-.23f)<.001f){
        ++quays;
        vec2 p=end(run)+run.forward*.776f;
        route.start(p);route.height(lane);
        route.go(xz(run.lower)+run.forward*.294f);
        route.go(p);route.height(lane);
    }
    check(entries==8&&quays==7,"missing approach or dock");
    for(float dir:{1.f,-1.f}){
        for(float s:{1.f,-1.f}){
            float x=5.457f*s;
            route.start({x,41.45f*dir});route.height(lane);
            route.go({x,49.25f*dir});route.height(3.36f);
            route.go({0,49.25f*dir});
            route.go({0,46.77f*dir});route.height(3.36f);
            auto& c=route.player;
            face(c,{0,-dir});
            c.move(w,{0,0,1},6.f);
            check(c.eye.z*dir>=45.21f,"fell through the stage parapet");
            route.go({0,49.25f*dir});
            route.go({-x,49.25f*dir});
            route.go({-x,41.45f*dir});route.height(lane);
        }
    }
}
void film(World& w){
    for(int hz:{24,60,120}){
        App a;
        CameraRig rig(w);
        vec3 previous{};
        for(int i=0;i<hz*explorationSeconds;i++){
            float t=float(i)/hz;
            check(explorationReel(a,w,t,1.f/hz)<.007f,"blocked walk in demonstration");
            Lens shot=rig.evaluate(a.camera,a.options,t,16.f/9);
            if(!shot.cut&&a.camera.following())
                check(glm::distance(shot.view.eye,previous)*hz<10.f,"follow camera jumped on a turn");
            float cue=reelTime(t,explorationStairs);
            if(cue>20.2f&&cue<22.5f)check(shot.actorOpacity>.94f,"vanishing actor on shop turn");
            previous=shot.view.eye;
            float y=a.camera.feet().y;
            if(i==hz*12+hz/2)check(std::abs(y-lane-.24f)<.01f,"missed pavilion platform");
            if(i==hz*36)check(std::abs(y-4.56f)<.01f,"missed upper storey");
            if(i==hz*56)check(std::abs(y-3.36f)<.01f,"missed opera stage");
        }
        for(auto& door:w.doors){door.opening=false;door.progress=0.f;}
    }
}
void air(){
    Weather a;
    a.choose(4);a.tick(.5f);
    check(a.mist>0&&a.mist<.4f&&a.rain==0,"fog transition");
    a.tick(5);
    check(a.mist==1.f&&a.wet==0.f,"fog should not make puddles");
    a.choose(5,true);
    check(a.mist>.1f&&a.mist<1.f&&a.wet>0&&a.rain>0,"drizzle with mist");
    a.choose(0);a.tick(.25f);
    check(a.mist>0&&a.wet>0,"instant weather cut");
    a.tick(12);
    check(a.mist==0&&a.wet==0&&a.rain==0,"weather did not clear");
}
}
int main(){
    try{
        World w;w.build();
        check(w.doors.size()>=4&&w.shelters.size()>=4,"missing shop");
        Walk route(w);
        platforms(route);
        int original=0;
        for(auto& door:w.doors){
            std::string name(door.label);
            if(name=="桂花酿"||name=="锦绣坊"){visit(route,door);++original;}
        }
        check(original==4,"original upper shops no longer accessible");
        film(w);air();
        std::cout<<original<<" round trips, both banks, gates, pavilions, docks, weather OK\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";return 1;
    }
}
