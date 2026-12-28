#include "traversal.hpp"
#include "waterway.hpp"
#include "walk_input.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace zh;
vec2 xz(vec3 v){return {v.x,v.z};}

// Replay button edges through the live controllers, including walk assist.
// Deliberately avoid face and tile indices. Adding another piece of scenery
// must not silently change the meaning of these routes.
struct Route {
    const World& w;
    Camera c;
    WalkInput gait;
    Weather air;
    float dt;
    int frames=0,grips=0,landings=0,flips=0;
    TravelEvent event{};
    Route(const World& world,vec3 foot,float heading,int hz=60):w(world),dt(1.f/hz){
        c.eye=foot+up(eyeHeight);
        c.traverse.perched=!ordinaryFoot(w,xz(foot),foot.y);
        c.thirdPerson=true;
        c.yaw=c.bodyYaw=heading;
    }
    void require(bool ok,const char* message)const{
        if(ok)return;
        auto p=c.feet();
        std::cerr<<"frame "<<frames<<" feet ("<<p.x<<", "<<p.y<<", "<<p.z
                 <<") phase "<<c.traverse.phase<<"\n";
        throw std::runtime_error(message);
    }
    void advance(TraverseInput in){
        auto before=c.eye;
        bool flying=c.traverse.flying();
        if(in.grip||in.leap)gait.reset();
        if(traverse(c,w,air,in,dt,event))gait.reset();
        else{
            gait.move(w,c,in.axis,2.15f,in.sprint,false,dt,true,true);
            trackFoot(c,w,before,dt);
            if(c.traverse.controlling())gait.reset();
        }
        frames++;
        const auto& t=c.traverse;
        if(t.climbing())grips++;
        if(flying&&!t.flying())landings++;
        if(flying!=t.flying())flips++;
        vec3 foot=c.feet();
        vec2 p=xz(foot);
        require(!c.relocation&&sceneInside(p)&&std::isfinite(foot.y),"relocation or invalid point");
        require(w.terrainAt(p)<foot.y+.058f,"boots embedded in solid earth");
        require(glm::distance(p,xz(before))<std::max(.115f,dt*7.f),"abrupt lateral correction");
        for(auto& tile:w.nearTiles(p)){
            float y=tile.at(p);
            require(y<=foot.y+.20f||y>=foot.y+1.445f,"body inside roof");
        }
        for(auto& deck:w.nearDecks(p)){
            if(deck.area.contains(p,.0002f))
                require(deck.height<foot.y+.26f||deck.height>foot.y+1.435f,"body inside deck");
        }
        auto solid=[&](const Obstacle& a,float lo,float hi){
            if(a.contains(p,.001f))
                require(lo>foot.y+1.37f||barrierTop(a,hi,p)<foot.y+.28f,"torso inside obstruction");
        };
        for(auto& a:w.nearWalls(p))solid(a,lane-.02f,lane+a.height);
        for(auto& b:w.nearBarriers(p))solid(b.area,b.bottom,b.top);
        for(auto& b:w.nearFaces(p))solid(b.area,b.bottom,b.top);
    }
};
void railDescent(const World& w){
    // Sidestep around the lamp post, then climb back down to a
    // sloping handrail. At 144 Hz the centre of the boot can be 14 mm
    // outside the stone while the rest of the sole still overlaps it.
    for(int hz:{24,60,144}){
        Route r(w,{6.190874f,lane,-.749499f},-41.080444f,hz);
        bool planted=false;
        for(int i=0;i<int(3.1f*hz);++i){
            TraverseInput in{{0,1},false,i==0,false,true};
            if(i>int(.72f*hz)){
                if(i<int(1.93f*hz))in.axis={-1,.26f};
                else if(i<int(2.68f*hz))in.axis={0,-1};
                if(i==int(2.65f*hz)&&r.c.traverse.climbing())in.grip=true;
            }
            r.advance(in);
            auto p=r.c.feet();
            float gap=std::abs(p.z+bridgeWidth(0));
            float height=bridgeHeight(p.x,0)+.889f;
            if(p.y+.21f<height&&p.x<5.31f&&p.x>4.52f)
                r.require(gap>.146f,"brushed through sloping bridge rail");
            planted|=r.c.traverse.perched&&gap<.07f&&std::abs(p.y-height)<.014f;
        }
        r.require(planted&&r.grips>hz,"missed the rail while descending");
    }
}
void hedge(const World& w){
    Route r(w,{-27.40229f,6.567999f,-12.418575f},-90.834763f);
    for(int i=0;i<145;++i)r.advance({{0,1},i==23});
    r.require(r.landings>=1&&r.flips<=4&&r.c.eye.x< -28.6f,"tea hedge lost support repeatedly");
    auto arrived=r.c.eye;
    for(int i=0;i<30;++i)r.advance({});
    r.require(glm::distance(arrived,r.c.eye)<.0001f,"feet shifted after stopping");
}
void testGrips(const World& w){
    struct Try {vec3 feet;float yaw;int grip,frames;bool sprint,sidestep;};
    const Try routes[]={
        // Covered bridge, stair return, rear lane, uphill rock, gable, a
        // projecting wooden beam, and a cap touching the north boundary.
        {{-.076302f,1.579888f,-28.50959f},25.778419f,12,180,true,false},
        {{-5.73596f,7.07796f,-58.905586f},217.838379f,5,162,true,true},
        {{-12.980184f,1.115702f,21.87450f},259.391785f,75,245,true,true},
        {{-26.573673f,2.747245f,-29.680401f},-89.962502f,290,350,false,false},
        {{-9.022921f,8.901146f,-38.116886f},-47.383667f,5,68,true,false},
        {{18.764465f,1,-3.492382f},-24.83522f,5,160,false,false},
        {{16.684769f,7.972485f,-64.673515f},84.109741f,117,198,false,false}
    };
    for(auto& q:routes){
        Route r(w,q.feet,q.yaw);
        for(int i=0;i<q.frames;i++){
            int age=i-q.grip;
            TraverseInput in{{0,1},false,age==0,false,q.sprint};
            if(q.sidestep&&age>=44){
                if(age<115)in.axis={-1,.26f};
                else if(age<160)in.axis={0,-1};
                if(age==159&&r.c.traverse.climbing())in.grip=true;
            }
            r.advance(in);
        }
        r.require(r.grips>0,"did not exercise the hold");
    }
}
void gables(const World& w){
    // Traverse the corner of a dormer and climb down where a second
    // set of tiles projects over the old foothold. Check every frame,
    // especially the first one with the feet planted again.
    struct Trial {vec3 start;float yaw;int hz,grip,across,down;};
    const Trial routes[]={
        {{7.505252f,3.944063f,35.081871f},72.397217f,60,61,105,176},
        {{-10.568175f,5.035325f,-12.780653f},-17.179565f,24,4,22,50}
    };
    for(auto& q:routes){
        Route r(w,q.start,q.yaw,q.hz);
        for(int i=0;i<=q.down+q.hz/2;i++){
            TraverseInput in;
            in.axis=i<q.across?vec2(0,1):i<q.down?vec2(1,.26f):vec2(0,-1);
            in.grip=i==q.grip;
            r.advance(in);
        }
        r.require(r.grips>q.hz&&!r.c.traverse.climbing(),"no safe step down from gable");
    }
    // Don't enter free fall against the two sides of a wedge. A
    // reversed stride on every fourth tick used to reset the gait.
    for(int hz:{24,60,144}){
        Route r(w,{-10.209f,5.061f,29.949f},-150.979004f,hz);
        for(int i=0;i<hz*2;i++)r.advance({{0,1},false,false,false,true});
        r.require(r.flips<=2&&r.c.feet().y>5.f,"repeated falls at awning seam");
        auto stuck=r.c.eye;
        for(int i=0;i<hz;i++)r.advance({{0,-1}});
        r.require(glm::distance(xz(stuck),xz(r.c.eye))>.5f,"could not back away from gable");
    }
}
void angledContacts(const World& w){
    // Leave the slanted cap of a pagoda stair while the shoulders brush
    // the projecting eave. The descent must continue along its tangent.
    Route cap(w,{-6.435856f,3.810760f,-46.049278f},163.649353f,24);
    cap.c.traverse.phase=Traverse::Air;
    cap.c.traverse.perched=false;
    cap.c.traverse.velocity={-1.864907f,-.15f,1.117223f};
    for(int i=0;i<6;i++)cap.advance({{1,.26f},false,false,false,true});
    cap.require(cap.c.eye.x<-6.615f,"caught inside upright below eave");
    for(int i=0;i<16;i++)cap.advance({});
    cap.require(!cap.c.traverse.flying()&&cap.c.feet().y<1.25f,"missed ground below eave");

    // Catch a leaning tree during a fast fall. The knees must move up
    // before the trunk bends away. Check both the kick and the pull-up.
    for(bool kick:{true,false}){
        Route r(w,{-44.390163f,32.145279f,-1.573363f},152.135529f,24);
        r.c.traverse.phase=Traverse::Air;
        r.c.traverse.perched=false;
        r.c.traverse.velocity={1.793913f,-14.316682f,3.155753f};
        for(int i=0;i<6;i++)r.advance({{0,1},false,i==0});
        r.require(r.grips==6&&r.c.feet().y>32.3f,"did not brace against lower trunk");
        if(kick){
            r.advance({{0,1},true});
            r.require(r.c.traverse.flying()&&r.c.traverse.velocity.y>3.f,"kick obstructed by trunk");
        }else{
            for(int i=0;i<30&&r.c.traverse.climbing();i++)r.advance({{0,1}});
            r.require(r.c.traverse.perched&&r.c.feet().y>33.8f,"failed to climb angled trunk");
        }
    }
    // Kick away from the masonry beneath the first tea path landing.
    Route tea(w,{-24.309582f,lane,5.217903f},-149.449219f,24);
    for(int i=0;i<69;i++)tea.advance({{0,1},i==53,i==16,false,true});
    tea.require(tea.grips>30&&tea.landings&&!tea.c.traverse.flying(),"missed tea path kick");
    auto start=xz(tea.c.eye);
    for(int i=0;i<18;i++)tea.advance({{0,-1}});
    tea.require(glm::distance(start,xz(tea.c.eye))>.65f,"caught below the brick landing");
}
void lowBeam(const World& w){
    Route r(w,{16.586515f,1.f,16.701565f},-58.310196f);
    for(int i=0;i<256;i++){
        float s=i/60.f;
        r.c.yaw=-58.310196f+31.623123f*glm::smoothstep(1.05f,1.63f,s)
                +27.223953f*glm::smoothstep(2.8f,3.75f,s);
        r.advance({{0,1},i==14||i==59||i==208,i==67,false,true});
    }
    r.require(r.grips>100&&r.landings>=1,"missing wall kick below the beam");
}
void tightSpots(const World& w){
    for(int hz:{20,60,144}){
        // A vertical drop between a ledge and a trunk used to move the
        // entire body sideways by a quarter metre in one simulation tick.
        Route r(w,{-39.892403f,13.919536f,3.676187f},-110.51f,hz);
        r.c.traverse.phase=Traverse::Air;
        r.c.traverse.perched=false;
        r.c.traverse.velocity=up(-5.473f);
        for(int f=0;f<hz;f++)r.advance({});
        r.require(!r.c.traverse.active()&&r.c.feet().y>13.4f,"failed to catch the narrow lip");
        // A fall between an awning and a tree leaves a gap a little
        // narrower than the normal standing radius. Turn to walk out.
        Route gap(w,{19.0151f,1.2615f,-32.458954f},-11.515f,hz);
        auto start=gap.c.eye;
        for(int f=0;f<hz;f++)gap.advance({{0,1}});
        gap.require(glm::distance(xz(start),xz(gap.c.eye))>.2f,"pinned between trunk and beam");
    }
    // An airborne capsule barely fits between this wall and an old tree.
    // Once the shoulders tuck in, the sideways coordinate must settle.
    Route slot(w,{-20.191103f,1.f,-47.301899f},124.29953f,144);
    slot.advance({{0,1},true,false,false,true});
    float lateral=0;
    for(int i=0;i<12;i++){
        float old=slot.c.eye.x;
        slot.advance({{0,1},false,false,false,true});
        lateral+=std::abs(slot.c.eye.x-old);
    }
    slot.require(lateral<.016f,"oscillating in narrow passage");
    slot.require(slot.c.eye.z> -47.13f,"lost tangential velocity beside wall");
    vec2 stairSide{-4.575696f,47.022095f};
    if(w.canStand(stairSide,lane))throw std::runtime_error("walking into the stage stairs");
    if(!w.canStand({-11.3883f,-21.12f},1.158f))
        throw std::runtime_error("could not walk beneath a raised timber stair");
}
void solidStairs(const World& w){
    // The free camera can pass right through stone. Its return to player
    // control must be local and on the top of the same flight of steps.
    for(auto p:{vec3(-5.69f,3.16f,-53.43f),vec3(-31.42f,7.96f,-5.55f)}){
        Route r(w,p,0);
        r.c.fly=true;
        r.c.toggleFlight(w);
        auto here=r.c.feet();
        r.require(glm::distance(xz(p),xz(here))<.002f,"stairs exit moved off axis");
        for(int i=0;i<90;i++)r.advance({});
        auto foot=r.c.feet();
        float h=w.floorAt(xz(foot),p.y);
        r.require(!r.c.traverse.active()&&h>p.y+1.3f&&std::abs(foot.y-h)<.025f,
                  "free camera resumed inside a solid flight");
    }
}
void steepPath(const World& w){
    // The edge of the meadow is steeper than a walkable slope. At low
    // refresh rates, several small probes must not carry the actor half
    // a metre down that bank in one update.
    for(int hz:{24,60,144}){
        vec3 p{-33.94f,0,-13.26f};
        p.y=w.terrainAt(xz(p));
        Route r(w,p,95.516907f,hz);
        float drop=0;
        for(int i=0;i<hz;i++){
            float before=r.c.eye.y;
            r.advance({{0,1},false,false,false,true});
            drop=std::max(drop,before-r.c.eye.y);
        }
        r.require(drop<.231f&&r.landings==1&&r.c.feet().y<10.12f,"snapped down a steep slope");

        // The far lip of this short gully rises almost immediately.
        // Cross it on foot instead of stacking several downhill steps.
        Route gully(w,{-32.627277f,5.49292f,-26.335443f},-76.508049f,hz);
        for(int i=0;i<hz/3;++i){
            float y=gully.c.feet().y;
            gully.c.move(w,{0,0,1},3.7f/hz,true);
            gully.require(std::abs(y-gully.c.feet().y)<.231f,"stacked ground probes at gully");
        }
        gully.require(!gully.c.traverse.flying()&&gully.c.eye.x< -33.36f,"stuck at gully");

        // A similar grade in a wall recess cannot be walked through.
        // Staying against the wall must not start a new fall every tick.
        Route slot(w,{-30.391901f,6.862739f,-2.56071f},-60.850624f,hz);
        for(int i=0;i<hz;i++)slot.advance({{0,1}});
        slot.require(slot.flips<=2&&!slot.c.traverse.flying(),"bouncing on a stair return");
    }
}
void ridge(const World& w){
    // A diagonal sprint skims the edge of the gable by less than two
    // millimetres. Stay on the same sloping cap all the way to its lip.
    for(float x:{19.16f,19.2f,19.26f}){
        float inside=perchHeight(w,{x,-4.339f},8.17f,0);
        float over=perchHeight(w,{x,-4.342f},8.17f,0);
        if(inside<8.14f||std::abs(over-inside)>.005f)
            throw std::runtime_error("discontinuous gable cap");
    }
    Route edge(w,{19.101f,8.1557f,-4.331f},81.270813f);
    edge.c.traverse.perched=true;
    for(int i=0;i<11;i++){
        float before=edge.c.feet().y;
        edge.advance({{0,1},false,false,false,true});
        edge.require(std::abs(edge.c.feet().y-before)<.04f,"switched between gable and brickwork");
    }
    edge.require(edge.c.eye.x>19.30f,"stalled on gable");
    Route hip(w,{1.243818f,5.968909f,-30.15045f},171.033752f,24);
    for(int i=0;i<10;i++){
        float before=hip.c.feet().y;
        hip.advance({{0,1},false,false,false,true});
        hip.require(hip.c.feet().y-before<.226f,"stacked tile lips in one stride");
    }
    hip.require(hip.c.feet().y>6.6f,"cannot step across tile lips");
    for(int hz:{20,60,144})for(bool sprint:{false,true}){
        vec3 p{-10.732558f,8.347329f,-41.846287f};
        p.y=perchHeight(w,xz(p),p.y,p.y);
        Route r(w,p,90,hz);
        for(int i=0;i<hz&&r.c.eye.x<p.x+1.25f;i++)r.advance({{0,1},false,false,false,sprint});
        r.require(r.c.traverse.perched&&!r.flips&&r.c.eye.x>=p.x+1.15f,"stumbled at roof ridge");
    }
}
}
int main(){
    try{
        World w;w.build();
        solidStairs(w);
        tightSpots(w);
        hedge(w);
        testGrips(w);
        gables(w);
        lowBeam(w);
        angledContacts(w);
        ridge(w);
        steepPath(w);
        railDescent(w);
        std::cout<<"Hedge, gable, ledges, low beam, ridge and boundary contacts OK\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
