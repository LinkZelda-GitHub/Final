#include "river_trip.hpp"
#include "canoe.hpp"
#include "water_trail.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace zh;
vec2 flat(vec3 p){return {p.x,p.z};}
void check(bool ok,const Camera& c,const char* problem){
    if(ok)return;
    vec3 p=c.feet();
    std::cerr<<"feet at ("<<p.x<<", "<<p.y<<", "<<p.z<<") mode "<<c.traverse.phase<<"\n";
    throw std::runtime_error(problem);
}
struct Trip {
    const World& w;
    int hz;
    float dt;
    Camera c;
    WalkInput stride;
    Weather air;
    TravelEvent last{};
    Trip(const World& world,int rate,vec3 feet,float yaw=0):w(world),hz(rate),dt(1.f/rate){
        c.eye=feet+up(eyeHeight);
        c.yaw=c.bodyYaw=yaw;
        c.thirdPerson=true;
    }
    void step(TraverseInput in={}){
        auto before=c.eye;
        if(traverse(c,w,air,in,dt,last))stride.reset();
        else{
            stride.move(w,c,in.axis,2.15f,in.sprint,in.precise,dt,true,true);
            trackFoot(c,w,before,dt);
        }
        const auto& t=c.traverse;
        vec2 p=flat(c.eye);
        check(!c.relocation&&sceneInside(p)&&std::isfinite(c.eye.y),"unexpected relocation");
        check(t.stamina>=0&&t.stamina<=1,"invalid stamina");
        if(t.spring){
            check(t.wading()&&!t.controlling()&&std::abs(t.waterLevel-w.springAt(p))<.001f,
                  "lost spring contact or ground control");
            check(t.waterDepth<swimStop&&std::abs(c.feet().y+t.immersion-t.waterLevel)<.001f,
                  "incorrect immersion at spring");
            check(c.feet().y+.003f>=w.terrainAt(p),"foot inside stream bed");
        }else if(t.inWater()){
            check(waterSurface(p)==t.waterLevel&&std::abs(c.feet().y+t.immersion-t.waterLevel)<.001f,
                  "inconsistent surface or immersion");
            check(c.feet().y>=waterBed(p)-.003f&&c.eye.y>t.waterLevel+.272f,"sank through bed");
            check(!c.boat.active()&&nearbyPier(c)<0,"swim activated a boat");
        }
    }
    void check(bool ok,const char* problem)const{::check(ok,c,problem);}
    void run(float seconds,TraverseInput in={}){
        for(int i=0;i<int(std::round(seconds*hz));i++){
            step(in);
            in.grip=in.leap=in.cruise=false;
        }
    }
    void fall(float speed=-22.f){
        c.traverse.phase=Traverse::Air;
        c.traverse.velocity.y=speed;
        run(1.9f);
        check(!c.traverse.flying()&&c.feet().y>-1.33f,"missed landing");
    }
};
TraverseInput forward(){
    TraverseInput in;in.axis.y=1;return in;
}
void stairs(const World& w,int hz){
    float highest=0,slowest=0;
    for(auto& d:piers){
        Trip r(w,hz,{4.66f*d.side,lane,d.z},-90*d.side);
        r.c.boat.center={0,46};
        bool wet=false,swam=false,returning=false;
        int changes=0;
        // Each crossing includes seven short granite treads at walking
        // cadence. Budget both flights and check actual progress on them
        // separately from the shallow-water and swimming transitions.
        int steps=0;
        for(int i=0;i<hz*14;i++){
            float y=r.c.feet().y;
            vec2 start=flat(r.c.eye);
            bool swimming=r.c.traverse.swimming();
            r.step(forward());
            auto& t=r.c.traverse;
            if(auto flight=w.stepAt(start,y);flight&&flight->build==StairRun::Dock){
                float along=flight->local(start).y;
                if(along>.42f&&along<(flight->count-1)*flight->run){
                    float pace=glm::dot(flat(r.c.eye)-start,flight->forward)*hz/flight->run;
                    if(!returning)pace=-pace;
                    r.check(pace>1.88f&&pace<2.42f,"stalled or rushed on a dock stair");
                    ++steps;
                }
            }
            if(t.swimming()!=swimming)changes++;
            wet|=t.wading();
            if(t.swimming())r.check(wet,"skipped shallow water");
            swam|=t.swimming();
            highest=std::max(highest,std::abs(y-r.c.feet().y));
            r.check(!t.flying(),"unwanted fall on dock");
            if(!returning&&r.c.eye.x*d.side<.02f){
                r.check(swam&&std::abs(t.immersion-floatDepth)<.002f,"could not swim from shore");
                r.c.yaw*=-1;
                returning=true;
            }
            if(returning&&r.c.eye.x*d.side>4.3f){
                slowest=std::max(slowest,(i+1)*r.dt);
                break;
            }
        }
        r.check(returning&&r.c.eye.x*d.side>4.3f&&!r.c.traverse.controlling()&&
                std::abs(r.c.feet().y-lane)<.002f&&changes==2,"failed shore round-trip or chattered");
        r.check(highest<2.65f/hz+.006f,"height jumped at submerged stair joint");
        r.check(steps>hz*3,"missed the dry part of the dock staircase");
    }
    std::cout<<hz<<" Hz, seven return trips in up to "<<slowest<<" s, max dock step "<<highest<<" m\n";
}
void channel(const World& w,int hz){
    Trip r(w,hz,{.01f,12.f,39.8f});
    auto& c=r.c;
    auto& t=c.traverse;
    vec2 entry=flat(c.eye);
    r.fall();
    r.check(t.swimming()&&t.splash.y==0&&flat(c.eye)==entry,"lost splash point");
    r.run(3.f);
    r.check(flat(c.eye)==entry&&std::abs(c.feet().y+floatDepth)<.001f,"idle swimmer drifted");
    auto in=forward();
    in.leap=true;
    r.step(in);
    r.check(t.stroke>.9f&&t.stamina<.87f&&t.swimming(),"missing power stroke");
    float spent=t.stamina;
    r.step(in);
    r.check(t.stamina>=spent-.001f,"stroke ignored cooldown");
    in.leap=false;
    in.sprint=true;
    r.run(8.f,in);
    r.check(t.exhausted&&t.swimming()&&c.eye.z<29,"exhaustion should leave a slow swimmer");
    r.run(4.2f);
    r.check(t.stamina>.999f&&!t.exhausted,"resting in deep water did not recover");
    in.sprint=false;in.axis={};in.cruise=true;
    r.step(in);r.run(1.f);
    r.check(t.autoUp&&t.velocity.z<-1.4f,"auto swim did not start");
    r.step(in);
    r.check(!t.autoUp,"auto swim did not stop");
    for(float z:bridges)r.check(underpass({0,z})>walkHeight-floatDepth,"no bridge clearance");
    for(int i=0;i<hz*58&&c.eye.z> -49.5f;i++){
        if(i%hz==0){
            auto before=c.eye;
            c.perspective(w,!c.thirdPerson);
            r.check(c.eye==before,"view switch displaced swimmer");
        }
        r.step(forward());
        r.check(t.swimming()&&std::abs(c.feet().y+floatDepth)<.002f,"jumped onto bridge deck");
    }
    r.check(c.eye.z< -49.4f,"did not pass the three bridges");
    r.run(1.5f,forward());
    r.check(c.eye.z> -riverEnd+.175f&&c.eye.z< -49.99f,"crossed gate");
    c.yaw=180;
    r.run(1.5f,forward());
    r.check(c.eye.z> -48.5f,"could not leave gate");
}
void crossQuay(const World& w,int hz){
    // An unguarded edge should start a real fall. Then swim all the way
    // across, grip from below the surface, descend and climb out again.
    Trip r(w,hz,{4.63f,lane,21.4f},-90.f);
    auto& c=r.c;
    auto& t=c.traverse;
    bool fell=false,deep=false,splash=false;
    for(int i=0;i<hz*9&&c.eye.x> -3.35f;i++){
        r.step(forward());
        fell|=t.flying();
        deep|=t.swimming();
        splash|=r.last==TravelEvent::Water;
    }
    r.run(.4f);
    r.check(fell&&splash&&deep&&t.wading()&&t.nearby&&c.eye.x< -3.34f,
            "cannot walk off quay and swim to opposite bank");
    const auto wet=c.eye;
    TraverseInput hang;hang.grip=true;
    r.step(hang);
    r.check(t.climbing(),"cannot grip from water");
    TraverseInput down;down.axis.y=-1;
    r.run(.39f,down);
    r.check(t.inWater()&&!t.climbing()&&glm::distance(wet,c.eye)<.91f,"descended through riverbed");
    r.run(.35f,forward());
    r.step(hang);
    r.check(t.climbing(),"cannot reattach");
    r.step(hang);
    r.run(.48f);
    r.check(t.inWater()&&c.eye.x< -2.4f,"dropping a grip returned to land");
    r.run(.57f,forward());
    r.step(hang);
    r.run(1.21f,forward());
    r.check(!t.controlling()&&c.eye.x< -bank&&std::abs(c.feet().y-lane)<.004f,"failed mantle out");
}
void obstacles(const World& w,int hz){
    Trip pond(w,hz,{pondCenter.x,12.f,pondCenter.y},90);
    pond.fall();
    pond.check(pond.c.traverse.wading()&&std::abs(pond.c.feet().y-1.016f)<.005f,
               "pond did not support wading");
    pond.run(1.34f,forward());
    pond.check(pond.c.traverse.wading()&&pond.c.eye.x-pondCenter.x<1.32f,"walked through pond wall");
    auto hop=forward();hop.leap=true;
    pond.run(1.09f,hop);
    pond.check(!pond.c.traverse.controlling()&&pond.c.eye.x-pondCenter.x>1.7f,"could not jump out of pond");
    Trip boat(w,hz,{1.77f,8.f,32.f},-90);
    boat.fall();
    boat.check(boat.c.traverse.perched&&boat.c.feet().y>.26f,"fell through moored canoe");
    boat.run(1.48f,forward());
    boat.check(boat.c.traverse.inWater()&&boat.c.eye.x<1.1f,"could not leave canoe");
    // A jump off the southern bridge grazes the curved bow. Resolve the
    // side over several ticks, independent of the display refresh rate.
    Trip edge(w,hz,{1.519311f,.540388f,30.601236f},175.096344f);
    edge.c.traverse.phase=Traverse::Air;
    edge.c.traverse.velocity={.310295f,-8.36666f,3.616714f};
    for(int tick=0;tick<hz/3;tick++){
        auto p=flat(edge.c.eye);
        edge.step(forward());
        edge.check(glm::distance(p,flat(edge.c.eye))<.048f+6.4f*edge.dt,"abrupt bow correction");
        if(edge.c.traverse.inWater())
            edge.check(canoeTop(edge.c.boat,flat(edge.c.eye),.17f)<-1.f,"inside bow after impact");
    }
    edge.check(edge.c.traverse.inWater(),"missing splash beside bow");
    // Walk out between the cargo boat and the stone steps, with the
    // player's canoe on its berth. Leave a passage by the arch as well.
    for(float z:{8.21f,8.27f,8.34f,1.855f}){
        Trip gap(w,hz,{-2.13f,9.5f,z},90);
        gap.c.boat.center=piers[4].berth();
        gap.fall();
        gap.check(z>8?gap.c.traverse.wading():gap.c.traverse.swimming(),"missed water at end of cargo boat");
        // Angle back toward the arch to pass the tip of the canoe.
        auto out=forward();
        if(z>8)out.axis.x=-.26f;
        gap.run(.57f,out);
        gap.check(gap.c.traverse.inWater()&&gap.c.eye.x> -1.72f,"trapped at end of cargo boat");
    }
    Trip meet(w,hz,{0,7,22.f},90);
    meet.fall();
    auto& c=meet.c;
    auto& b=c.boat;
    b.state=Canoe::Calling;b.origin=b.center;b.target=piers[4].berth();
    for(int i=0;i<hz*6;i++){
        paddle(c,w,{},meet.dt,false);
        meet.step();
        meet.check(canoeTop(b,flat(c.eye),.175f)<-1.f,"called canoe passed through swimmer");
    }
    meet.check(b.state==Canoe::Calling&&std::abs(b.speed)<.001f&&b.center.y<24.f,"boat failed to give way");
    meet.run(.79f,forward());
    for(int i=0;i<hz*6;i++)paddle(c,w,{},meet.dt,false);
    meet.check(b.state==Canoe::Moored&&b.center==b.target,"blocked boat failed to resume");
}
void dockCorners(const World& w,int hz){
    // One held heading down the ramp must pass the curved stem and the
    // low stone cheek. A long frame used to climb aboard instead, and a
    // short one could strand the walker between dry and wet clearance.
    for(float end:{-1.f,1.f})for(bool byHull:{true,false}){
        vec2 start{byHull?2.55f:2.98f,32.f+end*(byHull?.68f:1.12f)};
        Trip r(w,hz,{start.x,w.floorAt(start,lane),start.y},byHull?-90.f:-90.f-25.f*end);
        if(!byHull)r.c.boat.center=piers[4].berth();
        int wet=0;
        for(int tick=0;tick<hz*6&&wet<hz;tick++){
            vec2 before=flat(r.c.eye);
            r.step(forward());
            vec2 p=flat(r.c.eye);
            r.check(!r.c.traverse.flying()&&r.c.feet().y+.003f>=dockFloor(p),
                    "lost footing around the lowest dock tread");
            r.check(glm::distance(before,p)<1.86f*r.dt&&p.x<=before.x+.0005f,
                    "accelerated or reversed at the waterline");
            if(r.c.traverse.inWater()){
                r.check(waterClear(w,r.c.boat,p,.157f,r.c.feet().y),"wet shoulder inside dock or hull");
                ++wet;
            }else{
                r.check(!wet&&r.c.feet().y<=dockFloor(p)+.08f,"mounted the rim or bounced back to land");
            }
        }
        r.check(wet==hz&&r.c.eye.x<1.15f&&end*(r.c.eye.z-32.f)>1.41f,
                "stalled beside the moored boat or end of a tread");
    }
    // A normal push into the broadside has no tangential component.
    Trip front(w,hz,{.81f,-floatDepth,32.f},90);
    auto& t=front.c.traverse;
    t.phase=Traverse::Swim;
    t.immersion=floatDepth;
    t.waterDepth=-waterBed(flat(front.c.eye));
    t.swimBlend=1.f;
    front.run(1.5f,forward());
    front.check(t.inWater()&&std::abs(front.c.eye.z-32.f)<.001f&&front.c.eye.x>1.f&&
                canoeTop(front.c.boat,flat(front.c.eye),.175f)<0.f,"head-on contact steered around the canoe");

    // The end post blocks a diagonal between two tread caps, while
    // the step out over the side has space to fall into the water.
    Trip side(w,hz,{3.42f,w.floorAt({3.42f,32.f},lane),32.f},-25.f);
    side.run(2.5f,forward());
    side.check(side.c.traverse.inWater()&&side.c.eye.z<30.4f,"caught on a dock end joint");
}
void shallows(const World& w,int hz){
    // The toes of a wader can still be below the gunwale at the apex
    // of a hop. Check both sides of a moored canoe and the steep gravel
    // fan at the corner of a landing without a boat.
    for(float side:{-1.f,1.f})for(bool moored:{true,false}){
        Trip r(w,hz,moored?vec3(side*1.329236f,6,30.944246f):vec3(side*1.852f,6,-41.097f),
               side*(moored?132.f:150.f));
        r.c.boat.center=moored?piers[side<0?5:6].berth():vec2(0,44);
        r.fall();
        r.check(r.c.traverse.wading()&&r.c.traverse.immersion<.9f,"expected a shallow takeoff");
        bool jumped=false;
        for(int i=0;i<hz+5;i++){
            auto in=forward();in.leap=i==0;
            auto before=r.c.feet();
            r.step(in);
            auto foot=r.c.feet();
            vec2 p=flat(foot);
            jumped|=r.c.traverse.flying();
            r.check(foot.y+.064f>=canoeTop(r.c.boat,p,.015f),"leapt through a gunwale");
            r.check(foot.y+.008f>=waterBed(p),"buried on the way up a shelf");
            r.check(foot.y+.065f>=dockFloor(p),"under the first tread");
            r.check(std::abs(foot.y-before.y)<std::max(.226f,r.dt*6.f),"abrupt step out of water");
        }
        r.check(jumped,"shallow hop did not lift off");
    }
}
void archJumps(const World& w,int hz){
    // A wader landing beside a soffit may still be much higher than the
    // gravel. Test both directions and approach either side of all spans.
    for(float z:bridges)for(float d:{-1.f,1.f})for(float x:{-3.44f,-3.31f,-2.89f,2.77f,3.02f,3.36f})
    for(float run:{.23f,.415f,.62f}){
        vec2 p{x,z-d*(bridgeWidth(z)+run)};
        float bed=waterBed(p);
        Trip r(w,hz,{p.x,bed,p.y},d>0?180.f:0.f);
        if(bed<=-.90f||bed>=-.015f||!waterClear(w,r.c.boat,p,.178f))continue;
        auto& t=r.c.traverse;
        t.immersion=t.waterDepth=-bed;
        auto in=forward();
        in.sprint=true;
        for(int i=0;i<hz;i++){
            in.leap=i==0;
            r.step(in);
            vec2 q=flat(r.c.eye);
            float cap=underpass(q+vec2(std::copysign(.178f,x),0));
            r.check(r.c.feet().y+walkHeight-.042f<=cap,"jumping wader inside bridge");
            if(t.inWater())r.check(waterClear(w,r.c.boat,q,.175f,r.c.feet().y),
                                   "wader wedged in a bridge support");
        }
        float start=r.c.eye.z;
        in.axis.y=-1;
        r.run(.5f,in);
        r.check((start-r.c.eye.z)*d>.18f,"could not back away from a low arch");
    }
    for(float x:{1.063005f,2.251575f}){
        float z=x<2.f?-27.156538f:-28.195601f;
        Trip r(w,hz,{x,-floatDepth,z},90);
        auto& t=r.c.traverse;
        t.phase=Traverse::Swim;
        t.immersion=floatDepth;
        t.waterDepth=-waterBed({x,z});
        t.swimBlend=1;
        auto in=forward();
        in.sprint=true;
        for(int i=0;i<2*hz;i++){
            in.grip=i%(hz/4)==0;
            r.step(in);
            r.check(r.c.eye.y+.045f<underpass(flat(r.c.eye)),"gripped inside an arch");
        }
        r.check(t.inWater(),"swimmer grabbed an inaccessible quay under the bridge");
    }
}
void gentleEntry(const World& w){
    // A hop out of waist-high water with very little downward speed
    // makes no splash. Its buoyancy still has to integrate continuously.
    Trip r(w,60,{-2.862074f,.551037f,-38.16983f},108.772858f);
    auto in=forward();in.sprint=true;
    bool jumped=false,swam=false;
    // Trigger at the original take-off depth, independent of how long
    // the dock steps took. Observe the full second after the hop.
    int takeoff=-1;
    for(int i=0;i<2*r.hz+62&&(takeoff<0||i<takeoff+62);i++){
        float oldY=r.c.eye.y;
        in.leap=takeoff<0&&r.c.traverse.wading()&&r.c.traverse.immersion>=.81f;
        if(in.leap){
            r.check(r.c.traverse.immersion<.85f,"missed waist-high takeoff depth");
            takeoff=i;
        }
        r.step(in);
        jumped|=r.c.traverse.flying();
        swam|=jumped&&r.c.traverse.swimming();
        r.check(std::abs(oldY-r.c.eye.y)<.135f,"low-speed entry snapped to swimming depth");
    }
    r.check(takeoff>=0&&takeoff<=2*r.hz&&swam,"did not hop from the gravel into deep water");
}
void flyToWater(const World& w,int hz){
    for(vec2 p:{vec2(.03f,23.f),vec2(0,0),vec2(2.91f,18.83f),pondCenter}){
        Trip r(w,hz,{p.x,15.f,p.y});
        r.c.fly=true;r.c.toggleFlight(w);
        r.check(r.c.traverse.flying()&&r.c.feet().y>14.99f,"exit flight skipped gravity");
        r.run(3.f);
        r.check(!r.c.traverse.flying()&&glm::distance(p,flat(r.c.eye))<.01f,"did not descend locally");
        if(p==vec2(0))r.check(r.c.feet().y>bridgeHeight(0,0)-.003f,"fell through bridge");
        else if(p.x>2.f)r.check(r.c.traverse.wading(),"no shallows below free camera");
        else r.check(r.c.traverse.swimming(),"flight over channel landed on bank");
    }
    Trip under(w,hz,{0,-.75f,0});
    under.c.fly=true;under.c.perspective(w,true);
    under.run(.81f);
    under.check(under.c.traverse.swimming()&&under.c.eye.y<.33f,"exit under arch moved onto bridge");
}
void mountainPools(const World& w){
    // Sample corners, edges and interiors of the actual water facets.
    // A pool must have a shallow bed even at the bevel of a cliff. The
    // free-falling sheets and spray aren't part of this surface set.
    int samples=0,wet=0;
    for(const auto& f:w.springs)for(int i=0;i<=8;i++)for(int j=0;j<=8-i;j++){
        vec2 p=f.a+f.u*(i/8.f)+f.v*(j/8.f);
        float level=w.springAt(p),bed=w.terrainAt(p);
        for(auto& d:w.nearDecks(p))
            if(d.height<level+.06f&&d.area.contains(p,.0004f))bed=std::max(bed,d.height);
        if(level<0||level-bed>=swimStop)throw std::runtime_error("unbacked spring");
        wet+=bed<level;
        samples++;
    }
    if(wet<20000)throw std::runtime_error("missing spring surfaces");
    for(int hz:{20,60,144}){
        for(vec2 p:{vec2(-41.35f,-17.17f),vec2(-39.85f,-17.11f),vec2(-37.16f,-17.09f)}){
            float y=w.springAt(p);
            Trip lip(w,hz,{p.x,y+.53f,p.y},90);
            lip.fall(-4.f);
            lip.check(lip.c.traverse.spring&&lip.c.feet().y>y-.074f,"fell through pool lip");
            lip.run(.56f,forward());
            lip.check(lip.c.traverse.flying()&&lip.c.feet().y<y-.2f,"waterfall acted as ground");
        }
        // Enter upstream of both walkways and cross the cascade between
        // them. The timber deck must remain above the head on both banks.
        vec2 start{-33.18f,-17.97f};
        Trip channel(w,hz,{start.x,w.terrainAt(start),start.y},90.f);
        int first=0,second=0;
        for(int k=0;k<hz*7&&channel.c.eye.x< -27.11f;k++){
            channel.step(forward());
            vec3 foot=channel.c.feet();
            bool a=foot.x> -32.65f&&foot.x< -30.60f;
            bool b=foot.x> -28.38f&&foot.x< -27.20f;
            if(!a&&!b)continue;
            first+=a;second+=b;
            channel.check(channel.c.traverse.spring&&foot.y<(a?5.91f:4.52f),"rose through timber bridge");
            channel.check(std::abs(w.footing(flat(foot),foot.y)-foot.y)<.01f,"sole on wrong layer");
        }
        channel.check(first>hz*.66f&&second>hz*.37f&&channel.c.eye.x>=-27.11f,"blocked below footbridge");
        channel.c.yaw=-90;
        channel.run(5.4f,forward());
        channel.check(channel.c.eye.x< -33.17f,"cannot wade back upstream");
        auto grab=forward();grab.grip=true;
        channel.run(1.83f,grab);
        channel.check(channel.c.eye.x< -34.35f&&channel.c.feet().y>9.35f,"failed to climb out of pool");
        channel.c.yaw=90;
        channel.run(1.6f,forward());
        channel.check(channel.c.eye.x> -32.6f&&channel.c.traverse.spring,"caught on lip during descent");
    }
    std::cout<<samples<<" spring samples and both timber underpasses OK\n";
}
void cargo(const World& w){
    // Replay the running jump. Measure the actual entry and continue
    // swimming against the hull, including the slower inflation period.
    for(int hz:{20,60,144})for(bool fast:{false,true}){
        vec3 start=fast?vec3(.54f,.925f,16.464f):vec3(-4.341660f,lane,17.456730f);
        Trip sail(w,hz,start,77.889076f);
        sail.c.pitch=-4.f;
        auto& t=sail.c.traverse;
        if(fast){
            // Start partway through a dive in a tailwind. At this speed
            // a substep can straddle the narrow upper edge of the boat.
            t.phase=Traverse::Glide;
            t.velocity={9.71f,-5.83f,-2.08f};
            t.wing=1;t.pitchTrim=1.26f;t.age=.88f;t.altitude=start.y;
        }
        int jump=int(std::round(8.f*hz/60)),open=int(std::round(26.f*hz/60));
        int wet=0;
        bool glided=false,folded=false;
        for(int i=0;i<(fast?hz/2:2*hz);i++){
            vec2 old=flat(sail.c.eye);
            sail.step({{0,1},!fast&&(i==jump||i==open),false,false,true});
            glided|=t.phase==Traverse::Glide;
            folded|=sail.last==TravelEvent::NoRoom;
            vec2 p=flat(sail.c.eye);
            sail.check(glm::distance(old,p)<12.f*sail.dt,"glider snapped across gunwale");
            sail.check(p.x<1.42f,"landed inside hull");
            if(t.swimming()){
                sail.check(waterClear(w,sail.c.boat,p,.17f,sail.c.feet().y),"swimming inside hull");
                ++wet;
            }
        }
        sail.check(glided&&t.swimming()&&wet>=hz*(fast?.28f:.61f),"missed water before gunwale");
        if(fast)sail.check(folded,"full-speed dive did not catch the side of the boat");
    }
    // A landing on a narrow lantern arm must not drop into the socket
    // below it. Standing on the end of a beam still supports the boot.
    for(vec2 p:{vec2(2.824f,-42.12608f),vec2(-2.512f,37.54576f)}){
        Trip tip(w,144,{p.x,9.5f,p.y},90);
        tip.fall();
        tip.check(tip.c.feet().y>1.81f,"missed top of lamp bracket");
        auto start=flat(tip.c.eye);
        tip.run(.47f,forward());
        tip.check(glm::distance(flat(tip.c.eye),start)>.15f,"pinned on lamp bracket");
    }
    // Drop from the gunwale onto the working deck beside the baskets.
    // Opposing surfaces must not reverse the horizontal motion each tick.
    for(int hz:{24,60,144}){
        Trip rim(w,hz,{-1.687494f,.522357f,3.811398f},-88.964523f);
        rim.c.traverse.perched=true;
        vec2 previous{};
        for(int i=0;i<int(.53f*hz);i++){
            vec2 p=flat(rim.c.eye);
            rim.step({{-1,.26f},false,false,false,true});
            vec2 step=flat(rim.c.eye)-p;
            rim.check(glm::dot(step,previous)>-.00032f,"lateral oscillation on cargo deck");
            previous=step;
        }
        rim.check(rim.c.feet().y>.22f,"missed cargo deck");
    }
}
void fallbacks(const World& w){
    // From a terminal-speed fall, include narrow slits beside a covered
    // barge, the edge of a canoe and the short end of a dock riser.
    int count=0;
    for(vec2 start:{vec2(-3.44f,-22.52f),vec2(-3.331f,-21.766f),vec2(-3.44f,-21.614f),
          vec2(1.369f,32.658f),vec2(1.52f,33.113f),vec2(1.672f,30.688f),vec2(1.868f,30.711f),
          vec2(-2.725f,33.416f),vec2(2.74f,33.416f),vec2(-3.483f,33.416f),vec2(2.769f,-45.565f)}){
        Trip r(w,20,{start.x,10.73f,start.y});
        r.fall();
        auto from=flat(r.c.eye);
        r.check(glm::distance(from,start)<.39f,"lost local contact point");
        bool free=false;
        for(int side=0;side<8&&!free;side++){
            Trip trial=r;
            trial.c.yaw=45.f*side;
            auto in=forward();
            in.leap=!trial.c.traverse.inWater();
            trial.run(.47f,in);
            free=glm::distance(flat(trial.c.eye),from)>.155f;
        }
        r.check(free,"trapped in water or between gunwales");
        count++;
    }
    // Centre a fast fall just inside the two ends of the merchant
    // boat. The body must finish settling on the deck and walk free.
    for(float z:{38.14991f,41.69888f}){
        Trip r(w,60,{-2.617f,9.5f,z},90);
        r.c.traverse.phase=Traverse::Air;
        r.c.traverse.velocity.y=-22.f;
        for(int i=0;i<60;i++){
            vec2 p=flat(r.c.eye);
            r.step();
            r.check(glm::distance(p,flat(r.c.eye))<.115f,"abrupt gunwale contact");
        }
        r.check(!r.c.traverse.flying()&&r.c.feet().y>.22f,"missed merchant deck");
        vec2 p=flat(r.c.eye);
        r.run(.56f,forward());
        r.check(glm::distance(p,flat(r.c.eye))>.25f,"pinned on merchant deck");
    }
    for(auto p:{vec3(-6.4f,1.614f,39.06f),vec3(6.07f,1.513f,15.32f),
        vec3(6.5f,1.513f,38.94f),vec3(-5.54f,4.41f,28.31f)}){
        Trip r(w,20,{p.x,54.f,p.z});
        r.c.traverse.phase=Traverse::Air;
        r.c.traverse.velocity.y=-22;
        r.run(3.f);
        r.check(r.c.traverse.perched&&r.c.feet().y>p.y-.02f&&glm::distance(flat(p),flat(r.c.eye))<.29f,
                "fell between adjacent props");
        ++count;
    }
    std::cout<<count<<" narrow contacts\n";
}
void recording(const World& w){
    Camera c;
    RiverReel reel;
    WaterTrail trail;
    int cuts=0,entries=0,first=0,strokes=0;
    bool water=false;
    for(int frame=0;frame<riverSeconds*60;frame++){
        float seconds=frame/60.f;
        unsigned id=c.relocation;
        reel.seek(c,w,Weather{},seconds);
        bool cut=id!=c.relocation;
        cuts+=cut;
        const auto& t=c.traverse;
        if(t.inWater()&&!water)entries++;
        if(t.swimming()&&!c.thirdPerson)first++;
        // A swimmer can tread water at a moored boat indefinitely. Check
        // real progress in both takes, including the first-person stroke.
        if(frame==6*60)check(t.wading()&&t.immersion>.18f,c,"missed gravel stop");
        if(frame==8*60)check(t.swimming()&&std::abs(c.eye.x)<.36f,c,"swimmer outside channel");
        if(frame==13*60)check(t.swimming()&&!c.thirdPerson&&c.eye.z<-.6f&&t.velocity.z<-1.f,
                              c,"missed bridge swim");
        if(frame==22*60)check(!t.controlling()&&c.eye.x<-bank&&c.eye.z<-6.f&&c.feet().y>=lane-.01f,
                              c,"missed west quay");
        WaterTrail::Data data{};
        trail.sample(data,c,seconds,cut);
        check(data.state.z<=WaterTrail::capacity&&(!cut||!data.state.z),c,"wake leaked across cut");
        if(t.inWater()&&data.state.z>1)strokes++;
        water=t.inWater();
    }
    check(cuts==2&&entries==2&&first>125&&strokes>460&&!c.traverse.controlling()&&c.eye.x>bank,c,
          "river demonstration did not reach the far bank");
}
}
int main(){
    try{
        World w;w.build();
        for(int hz:{20,60,144}){
            stairs(w,hz);
            channel(w,hz);
            crossQuay(w,hz);
            obstacles(w,hz);
            dockCorners(w,hz);
            flyToWater(w,hz);
            archJumps(w,hz);
            shallows(w,hz);
        }
        cargo(w);
        mountainPools(w);
        gentleEntry(w);
        fallbacks(w);
        recording(w);
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
