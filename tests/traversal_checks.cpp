#include "ascent.hpp"
#include "camera_rig.hpp"
#include "traveler.hpp"
#include <iostream>
#include <stdexcept>
#include <cmath>

using namespace zh;
namespace {
void check(bool result,const char* why){
    if(!result)throw std::runtime_error(why);
}
bool near(float a,float b,float d=.035f){return std::abs(a-b)<d;}
struct Run {
    const World& w;
    float dt;
    Camera c;
    WalkInput feet;
    Weather wind;
    TravelEvent event{};
    explicit Run(const World& world,int hz=60):w(world),dt(1.f/hz){}
    void place(vec3 p,float yaw){
        c.jump(startView);
        c.eye=p+up(eyeHeight);
        c.bodyYaw=c.yaw=yaw;
        c.pitch=-4.f;
        c.thirdPerson=true;
    }
    void step(vec2 axis={},bool jump=false,bool grip=false,bool follow=false,bool run=false,bool slow=false,bool steer=false){
        auto prev=c.eye;
        if(traverse(c,w,wind,{axis,jump,grip,follow,run,slow,steer},dt,event))feet.reset();
        else{
            feet.move(w,c,axis,2.15f,run,slow,dt,true);
            trackFoot(c,w,prev,dt);
        }
        auto& m=c.traverse;
        check(std::isfinite(glm::length(c.eye))&&std::isfinite(c.bodyYaw)&&
              std::isfinite(glm::length(m.velocity)),"non-finite player state");
        check(m.stamina>=0&&m.stamina<=1&&m.wing>=0&&m.wing<=1,"stamina or wing out of range");
    }
    void wait(float seconds,vec2 axis={}){
        for(int i=0;i<int(seconds/dt+.5f);++i)step(axis);
    }
    void land(float seconds,vec2 axis={}){
        for(int i=0;i<int(seconds/dt+.5f)&&c.traverse.active();++i)step(axis);
        check(!c.traverse.active(),"no safe landing");
    }
};

void holds(){
    World wall;
    wall.barrier({10,12,7},{6,24,.28f});
    wall.indexPaths();
    for(int fps:{20,30,60,144}){
        Run r(wall,fps);
        r.place({10,lane,7.64f},0);
        r.c.thirdPerson=false;
        auto& t=r.c.traverse;
        r.step();
        check(!t.active()&&t.nearby,"missing wall prompt");
        r.step({},false,true);
        check(t.climbing()&&r.c.following(),"first-person grip did not expose the climber");
        r.wait(1.8f,{0,1});
        check(near(r.c.feet().y,3.64f,.12f)&&near(r.c.eye.z,7.44f),"vertical climbing speed or contact");
        auto start=r.c.feet();
        r.wait(.4f);
        check(r.c.feet()==start,"letting go of the axis must hold on");
        r.wait(.61f,{1,0});
        check(near(r.c.feet().y,start.y)&&r.c.eye.x>start.x+.63f,"sideways traverse failed");
        auto height=r.c.feet().y;
        r.step({},false,false,true);
        r.wait(.57f);
        check(t.autoUp&&r.c.feet().y>height+.7f,"auto-ascent");
        r.step({0,-1});
        check(!t.autoUp,"down did not override auto-ascent");
        r.wait(.23f,{0,-1});
        auto p=r.c.feet();
        r.step({0,1},true);
        r.wait(.16f,{0,1});
        check(t.phase==Traverse::Air&&r.c.eye.z>p.z+.43f&&t.velocity.z>2,"kick lost to held uphill input");
        r.land(2);
        check(near(r.c.feet().y,lane)&&!r.c.following(),"landing failed to restore first person");

        r.place({10,lane,7.64f},0);
        r.step({},false,true);
        r.wait(1.6f,{0,1});
        r.step({},false,true);
        check(t.phase==Traverse::Air&&t.velocity.y<0,"release failed");
        r.wait(.24f,{0,1});
        r.step({0,1},false,true);
        check(t.climbing(),"airborne re-grab");
        r.wait(.2f);
        for(int i=0;i<14*fps&&t.climbing();++i)r.step({0,1});
        check(t.phase==Traverse::Air&&t.exhausted&&t.stamina==0&&r.event==TravelEvent::Tired,
              "depleted stamina didn't drop the climber");
        r.wait(.21f);
        r.step({},true);
        check(t.phase==Traverse::Air&&r.event==TravelEvent::Tired,"empty wing exploit");
        r.land(3.f);
        check(t.exhausted&&t.stamina==0,"recharged midair");
        r.wait(.22f);
        check(t.stamina==0,"regeneration needs a brief rest");
        r.wait(2.9f);
        check(!t.exhausted&&t.stamina==1.f,"rest did not regenerate stamina");
    }
}

void jumpAndWind(){
    World open;
    for(int hz:{20,30,60,144}){
        Run r(open,hz);
        r.place({8,lane,8},0);
        r.step({},true);
        auto& t=r.c.traverse;
        check(t.phase==Traverse::Air,"jump did not start");
        float apex=lane;
        for(int i=1;i<2*hz&&t.active();++i){
            r.step();
            apex=std::max(apex,r.c.feet().y);
        }
        check(near(apex,lane+1.08f,.018f)&&!t.active()&&near(r.c.feet().y,lane),"jump arc varies with frame rate");
        r.wait(.2f);
        r.step({},true);
        r.wait(.2f);
        r.step({},true);
        check(t.phase==Traverse::Glide,"second jump did not unfurl kite");
        r.land(1.2f);
        check(t.wing==0&&!t.perched,"ground landing left kite open");
    }
    Run a(open),b(open);
    a.wind.angle=90;b.wind.angle=-90;
    a.wind.wind=b.wind.wind=2.f;
    for(auto r:{&a,&b}){
        r->place({6,28,12},0);
        r->step({0,1},true);
        r->wait(.38f,{0,1});
        r->step({},true);
        r->wait(1.1f);
        check(r->c.traverse.phase==Traverse::Glide&&r->c.traverse.wing==1,"wing closed in free air");
    }
    check(glm::length(a.c.eye-b.c.eye)>1.29f,"wind did not affect trajectory");
    auto& m=a.c.traverse;
    a.wait(.61f,{1,0});
    check(m.bank>.8f&&a.c.bodyYaw>38.f&&a.c.yaw>38.f,"glide is not steerable");
    float flown=m.glideMeters;
    a.step({},true);
    a.wait(.29f);
    check(flown>6.f&&near(flown,m.glideMeters,.001f),"folded distance included");
    check(m.phase==Traverse::Air&&m.wing==0,"voluntary folding");
    a.step({},true);
    a.wait(.56f);
    check(m.phase==Traverse::Glide&&m.velocity.y> -4.7f,"cannot reopen and arrest a fall");
    check(m.glideMeters>flown+1.6f,"reopening lost the first leg");
    a.c.yaw=a.c.bodyYaw-86;
    float yaw=a.c.yaw;
    for(int i=0;i<66;++i)a.step({},false,false,false,false,false,true);
    check(near(a.c.yaw,yaw)&&std::abs(a.c.bodyYaw-yaw)<7.f,"mouse flight steering");
    b.c.traverse.stamina=.003f;
    b.wait(.2f);
    check(b.c.traverse.phase==Traverse::Air&&b.c.traverse.exhausted,"tired glider kept flying");
}

void wingDynamics(){
    World w;
    vec3 reference{};
    for(int hz:{20,30,60,144}){
        Run r(w,hz);
        r.wind.wind=0;
        auto& c=r.c;
        auto& t=c.traverse;
        auto speed=[&]{return std::hypot(t.velocity.x,t.velocity.z);};
        auto cruise=[&](float height=62.f){
            r.place({7,height,27},0);
            t.phase=Traverse::Glide;
            t.age=t.wing=1;
            t.altitude=height-lane;
            t.velocity={0,-3.78f,-4.74f};
        };

        // A jump from rest must accelerate as the spars spread. A turn
        // at takeoff must still carry the momentum of the previous step.
        r.place({7,lane,27},0);
        r.step({},true);r.wait(.32f);r.step({},true);
        check(t.phase==Traverse::Glide&&speed()<20*r.dt&&t.velocity.y>0,"instant speed on opening");
        r.wait(.25f);
        check(speed()>2.5f&&speed()<4.3f,"standing launch lost the lip");
        r.place({7,lane,27},0);
        t.velocity={0,0,-4.8f};
        r.step({1,0},true,false,false,true);
        check(t.velocity.z< -2.8f&&t.velocity.x>1,"side jump cancelled a running stride");

        cruise();
        r.wait(.5f,{1,0});
        float yaw=c.bodyYaw,track=glm::degrees(std::atan2(t.velocity.x,-t.velocity.z));
        check(t.bank>.9f&&track>15&&yaw-track>3&&yaw-track<15,"bank rotated the velocity instantly");
        r.wait(.5f);
        check(c.bodyYaw>yaw+9&&t.bank<.08f,"yaw stopped instantly or stuck on release");
        r.wait(.5f,{-1,0});r.wait(.5f);
        check(std::abs(c.bodyYaw)<2&&near(speed(),4.74f,.1f),"countersteer failed to level the wing");
        if(hz==20)reference=c.eye;
        else check(glm::distance(reference,c.eye)<.025f,"turn radius varied with frame rate");

        cruise();
        r.wait(2,{0,1});
        check(speed()>7&&speed()<7.7f&&t.velocity.y< -5,"dive did not trade height for speed");
        r.wait(.2f,{0,-1});
        check(speed()>6.4f&&t.velocity.y> -5,"braking discarded forward momentum");
        r.wait(1.8f,{0,-1});
        check(near(speed(),2.4f,.12f)&&near(t.velocity.y,-2.18f,.14f),"braked glide did not settle");
        r.wait(2);
        check(near(speed(),4.74f,.1f)&&near(t.velocity.y,-3.78f,.1f),"neutral glide did not recover");

        cruise();
        t.phase=Traverse::Air;t.wing=0;t.velocity={0,-22,-3.1f};
        r.step({},true);
        check(t.velocity.y< -21&&speed()>3,"late opening teleported into normal flight");
        r.wait(1.5f);
        check(t.phase==Traverse::Glide&&t.velocity.y> -4.4f&&t.velocity.y< -2&&c.feet().y<49,
              "deep fall had no finite stopping distance");
        cruise(lane+3);
        float approach=0;
        for(int i=0;i<hz&&t.flying();++i){approach=speed();r.step();}
        check(!t.active()&&approach>3&&approach<4.25f,"missing or excessive landing flare");

        // Start in established flight, out of reach of a jump impulse.
        // Folding and reopening while circling in still air must never
        // pump mechanical energy into the glide, even at low frame rates.
        cruise();
        auto energy=[&]{return c.feet().y*13.6f+.5f*glm::dot(t.velocity,t.velocity);};
        for(int i=0;i<6*hz;++i){
            float before=energy();
            vec3 v=t.velocity;
            r.step({.8f*sinf(1.4f*i/hz),i<2*hz?1.f:i<4*hz?-1.f:0.f},i>=4*hz&&i%(hz/4)==0);
            check(t.flying()&&t.velocity.y<=0&&energy()<=before+.001f,"reopening gained energy");
            check(glm::distance(v,t.velocity)<33*r.dt,"velocity jumped during a fold or turn");
        }
    }
}

void wingClearance(){
    for(float offset:{-.91f,.86f}){
        World eave;
        eave.barrier({9,10.35f,7+offset},{.15f,.64f,.08f});
        eave.indexPaths();
        Run r(eave);
        r.place({9,8,7},0);
        r.c.traverse.phase=Traverse::Air;
        r.step({},true);
        check(r.event==TravelEvent::NoRoom,"bow or trailing edge opened through the eave");
    }

    // A tailwind can carry the pilot nearly a metre while stowing the
    // sail. Check the actual fabric, fittings and bar, not just the feet.
    World w;
    w.barrier({7,12,20},{22,24,.1f});
    w.indexPaths();
    Traveler actor(Traveler::Output::Palette);
    actor.setWorld(&w);
    for(int hz:{20,60,144})for(bool dive:{false,true}){
        Run r(w,hz);
        r.place({7,15,27},0);
        auto& t=r.c.traverse;
        t.phase=Traverse::Glide;
        t.age=t.wing=1;t.altitude=14;
        t.velocity=dive?vec3(0,-5.7f,-9.32f):vec3(0,-3.78f,-4.74f);
        t.pitchTrim=dive?1.f:0.f;
        r.wind.angle=-90;r.wind.wind=dive?3.f:0.f;r.wind.rain=dive?1.f:0.f;
        actor.setWind(r.wind.direction()*r.wind.speed());
        actor.reset(r.c.feet(),0);
        actor.traversal(r.c,0);
        bool folded=false;
        for(int i=0;i<2*hz&&t.flying();++i){
            r.step({0,dive?1.f:0.f},false,false,false,dive);
            actor.traversal(r.c,r.dt);
            folded|=r.event==TravelEvent::NoRoom;
            check(r.c.eye.z>20.17f,"pilot crossed wall while folding");
            for(const auto& v:actor.wing().v)check(v.p.z>=20.05f,"folding wing crossed wall");
            if(actor.wing().v.empty())break;
        }
        check(folded&&actor.wing().v.empty()&&t.phase==Traverse::Air,"sail jammed against wall");
    }
}

void edges(){
    World w;
    w.deck({9,3.72f,7},5,2,"gallery");
    w.indexPaths();
    Run r(w);
    r.place({9,lane,7},0);
    r.step({},true);
    r.wait(.31f);
    check(r.c.eye.y<3.52f,"head passed through gallery");
    r.step({},true);
    check(r.event==TravelEvent::NoRoom&&r.c.traverse.phase==Traverse::Air,"deployed under a ceiling");
    r.land(2.f);
    r.place({9,7,7},0);
    r.step({},true);
    r.land(2.f);
    check(near(r.c.feet().y,3.72f),"fall missed thin landing");
    r.place({9,2.67f,8.5f},0);
    r.c.traverse.phase=Traverse::Air;
    r.c.traverse.velocity={0,-1,-5};
    r.wait(.16f,{0,1});
    check(r.c.eye.z>=7.996f,"flew through a balcony from the side");

    World alley;
    alley.barrier({7.36f,2.95f,8},{.18f,6,5});
    alley.barrier({10.64f,2.95f,8},{.18f,6,5});
    alley.indexPaths();
    Run narrow(alley);
    narrow.place({9,lane,8},0);
    narrow.step({},true);
    narrow.wait(.32f);
    narrow.step({},true);
    check(narrow.event==TravelEvent::NoRoom,"wings opened through both walls");

    // Reproduce the narrow slot beside the rear of a shop. A sole can
    // catch the coping, but the body cannot fit between these obstacles.
    for(int rate:{20,60,144})for(float gap:{.21f,.58f}){
        World slot;
        slot.barrier({9.75f,1.53f,7},{.50f,1.06f,3.f});
        slot.barrier({10.10f+gap,2.95f,7},{.20f,5.90f,3.f});
        slot.indexPaths();
        Run trial(slot,rate);
        trial.place({10.032f,4.3f,7},90);
        trial.c.traverse.phase=Traverse::Air;
        trial.c.traverse.velocity={0,-6,0};
        trial.land(1.f);
        if(gap>.5f){
            check(near(trial.c.feet().y,lane),"snapped onto an unobstructed ledge");
            continue;
        }
        check(trial.c.traverse.perched&&near(trial.c.feet().y,2.06f),"fell into slot");
        trial.wait(.29f,{0,1});
        check(!trial.c.traverse.active()&&trial.c.eye.x<=10.008f,"stepped into slot");
        trial.c.yaw=-90;
        trial.wait(1.4f,{0,1});
        check(!trial.c.traverse.active()&&trial.c.eye.x<9.1f&&near(trial.c.feet().y,lane),
              "could not dismount away from the wall");
    }
}

void peakWalk(const World& w){
    vec3 landing{};
    for(int hz:{20,30,60,120,144}){
        Run r(w,hz);
        peakTrip(r.c,false);
        auto& t=r.c.traverse;
        check(ordinaryFoot(w,{r.c.eye.x,r.c.eye.z},r.c.feet().y),"blocked mountain start");
        int count=0;
        for(int i=0;i<39*hz&&count<4;i++){
            bool grab=t.nearby&&t.stamina>.97f&&!t.active();
            bool moving=t.stamina>.97f||t.climbing();
            bool pulling=t.phase==Traverse::Mantle;
            r.step({0,moving?1.f:0.f},false,grab);
            if(pulling&&!t.active()){
                check(near(r.c.feet().y,peak::ledges[count].top)&&!t.exhausted,"wrong terrace height");
                ++count;
            }
        }
        check(count==4,"cannot walk and climb to the summit");
        r.wait(1.8f);
        r.c.yaw=90;
        r.wait(.35f,{0,1});
        r.step({0,1},true);
        r.wait(.36f,{0,1});
        r.step({},true);
        check(t.phase==Traverse::Glide,"summit launch blocked");
        r.wait(5.f);
        check(t.phase==Traverse::Glide&&r.c.eye.x> -19.f&&r.c.eye.y>23.f&&t.stamina<.86f,
              "glider blocked before reaching town");
        r.land(7.f);
        vec3 end=r.c.feet();
        check(end.x>6.f&&end.x<12.f&&end.y>7.1f&&t.perched,"missed east roof");
        check(t.landedGlide()&&t.glideMeters>50.f&&t.glideMeters<58.f,"unexpected flight distance");
        check(hz==20||glm::distance(landing,end)<.56f,"flight landing depends on frame rate");
        landing=end;
        r.wait(.36f,{0,1});
        check(t.perched&&r.c.eye.x>end.x+.28f&&r.c.feet().y>7.f,"cannot walk uphill on tiles");
        r.c.yaw=-90.f;
        r.step({0,1},true);
        r.wait(.31f,{0,1});
        r.step({},true);
        check(t.phase==Traverse::Glide&&t.glideMeters<.5f,"roof relaunch kept old flight");
    }
    // The shortcut needs to work for a standing launch without a run-up.
    Run r(w);
    peakTrip(r.c,true);
    r.step({},true);
    r.wait(.34f);
    r.step({},true);
    r.wait(2.61f);
    check(r.c.traverse.phase==Traverse::Glide&&r.c.eye.x> -35.f,"standing launch from the marker");
    std::cout<<"Four ledges and cross-town flight at five rates, roof at "<<landing.y<<" m\n";
}
void summitApproaches(const World& w){
    // The red knots are visual guides. The whole width remains usable,
    // including the edges of the mountain path next to the lamp bases.
    int launched=0;
    for(int rate:{24,60,120})for(bool sprint:{false,true})for(int line=-12;line<=12;++line){
        Run r(w,rate);
        peakTrip(r.c,false);
        r.c.eye.z+=.09f*line;
        auto& t=r.c.traverse;
        check(ordinaryFoot(w,{r.c.eye.x,r.c.eye.z},r.c.feet().y),"unsupported trailhead");
        for(int i=0;i<40*rate;++i){
            bool ready=t.stamina>.97f;
            bool grab=ready&&!t.active()&&t.nearby;
            r.step({0,ready||t.climbing()?1.f:0.f},false,grab,false,sprint);
            if(!t.active()&&near(r.c.feet().y,peak::summit.y))break;
        }
        if(t.active()||!near(r.c.feet().y,peak::summit.y)){
            std::cerr<<"Approach "<<line<<" at "<<rate<<" Hz, sprint "<<sprint
                     <<" ended at "<<r.c.eye.x<<", "<<r.c.feet().y<<", "<<r.c.eye.z<<"\n";
            check(false,"a trail decoration blocked ascent");
        }
        r.wait(.46f);
        r.c.yaw=peak::summitYaw;
        r.step({},true);r.wait(.31f);r.step({},true);r.wait(.89f);
        check(t.phase==Traverse::Glide&&r.c.eye.x>peak::summit.x+3.f,"obstructed launch");
        ++launched;
    }
    std::cout<<launched<<" offset ascents and launches OK\n";
}
void windyLandings(const World& w){
    int launches=0;
    for(int rate:{20,60,144})for(int weather=0;weather<Weather::count;weather++)
        for(int i=0;i<45;i++){
            Run r(w,rate);
            r.wind.choose(weather,true);
            r.wind.wind=.35f+(i%6)*.52f;
            r.wind.angle=7.f*i;
            peakTrip(r.c,true);
            r.c.yaw=r.c.bodyYaw=34.f+i*2.5f;
            auto& t=r.c.traverse;
            bool opened=false;
            unsigned relocation=r.c.relocation;
            for(int f=0;f<25*rate;f++){
                float seconds=f*r.dt;
                bool jump=f==0||f==int(.31f*rate+.5f);
                vec2 stick{};
                if(seconds>1.4f&&seconds<2.6f)stick.x=.14f*(i%5-2);
                bool piloting=t.phase==Traverse::Glide;
                if(piloting)stick.y=(i%4-1)*.18f;
                r.step(stick,jump,false,false,piloting&&i%9==0);
                opened|=t.phase==Traverse::Glide;
                if(!t.active()||t.swimming())break;
            }
            check(opened&&(!t.active()||t.swimming())&&relocation==r.c.relocation,
                  "could not land locally on earth, a building or in water");
            // Neither falling onto a roof nor surfacing beside a hull
            // may leave the player trapped or change the relocation id.
            auto canLeave=[&](bool hop){
                for(int dir=0;dir<8;dir++){
                    Run trial=r;
                    trial.c.yaw=trial.c.bodyYaw=dir*45.f;
                    trial.wait(.15f);
                    for(int k=0;k<rate;++k){
                        trial.step({0,1},hop&&k==0);
                        if(trial.c.relocation!=r.c.relocation)break;
                        vec3 d=trial.c.eye-r.c.eye;
                        if(d.x*d.x+d.z*d.z>sq(.45f))return true;
                    }
                }
                return false;
            };
            check(canLeave(false)&&canLeave(true),"trapped after a landing");
            ++launches;
        }
    std::cout<<launches<<" launches in crosswinds, landing exits OK\n";
}
void balance(){
    World wall;
    wall.barrier({10,1.53f,7},{5,1.06f,.118f});
    wall.indexPaths();
    for(int hz:{20,60,144})for(float tilt:{-14.f,14.f}){
        Run r(wall,hz);
        r.place({8.f,2.06f,7.045f},90.f+tilt);
        r.c.traverse.perched=true;
        r.wait(1.8f,{0,1});
        check(r.c.traverse.perched&&r.c.eye.x>10.6f&&near(r.c.eye.z,7,.003f),
              "minor camera yaw knocked walker off the rail");
        check(near(r.c.yaw,90.f+tilt,.0001f),"balance steered the camera");
        r.wait(.23f,{1,0});
        check(r.c.traverse.phase==Traverse::Air,"cannot walk off the rail");
        r.land(1.5f);
        check(near(r.c.feet().y,lane),"rail dismount missed street");
    }
}
void town(const World& w){
    Run r(w);
    auto& t=r.c.traverse;
    r.place({.562f,bridgeHeight(.562f,0),.86f},180);
    r.step({},false,true);
    r.land(1.6f);
    check(t.perched&&near(r.c.feet().y,bridgeHeight(.562f,0)+.889f),"bridge cap not reachable");
    auto p=r.c.eye;
    r.c.yaw+=12.f;
    r.wait(.31f,{-1,0});
    r.c.yaw-=12.f;
    check(t.perched&&r.c.eye.x-p.x>.33f,"cannot balance along the handrail");
    r.wait(.19f);
    r.step({0,1},true);
    auto cut=r.c.relocation;
    for(int i=0;i<180&&!t.inWater();i++)r.step({0,1});
    check(r.event==TravelEvent::Water&&t.inWater()&&std::abs(r.c.eye.x)<bank&&
          r.c.relocation==cut,"the bridge jump did not end in the river");
    auto start=r.c.eye;
    r.wait(3);
    check(t.inWater()&&glm::distance(vec2(start.x,start.z),vec2(r.c.eye.x,r.c.eye.z))<.58f&&
          cut==r.c.relocation,"idle swimmer teleported out of the water");

    r.place({6.2f,lane,18.8f},90);
    r.step({0,1},false,true);
    r.land(5,{0,1});
    check(r.c.feet().y>5.48f&&t.perched,"flower box blocked the balcony");
    r.place({-5.996f,lane,-18.617f},-90);
    r.step({0,1},false,true);
    r.land(9,{0,1});
    check(r.c.feet().y>5.48f,"missed upper facade past balcony return");

    r.place({-10.05f,lane,-37.466f},0);
    r.step({0,1},false,true);
    r.land(7,{0,1});
    check(t.perched&&near(r.c.feet().y,9.802f),"could not top out on the stone gable cap");
    // An indoor beam with a second floor overhead must not allow the
    // outside gable assist to pull a character through the ceiling.
    r.place({-6.639f,lane,-24.072f},0);
    r.step({0,1},false,true);
    r.wait(3,{0,1});
    check(t.phase==Traverse::Climb&&t.reroute>0&&r.c.feet().y<2.28f,"climbed through a floor");
    r.step({0,-1},false,true);
    r.land(2);

    r.place({4.91f,lane,18.8f},0);
    r.step({},false,true);
    check(!t.active()&&r.event==TravelEvent::Miss,"snapped to empty air");
    r.step({0,1},true);
    r.c.toggleFlight(w);
    check(r.c.fly&&!t.active()&&!t.perched,"flight inherited walking physics");
    r.c.jump(startView);
    check(!t.active()&&!r.c.fly&&t.stamina==1,"return left traversal active");
}
void cameraPath(const World& w){
    CameraRig rig(w);
    Camera c;
    Options opt;
    AscentReel reel;
    float priorArm=0,priorFov=0;
    int climb=0,air=0,glide=0,mantle=0;
    float best=0,biggestCut=0;
    for(int i=0;i<ascentSeconds*60;++i){
        float time=i/60.f;
        reel.seek(c,w,opt.air,time);
        Lens v=rig.evaluate(c,opt,time,16.f/9.f);
        check(std::isfinite(glm::length(v.view.eye))&&std::isfinite(v.arm),"invalid lens above town");
        const auto& m=c.traverse;
        if(m.phase==Traverse::Climb)++climb;
        if(m.phase==Traverse::Mantle)++mantle;
        if(m.phase==Traverse::Air)++air;
        if(m.phase==Traverse::Glide)++glide;
        if(!v.cut){
            biggestCut=std::max(biggestCut,std::abs(v.arm-priorArm));
            check(std::abs(v.view.fov-priorFov)<.88f,"field of view popped on landing");
        }
        priorArm=v.arm;priorFov=v.view.fov;
        if(time>35&&time<42)best=std::max(best,v.arm);
        if(i==45*60)check(m.perched&&c.feet().y>7.f,"replay failed to reach roof");
        if(i==50*60)check(m.perched&&c.feet().y>3.7f,"missed bridge railing");
        if(i==57*60)check(m.climbing()&&v.arm>2.4f,"camera caught the balcony rim");
        if(i==58*60)check(m.phase==Traverse::Air&&c.feet().y>4.f,"no outward wall jump");
        if(i==60*60)check(!m.active()&&c.eye.x<4.f,"failed to land on narrow bank");
        if(i==65*60)check(m.phase==Traverse::Glide&&m.bank>.35f,"failed to bank the kite");
        if(i==68*60+24)check(m.phase==Traverse::Air&&m.wing<.05f,"wing would not stow");
        if(i==70*60)check(m.phase==Traverse::Glide&&m.wing>.99f,"wing did not reopen");
        if(i==73*60+18)check(v.arm>3.f&&m.flying(),"branches collapsed the camera");
    }
    check(biggestCut<.14f,"abrupt camera change near a roof, railing or tree");
    check(!c.traverse.active()&&c.eye.x>4.f&&c.eye.x<7.f&&near(c.feet().y,lane),"missed east street");
    check(climb>980&&glide>510&&mantle>152&&air>52&&best>5.f,"incomplete ascent replay");
    std::cout<<"Replay: "<<climb<<" wall frames, "<<glide<<" in flight; peak change in boom "
             <<biggestCut<<" m\n";
}
}
int main(){
    try{
        holds();jumpAndWind();wingDynamics();wingClearance();edges();
        World w;w.build();
        peakWalk(w);summitApproaches(w);windyLandings(w);town(w);balance();cameraPath(w);
        std::cout<<"Grip, release, kick, exhaustion, wind, ledges, in-place water entry and landing OK\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
