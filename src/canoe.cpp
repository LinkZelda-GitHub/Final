#include "canoe.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
vec2 flat(vec3 p){return {p.x,p.z};}
vec3 point(vec2 p,float h){return {p.x,h,p.y};}
float ease(float x){return glm::smoothstep(0.f,1.f,x);}
// Save a little more time for taking the paddle off its rests.
// In reverse, the paddle settles before the feet turn for the bank.
float transferWeight(float phase){
    float u=glm::clamp(phase,0.f,1.f);
    return u+.065f*(u-glm::smoothstep(.60f,1.f,u));
}
float turnTo(float a,float b){return std::remainder(b-a,360.f);}
float parallel(float angle){return 180.f*std::round(angle/180.f);}
float damp(float a,float target,float rate,float dt){
    return glm::mix(a,target,1.f-std::exp(-rate*dt));
}
// A failed probe gives the outward normal as well as the obstruction.
// Use the normal of the actual hull or wall, including curved barges at
// oblique angles. The same inflated discs guide the bow, stern and oar.
bool openDisc(const World& w,vec2 p,float radius,vec2* wall=nullptr){
    auto stop=[&](vec2 normal){if(wall)*wall=normal;return false;};
    // The gates at both ends of the canal are solid.
    if(std::abs(p.y)+radius>44.6f)return stop({0,-glm::sign(p.y)});
    if(std::abs(p.x)+radius>bank-.115f)return stop({-glm::sign(p.x),0});
    auto outside=[&](float z,float across,float along){
        float x=std::abs(p.x)+radius-across,y=along+radius-std::abs(p.y-z);
        if(x<=0||y<=0)return true;
        return stop(x<y?vec2(-glm::sign(p.x),0):vec2(0,glm::sign(p.y-z)));
    };
    if(std::abs(p.x)+radius>2.25f)for(const auto& pier:piers)
        if(p.x*pier.side>0&&!outside(pier.z,2.25f,1.67f))return false;
    for(float z:bridges){
        // Keep inside the open bay between the timber trestles.
        if(!outside(z,z==0?2.64f:1.89f,bridgeWidth(z)+.165f))return false;
    }
    for(const auto& o:w.hulls){
        if(std::abs(p.y-o.center.y)>3.48f+radius)continue;
        vec2 d=p-o.center;
        vec2 cross{o.c,-o.s},axis{o.s,o.c};
        float x=glm::dot(d,cross),z=glm::dot(d,axis);
        float end=2.94f+radius-std::abs(z);
        if(end<0)continue;
        float taper=std::max(0.f,std::abs(z)-radius);
        float side=.867f-.57f*sq(taper/2.86f)+radius-std::abs(x);
        if(side<=0)continue;
        if(wall){
            float gradient=1.14f*taper/sq(2.86f)*glm::sign(z);
            *wall=end<side?axis*glm::sign(z):glm::normalize(cross*glm::sign(x)+axis*gradient);
        }
        return false;
    }
    return true;
}
bool clearHull(const World& w,vec2 center,float yaw,vec2* wall=nullptr,float margin=0){
    vec2 f{sinf(glm::radians(yaw)),-cosf(glm::radians(yaw))};
    if(!openDisc(w,center,.452f+margin,wall))return false;
    for(float s:{-1.f,1.f}){
        for(auto part:{vec2(.364f,.441f),vec2(.721f,.399f),vec2(.982f,.311f),vec2(1.18f,.197f)})
            if(!openDisc(w,center+s*f*part.x,part.y+margin,wall))return false;
    }
    return true;
}
// Probe at the height of the blades. Tuck up the end on the bank side
// and take a shorter stroke with the outboard end along a wall or barge.
float clearance(const World& w,const Canoe& b,float side){
    auto f=b.forward(),r=vec2(-f.y,f.x)*side;
    float pressure=0.f;
    for(float ahead:{-.09f,.21f,.51f}){
        vec2 p=b.center+ahead*f;
        for(int i=0;i<5;i++){
            float distance=.55f+.166f*i;
            if(!openDisc(w,p+distance*r,.082f)){
                pressure=std::max(pressure,1.f-.177f*i);break;
            }
        }
    }
    return glm::smoothstep(.29f,.735f,pressure);
}
// Body axes rotate with the canoe. Reprojecting the previous world
// velocity preserves momentum on the outside of a turn. More resistance
// across the keel then eases the moving boat onto its new course.
vec2 transverse(vec2 f){return {-f.y,f.x};}
vec2 velocity(const Canoe& b){
    vec2 f=b.forward();
    return f*b.speed+transverse(f)*b.drift;
}
void setVelocity(Canoe& b,vec2 v){
    auto f=b.forward();
    b.speed=glm::dot(v,f);
    b.drift=glm::dot(v,transverse(f));
}
void slew(Canoe& b,const World& w,float dt){
    float yaw=b.yaw+b.turnRate*dt;
    if(navigable(w,b.center,yaw)){b.yaw=yaw;return;}
    // Scull around the obstructed end, so the stern can still be freed
    // when the bow is pressed against the edge of a flight of steps.
    vec2 before=b.forward(),after{sinf(glm::radians(yaw)),-cosf(glm::radians(yaw))};
    for(float pivot:{1.05f,-1.05f}){
        vec2 translated=b.center+pivot*(before-after);
        if(navigable(w,translated,yaw)){b.center=translated;b.yaw=yaw;return;}
    }
    b.turnRate=0;
}
void advance(Canoe& b,const World& w,vec2 v,vec2 old,float dt){
    vec2 delta=(old+v)*(.5f*dt);
    vec2 normal{};
    // Sweep in short arcs. Resolve at most two contacts, e.g. the bank
    // followed by a mooring post. Retain velocity tangent to each wall.
    for(int i=0;i<2;++i){
        if(clearHull(w,b.center+delta,b.yaw,&normal)){
            b.center+=delta;
            setVelocity(b,v);
            return;
        }
        float lo=0,hi=1;
        if(glm::dot(delta,delta)>.000003f)
            for(int k=0;k<5;++k){
                float t=.5f*(lo+hi);
                if(navigable(w,b.center+t*delta,b.yaw))lo=t;
                else hi=t;
            }
        b.center+=lo*delta;
        v-=std::min(0.f,glm::dot(normal,v))*normal;
        v*=1.f/(1.f+dt*.74f);
        if(glm::dot(v,v)<.000004f)break;
        delta=v*(dt*(1.f-lo));
    }
    b.speed=b.drift=0;
}
float resistance(float speed,float linear,float quadratic,float friction,float dt){
    // A semi-implicit drag step always dissipates energy. Static
    // resistance brings the boat to a definite rest at low speed.
    float magnitude=std::abs(speed);
    return glm::sign(speed)*std::max(0.f,magnitude-friction*dt)/
           (1.f+dt*(linear+quadratic*magnitude));
}
// The grips, blade-water intersection, shaft orientation and power all
// use this path. Components are measured from the seat in boat coordinates.
struct StrokePath {
    float side,rise,along,across,x,y,z,depth,pressure,reach,lean;
};
constexpr float bladeTip=1.094f;
StrokePath strokePath(const Canoe& b){
    const auto& a=b.blade;
    float force=b.drive;
    float low=1.f-glm::smoothstep(1.77f,3.9f,std::abs(std::abs(b.center.y+.5f)-27.5f));
    float near=std::abs(b.bankSide),bank=glm::sign(b.bankSide);
    if(force<=0.f){
        float rise=.49f*near*b.bankSide,y=.571f+.056f*near-.009f*low;
        return {-bank,rise,0,sqrtf(1.f-sq(rise)),-.067f*b.bankSide,y,
                .301f+.087f*low,bladeTip*std::abs(rise)-y,0,.154f*rise,.073f+.137f*low};
    }
    // Pull the planted blade from the feet past the hip. Compensate
    // for the forward reach of both hands so its speed through the
    // water stays nearly constant, then round the return in the air.
    float h=sinf(b.cycle),c=cosf(b.cycle),h2=h*h,c2=c*c,arc=2.f*h*c;
    float phase=std::abs(std::remainder(b.cycle,PI))/PI;
    constexpr float travel=1.9f,reach=.066f,entry=.212f;
    float throwAngle=travel*(.5f-phase)-reach*std::abs(arc);
    if(phase<entry){
        // Hermite join at first water contact with matching velocity.
        static const float span=travel*(.5f-entry)-reach*sinf(2*PI*entry);
        static const float slope=travel+2*PI*reach*cosf(2*PI*entry);
        float t=phase/entry;
        throwAngle=glm::mix(.348f,span,ease(t))+entry*slope*sq(t)*(1.f-t);
    }
    throwAngle*=-glm::sign(c);
    float tilt=h*(.81f+.408f*c2);
    float shift=-h*(.162f+.047f*h2);
    float pull=a.pull*throwAngle-a.sweep*.354f*arc;
    float advance=(reach*arc+.038f*h2)*a.pull+.033f*(1.f-a.pull)-.019f*a.sweep*h;
    float pitch=force*(.144f+.091f*a.pull*arc+.038f*h2-.016f*std::abs(a.sweep));
    // A short and almost vertical onside stroke leaves room for the
    // upper blade beside the quay. Don't drag a tucked blade in the water.
    tilt=glm::mix(tilt,bank*(.435f+.376f*h2),near);
    shift=glm::mix(shift,-bank*(.118f+.083f*h2),near);
    pull=glm::mix(pull,-bank*.349f*a.pull*arc-.282f*a.sweep*arc,near);
    // A back paddle first braces against the water to brake. Keep the
    // same end planted, then turn through a recovery into reverse.
    float brace=std::abs(a.brace);
    float side=a.braceSide;
    tilt=glm::mix(tilt,.805f*side,brace);
    shift=glm::mix(shift,-.206f*side,brace);
    pull=glm::mix(pull,-.198f*side*glm::sign(a.brace),brace);
    advance=glm::mix(advance,.028f+.024f*glm::sign(a.brace),brace);
    // The top hand punches forward as the blade tips into the catch.
    // Offset the shaft angle by the same distance at the working end
    // so this extra reach neither drags the blade nor adds impulse.
    float push=(.008f+.045f*std::max(0.f,a.pull))*glm::smoothstep(.0f,.14f,-tilt*pull)*
               (1.f-glm::smoothstep(.44f,.8f,std::abs(tilt)));
    advance+=push;
    pull+=glm::sign(tilt)*push;
    float rise=force*tilt+.49f*(1.f-force)*near*b.bankSide;
    float along=force*pull;
    float x=force*shift-.067f*(1.f-force)*b.bankSide;
    float y=.571f+.056f*near*(1.f-force)+
            force*(.108f+.022f*(c2-h2))-.009f*low;
    // Duck the upper blade under a beam without lifting the planted
    // one from the water. Include the length of the paddle when the
    // boat approaches at an angle and the curve of each bridge.
    float across=sqrtf(std::max(.01f,1.f-sq(rise)-sq(along)));
    float z=.301f+.087f*low+force*(.012f+advance-.022f*low);
    float drop=0;
    float bridge=b.center.y<0.f?bridges.front():bridges.back();
    if(std::abs(b.center.y-bridge)<5.3f){
        float upper=bladeTip*glm::sign(rise);
        vec2 f=b.forward();
        vec2 end=b.center+f*(z-.105f+upper*along)+transverse(f)*(x+upper*across);
        float ceiling=bridgeHeight(std::abs(end.x)+.32f,bridge)-.297f;
        float gap=std::abs(end.y-bridge)-bridgeWidth(bridge);
        drop=std::max(0.f,y+bladeTip*std::abs(rise)-ceiling);
        drop*=1.f-glm::smoothstep(.36f,1.94f,gap);
        y-=.302f*drop;
        z-=.193f*drop;
        rise-=glm::sign(rise)*.698f*drop/bladeTip;
        across=sqrtf(std::max(.01f,1.f-sq(rise)-sq(along)));
    }
    float depth=bladeTip*std::abs(rise)-y;
    float pressure=glm::smoothstep(0.f,std::max(.045f,.142f-.257f*drop),depth);
    return {-glm::sign(rise),rise,along,across,x,y,z,depth,pressure,.154f*rise,
            .073f+.137f*low+pitch*(1.f-.53f*low)};
}
void stroke(Canoe& b,vec2 keys,float dt,bool sprint){
    auto& a=b.blade;
    float input=std::max(std::abs(keys.x),std::abs(keys.y));
    bool active=input>.001f;
    float speed=std::abs(b.speed);
    if(active){
        float steer=keys.x*std::abs(keys.x);
        vec2 motion=vec2(steer,keys.y)/std::max(.001f,std::abs(steer)+std::abs(keys.y));
        motion.y*=.35f+.65f*input;
        float cadence=.695f+.646f*sqrtf(input)+.041f*speed;
        if(keys.y>0&&sprint)cadence+=.779f;
        if(keys.y<0)cadence-=.196f;
        if(b.drive<.004f){
            float side=std::abs(b.bankSide)>.44f?b.bankSide:keys.x;
            b.cycle=PI*(side<0?-.805f:.195f);
            a.sweep=motion.x;a.pull=motion.y;a.frequency=cadence;
        }else{
            a.sweep=damp(a.sweep,motion.x,6.8f,dt);
            a.pull=damp(a.pull,motion.y,6.8f,dt);
            a.frequency=damp(a.frequency,cadence,9.f,dt);
        }
    }
    float target=active?(.941f+.059f*input):0.f;
    // Ease the blade off the lap, then meet the water at the normal
    // stroke rate. Steering and thrust still use actual immersion.
    float lift=glm::mix(10.4f,16.f,glm::smoothstep(0.f,.76f,b.drive));
    b.drive=damp(b.drive,target,active?lift:6.2f,dt);
    if(!active&&b.drive<.003f)b.drive=0;
    if(!active)a.load=0;
    bool opposing=active&&keys.y*b.speed<-.001f;
    if(opposing&&std::abs(a.brace)<.061f){
        float side=std::abs(b.bankSide)>.71f?b.bankSide:sinf(b.cycle+.24f);
        a.braceSide=side<0?-1.f:1.f;
    }
    a.brace=damp(a.brace,opposing?glm::sign(b.speed):0.f,opposing?8.4f:8.9f,dt);
    if(!opposing&&std::abs(a.brace)<.003f)a.brace=0;
    float rate=a.frequency*(active?1.f:b.drive)*(1.f-std::abs(a.brace));
    // Settle over the bracing side, so the next recovery starts
    // from the same shoulder even during a quick double reversal.
    if(opposing){
        float hold=a.braceSide*.53f*PI;
        float delta=std::remainder(hold-b.cycle,2*PI);
        b.cycle+=damp(0,delta,9.5f*std::abs(a.brace),dt);
    }
    b.cycle=std::remainder(b.cycle+dt*PI*rate,2*PI);
}
void eddies(Canoe& b,const StrokePath& p,float dt){
    auto& a=b.blade;
    for(auto& mark:a.eddies)if(mark.w>0){
        mark.z+=dt;
        if(mark.z>.93f)mark={};
    }
    if(p.depth>0&&b.weight==1.f){
        vec2 f=b.forward();
        float r=-p.y/p.rise;
        vec2 hit=b.center+f*(p.z-.105f+p.along*r)+transverse(f)*(p.x+p.across*r);
        a.trail=hit;
        a.contact=glm::sign(r)*std::max(std::abs(a.contact),p.pressure);
    }else if(a.contact!=0){
        if(std::abs(a.contact)>.15f)
            a.eddies[a.contact>0?1:0]=vec4(a.trail,0,std::abs(a.contact));
        a.contact=0;
    }
}
void steer(Canoe& b,const World& w,vec2 keys,float dt,bool sprint,float bank){
    vec2 prior=velocity(b);
    float speed=std::abs(b.speed);
    bool opposing=keys.y*b.speed<0;
    auto& a=b.blade;
    auto old=strokePath(b);
    b.bankSide=damp(b.bankSide,bank,11.8f,dt);
    stroke(b,keys,dt,sprint);
    auto path=strokePath(b);
    // On a pure turn the inside blade back-paddles while the outside
    // blade sweeps forward. Between catches only angular drag remains.
    float rudder=a.sweep*glm::sign(keys.x);
    float grip=std::sqrt(path.pressure);
    float drive=keys.x==0.f?0.f:grip*glm::smoothstep(-.38f,0.f,rudder);
    float torque=(8.f+.38f*speed)*drive;
    float coast=glm::mix(2.95f+.43f*speed,.86f,glm::smoothstep(.0f,.73f,std::abs(keys.x)));
    float damping=coast*(1.f-drive);
    float yawInput=keys.x*(100.f-9.2f*speed);
    b.turnRate=damp(b.turnRate,yawInput,torque,dt)*expf(-damping*dt);
    if(keys.x==0&&std::abs(b.turnRate)<.085f)b.turnRate=0;
    if(b.turnRate!=0)slew(b,w,dt);
    float push=1;
    vec2 impulse{};
    if(b.pushOff<1.f&&(b.pushOff>0.f||glm::dot(keys,keys)>.001f)){
        // A short sideways push against the dock. The impulse ends well
        // before the lateral glide. Drag damps the remaining momentum.
        float t=b.pushOff*1.16f+.5f*dt;
        if(t<.72f)impulse.x=-piers[b.destination].side*8.54f*sinf(PI*t/.72f);
        b.pushOff=std::min(1.f,b.pushOff+dt/1.16f);
        push=.215f+.785f*glm::smoothstep(.25f,.71f,b.pushOff);
    }
    setVelocity(b,prior+impulse*dt);
    constexpr float linear=.60f,quadratic=.155f,friction=.14f;
    float thrust=0;
    if(keys.y!=0&&path.depth>0.f){
        float target=keys.y*(keys.y<0?1.49f:sprint?3.96f:2.19f);
        float magnitude=std::abs(target);
        float effort=friction+magnitude*(linear+quadratic*magnitude);
        effort+=.94f*std::max(0.f,magnitude-speed);
        // The centre of pressure is one metre along the shaft.
        // Include the yaw velocity of that point. It can drive the
        // hull only when it pushes water in the opposite direction.
        float bladeSpeed=(path.z-old.z+path.side*(path.along-old.along))/dt;
        float arm=path.x+path.side*path.across;
        float slip=-(b.speed+bladeSpeed-glm::radians(b.turnRate)*arm)*glm::sign(target);
        float bite=path.pressure*glm::smoothstep(.0f,.54f,slip);
        if(opposing){
            float braking=3.46f+1.12f*glm::smoothstep(1.83f,3.2f,speed);
            thrust=braking*std::abs(keys.y)*grip;
        }else if(std::abs(a.brace)<.28f)thrust=std::min(5.42f,effort)*bite*(sprint?2.65f:2.024f);
        thrust*=push*glm::sign(target);
    }
    a.load=thrust;
    b.speed=resistance(b.speed+thrust*dt,linear,quadratic,friction,dt);
    if(opposing&&b.speed*keys.y>0)b.speed=0;
    b.drift=resistance(b.drift,1.6f+.49f*std::abs(b.speed),.5f,.13f,dt);
    if(std::abs(b.speed)<.001f&&keys.y==0)b.speed=0;
    if(std::abs(b.drift)<.001f)b.drift=0;
    // The water piled up against a blocked bow releases a small
    // impulse as soon as we back off. No repeated boost while wedged.
    if(a.backwash*keys.y<0.f&&std::abs(b.speed)<.02f){
        b.speed-=a.backwash;
        a.backwash=0;
    }
    float before=b.speed;
    advance(b,w,velocity(b),prior,dt);
    a.backwash*=expf(-.72f*dt);
    float lost=before-b.speed;
    if(std::abs(b.speed)<.01f&&std::abs(lost)>.006f&&before*lost>0.f)
        a.backwash=glm::clamp(a.backwash+.18f*lost,-.074f,.074f);
    eddies(b,path,dt);
}
// Tie-up begins along the incoming tangent. The mooring line gradually
// takes the load and finishes with both the hull and its yaw at rest.
struct Berthing {
    vec2 center,vel;
    float yaw,spin;
};
Berthing approach(const Canoe& b,float u){
    if(b.approach!=Canoe::Direct){
        // A broadside resting against a corner cannot rotate where it
        // is. Pull clear parallel to the step before turning in place.
        auto slide=[&](float a,float z,float start,float end){
            float v=glm::clamp((u-start)/(end-start),0.f,1.f);
            return vec2((z-a)*ease(v),(z-a)*6.f*v*(1.f-v)/((end-start)*b.mooringTime));
        };
        float axis=glm::clamp(b.origin.x,-.20f,.20f);
        vec2 x=slide(b.origin.x,axis,0.f,.34f)+slide(axis,b.target.x,.495f,1.f);
        // A second line follows the raked bow of a neighbouring barge.
        float offset=b.target.y-b.origin.y;
        float shift=b.approach==Canoe::Diagonal?
                    .138f*glm::clamp(std::abs(offset)-1.05f,0.f,1.f)*glm::sign(offset):0.f;
        vec2 z=slide(0,shift,0.f,.34f)+slide(b.origin.y+shift,b.target.y,.336f,1.f);
        vec2 yaw=slide(b.beginYaw,b.endYaw,.42f,.813f);
        return {b.origin+vec2(x.x,z.x),vec2(x.y,z.y),b.beginYaw+yaw.x,yaw.y};
    }
    float s=ease(u),rate=6.f*u*(1.f-u)/b.mooringTime;
    float carry=b.mooringTime*u*sq(1.f-u),decel=(1.f-u)*(1.f-3.f*u);
    // First align the bow, then draw the hull sideways. Coming in at
    // the corner of a landing, move out from the steps to turn safely.
    float outside=glm::smoothstep(.92f,1.71f,std::abs(b.origin.y-b.target.y));
    vec2 draw{-1.92f*b.origin.x*outside,0};
    float axial=glm::mix(s,s*s,outside);
    float rotation=glm::mix(s,s*s,outside*.52f);
    float zRate=glm::mix(1.f,2.f*s,outside);
    float spin=glm::mix(1.f,2.f*s,outside*.52f);
    return {glm::mix(b.origin,b.target,vec2(s*s,axial))+carry*b.entryVelocity+draw*(s*(1.f-s)),
            ((b.target-b.origin)*vec2(2.f*s,zRate)+draw*(1.f-2.f*s))*rate+decel*b.entryVelocity,
            glm::mix(b.beginYaw,b.endYaw,rotation)+carry*b.entrySpin,
            (b.endYaw-b.beginYaw)*rate*spin+decel*b.entrySpin};
}
// Bound the swept bow and stern between samples. A diagonal approach
// can otherwise miss a step corner at the sampling rate but hit it in
// a 144 Hz frame. Only refine intervals beside solid geometry.
bool clearApproach(const World& w,const Canoe& b,float mid,float radius){
    auto p=approach(b,mid);
    float travel=(glm::length(p.vel)+1.18f*std::abs(glm::radians(p.spin)))*b.mooringTime;
    float margin=radius*(travel+92.f*radius);
    if(clearHull(w,p.center,p.yaw,nullptr,margin))return true;
    if(!navigable(w,p.center,p.yaw))return false;
    if(radius<.000024f)return true; // below submillimetre sweep resolution
    float half=.5f*radius;
    return clearApproach(w,b,mid-half,half)&&clearApproach(w,b,mid+half,half);
}
bool docking(Canoe& b,const World& w,vec2 destination){
    b.origin=b.center;b.target=destination;
    b.beginYaw=b.yaw;b.endYaw=parallel(b.yaw);
    b.entryVelocity=velocity(b);b.entrySpin=b.turnRate;
    float limit=1.48f+.49f*glm::smoothstep(.92f,1.71f,std::abs(b.origin.y-b.target.y));
    b.mooringTime=std::min(limit,.445f+.51f*glm::distance(b.center,destination)+
                          .153f*glm::length(b.entryVelocity)+.0049f*std::abs(b.endYaw-b.yaw));
    // If the free arc would meet a stair, progressively brake. Never
    // displace the hull or rider until the entire tie-up has been checked.
    b.approach=Canoe::Direct;
    for(int attempt=0;attempt<7;++attempt){
        if(attempt>=5){
            b.approach=attempt==5?Canoe::Sideways:Canoe::Diagonal;
            b.mooringTime=1.97f;
        }
        bool clear=true;
        for(int i=0;i<32;i++){
            if(!clearApproach(w,b,(i+.5f)/32.f,1.f/64.f)){clear=false;break;}
        }
        if(clear)return true;
        float brake=attempt>=3?0.f:.5f;
        b.entryVelocity*=brake;b.entrySpin*=brake;
    }
    return false;
}
// Recalling a canoe never moves the walker. Cast off sideways, use the
// clear centre of the channel, then approach the selected stone steps.
void recall(Canoe& b,float dt){
    float span=std::abs(b.target.y-b.origin.y);
    float duration=std::max(1.f,span/6.f);
    b.transition+=dt;
    float t=b.transition;
    if(t<1.32f)b.center.x=b.origin.x*(1-ease(t/1.32f));
    else if(t<duration+1.32f){
        float u=(t-1.32f)/duration;
        // Short acceleration and braking ramps along the fairway.
        auto ramp=[](float v){return v<.12f?v*v/.24f:v-.06f;};
        float a=(u<.5f?ramp(u):.88f-ramp(1-u))/.88f;
        b.center={0,glm::mix(b.origin.y,b.target.y,a)};
    }else{
        float u=(t-1.32f-duration)/1.32f;
        b.center={b.target.x*ease(u),b.target.y};
        if(u>=1.f){b.state=Canoe::Moored;b.center=b.target;b.speed=0;}
    }
}
}
int nearbyPier(const Camera& c){
    if(c.fly||c.tour||c.inspecting||c.traverse.controlling())return -1;
    int closest=-1;
    float nearest=2.13f;
    for(int i=0;i<int(piers.size());i++){
        auto& d=piers[i];
        if(c.boat.active()){
            float distance=glm::distance(c.boat.center,d.berth());
            if(distance<nearest&&c.boat.center.x*d.side>=-.15f){nearest=distance;closest=i;}
        }else if(c.feet().y<lane+.144f&&c.eye.x*d.side<4.56f&&c.eye.x*d.side>2.42f&&
                 std::abs(c.eye.z-d.z)<1.16f)return i;
    }
    return closest;
}
bool navigable(const World& w,vec2 center,float yaw){
    return clearHull(w,center,yaw);
}
bool usePier(Camera& c,const World& w){
    auto& b=c.boat;
    int index=nearbyPier(c);
    if(index<0||(b.state!=Canoe::Moored&&b.state!=Canoe::Paddling))return false;
    const auto& dock=piers[index];
    vec2 destination=dock.berth(),edge=dock.shore();
    if(!navigable(w,destination,0))return false;
    float floor=w.floorAt(edge,ground(edge));
    if(!w.canStand(edge,floor))return false;
    b.transition=0;
    if(b.active()){
        Canoe next=b;
        if(!docking(next,w,destination))return false;
        b=next;b.state=Canoe::Landing;
        b.beginBody=dock.side*90.f;
    }else if(glm::distance(destination,b.center)>.01f){
        b.state=Canoe::Calling;
    }else{
        b.state=Canoe::Boarding;
        b.pushOff=b.weight=b.drive=b.cycle=0;b.blade={};
        b.bankSide=clearance(w,b,1)-clearance(w,b,-1);
        b.beginYaw=c.yaw;b.beginBody=c.following()?c.bodyYaw:c.yaw;
        float walk=glm::distance(flat(c.eye),edge);
        b.transition=walk<.021f?0.f:-(.315f+walk/2.34f);
        c.inspecting=false;
    }
    b.pier=point(edge,floor);
    b.origin=b.center;b.target=destination;b.destination=index;
    if(b.state!=Canoe::Landing)b.turnRate=b.speed=b.drift=0;
    return true;
}
void paddle(Camera& c,const World& w,vec2 keys,float dt,bool sprint){
    auto& b=c.boat;
    if(b.state==Canoe::Moored||dt<=0)return;
    if(b.state==Canoe::Calling){
        float z=b.center.y;
        // Break the approach into short segments. A swimmer may have
        // entered the fairway since the player called the boat.
        float left=dt;
        while(left>0){
            Canoe next=b;
            float part=std::min(left,1.f/60);
            recall(next,part);
            if(!c.fly&&c.feet().y<.54f&&canoeTop(next,flat(c.eye),.21f)>-1.f){
                b.speed=0;
                return;
            }
            b=next;
            left-=part;
        }
        if(b.state==Canoe::Calling)b.speed=(z-b.center.y)*cosf(glm::radians(b.yaw))/dt;
        return;
    }
    float initial=b.yaw;
    int n=std::max(1,int(ceilf(120*dt)));
    if(b.state==Canoe::Paddling){
        // At a hard stop let the paddle come to rest. The opposite
        // stroke and sweeps must still work to free the bow or stern.
        float held=0;
        if(keys.y!=0.f&&std::abs(b.speed)<.012f&&b.pushOff==1.f){
            vec2 ahead=b.forward()*glm::sign(keys.y),normal{};
            if(!clearHull(w,b.center+.012f*ahead,b.yaw,&normal)&&glm::dot(ahead,normal)<-.925f){
                float end=glm::sign(keys.y);
                held=end*std::min(1.f,std::max(0.f,end*b.blade.heldAtStop)+dt);
                keys.y=0;
            }
        }
        b.blade.heldAtStop=held;
        float bank=clearance(w,b,1)-clearance(w,b,-1);
        for(int i=0;i<n;i++)steer(b,w,keys,dt/n,sprint,bank);
        c.yaw+=b.yaw-initial;
    }else if(b.state==Canoe::Boarding){
        b.transition+=dt;
        if(b.transition<0){
            vec2 p=flat(c.eye),goal=flat(b.pier);
            auto run=[](float time){
                float t=std::max(0.f,time-.18f);
                return t>.27f?t-.135f:t*t/.54f;
            };
            float left=run(-b.transition);
            vec2 q=left==0.f?goal:glm::mix(goal,p,left/run(dt-b.transition));
            float h=w.floorAt(q,c.feet().y);
            if(!w.canStand(q,h)){b.leave();return;}
            float inward=-90.f*piers[b.destination].side;
            float course=glm::degrees(atan2f(goal.x-p.x,p.y-goal.y));
            course=inward+turnTo(inward,course)*glm::smoothstep(.19f,.583f,-b.transition);
            float turn=turnTo(c.bodyYaw,course)*(1.f-expf(-15.f*dt));
            c.bodyYaw+=glm::clamp(turn,-352.f*dt,352.f*dt);
            b.beginBody=c.following()?c.bodyYaw:c.yaw;
            c.eye=point(q,h+eyeHeight);return;
        }
        float previous=b.weight;
        b.weight=transferWeight(b.transition/1.37f);
        // Add only the change of the body heading so a player can
        // keep looking around while lowering into the seat.
        auto look=[](float u){return glm::smoothstep(.04f,.97f,u);};
        c.yaw+=turnTo(b.beginYaw,b.yaw)*(look(b.weight)-look(previous));
        if(b.weight>=1.f)b.state=Canoe::Paddling;
    }else{
        b.transition+=dt;
        auto path=approach(b,std::min(1.f,b.transition/b.mooringTime));
        // The final contact check uses the exact time of the rendered frame.
        if(!navigable(w,path.center,path.yaw)){
            b.state=Canoe::Paddling;b.speed=b.drift=b.turnRate=0;
            return;
        }
        b.center=path.center;b.yaw=path.yaw;b.turnRate=path.spin;
        setVelocity(b,path.vel);
        c.yaw+=b.yaw-initial;
        stroke(b,{},dt,false);
        eddies(b,strokePath(b),dt);
        if(!c.following()&&b.weight==1.f)b.beginBody=c.yaw;
        b.weight=transferWeight(1.f-(b.transition-b.mooringTime)/1.53f);
        if(b.weight<=0.f){
            b.state=Canoe::Moored;b.drive=b.speed=b.drift=b.turnRate=b.bankSide=b.cycle=0;b.blade={};
            c.eye=b.pier+up(eyeHeight);c.bodyYaw=b.beginBody;
            return;
        }
    }
    if(b.state!=Canoe::Paddling){
        float nearby=clearance(w,b,1)-clearance(w,b,-1);
        b.bankSide=damp(b.bankSide,nearby,11.8f,dt);
    }
    // Keep the eye over the supporting feet. First cross the gunwale
    // with the knees flexed, then settle into the lower sitting position.
    float across=crossGunwale(b.weight);
    float seated=settleOnSeat(b.weight);
    c.bodyYaw=b.yaw+turnTo(b.yaw,b.beginBody)*(1.f-turnToKeel(b.weight));
    vec2 launch=b.center+.16f*(1.f-seated)*b.forward();
    vec2 position=glm::mix(flat(b.pier),launch,across);
    float h=glm::mix(b.pier.y+eyeHeight,1.51f,glm::smoothstep(.02f,.51f,b.weight));
    c.eye=point(position,glm::mix(h,1.068f,seated));
}
RowPose rowingPose(const Canoe& b,float t){
    RowPose pose;
    vec2 f=b.forward();
    vec3 forward=point(f,0),right=point({-f.y,f.x},0);
    float rock=.016f*sinf(1.74f*t+.33f*b.center.y)+.005f*sinf(t*3.2f-.4f*b.center.x);
    vec3 origin=point(b.center,rock);
    auto path=strokePath(b);
    float drive=b.drive;
    float raise=paddleLift(b.weight);
    pose.reach=(path.reach-.00063f*b.turnRate*drive)*raise;
    float heel=Canoe::hullRoll(pose.reach);
    pose.hull=translate(origin)*turn(-glm::radians(b.yaw))*glm::rotate(mat4(1),heel,dz(1));
    pose.seat=pose.hull*vec4(0,.325f,.105f,1);
    pose.lean=path.lean;
    vec3 center=origin+right*path.x+forward*(path.z-.105f)+up(path.y-rock*glm::smoothstep(.16f,.70f,drive));
    vec3 shaft=right*path.across+up(path.rise)+forward*path.along;
    // Keep the step across the gunwale unobstructed. The far hand
    // stows the paddle on the outboard rests before the knees rise.
    float outboard=-glm::sign(piers[b.destination].side*right.x);
    vec3 rest=origin+right*(.298f*outboard)+up(.358f);
    center=glm::mix(rest,center,raise)+up(.165f*sinf(PI*raise));
    if(raise<1.f){
        // Rotate the stern end toward the outboard hand. The centre
        // follows an arc in front of the chest until the other hand
        // can close on its grip without crossing the shaft.
        float turn=.5f*PI*raise;
        center+=.20f*sinf(2*turn)*(right*outboard*cosf(turn)+forward*sinf(turn));
        float sweep=glm::mix(-outboard*(PI*.5f),atan2f(glm::dot(shaft,forward),glm::dot(shaft,right)),raise);
        float elevation=raise*asinf(shaft.y);
        shaft=(right*cosf(sweep)+forward*sinf(sweep))*cosf(elevation)+up(sinf(elevation));
    }
    vec3 face=glm::mix(-up(1),-forward,raise);
    vec3 blade=glm::normalize(glm::cross(shaft,face));
    // Feather the paddle as both blades clear, then square it before
    // the next catch. The shaft and its two grips stay fixed.
    if(drive>0.f){
        float angle=.83f*drive*raise*(1.f-glm::smoothstep(.08f,.594f,std::abs(shaft.y)));
        blade=blade*cosf(angle)+glm::cross(shaft,blade)*sinf(angle);
    }
    pose.oar=mat4(vec4(shaft,0),vec4(blade,0),vec4(glm::cross(shaft,blade),0),vec4(center,1));
    // Balance the weight at the centre when lifting with one hand.
    float hand=.237f*glm::smoothstep(.03f,.68f,raise);
    pose.left=center-(outboard<0?hand:.237f)*shaft;
    pose.right=center+(outboard>0?hand:.237f)*shaft;
    // Produce a ring only when the lower blade actually touches the
    // surface. A tucked blade next to a wall must not disturb the water.
    constexpr float tip=bladeTip;
    float rise=std::abs(shaft.y);
    float wet=tip*rise-center.y;
    if(wet>0.f&&drive>.01f&&raise==1.f){
        vec3 contact=center-shaft*(center.y/shaft.y);
        float strain=glm::smoothstep(0.f,6.f,std::abs(b.blade.load)+.045f*std::abs(b.turnRate));
        pose.dip={contact.x,contact.z,glm::smoothstep(0.f,.123f,wet)*drive*(.73f+.27f*strain)};
    }
    return pose;
}
// Small paper lamps lie on the water, separate from the large moored
// barges. Resolve with the last displacement to keep a float on the
// same side as the bow passes, then ease it back as the wake subsides.
void driftLights(const World& w,LightDrift& lights,const Canoe& b,float dt){
    if(dt==0.f)return;
    LightDrift next{};
    int count=0;
    vec2 f=b.forward(),r=transverse(f);
    float decay=dt<0||dt>.5f?0.f:expf(-2.65f*dt);
    float wake=glm::clamp(dt*3.86f,.008f,.154f);
    constexpr float clear=.678f,reach=.961f;
    auto keel=[&](vec2 p){return b.center+f*glm::clamp(glm::dot(p-b.center,f),-reach,reach);};
    for(auto& lamp:w.lights){
        if(lamp.hook.y!=-2.f)continue;
        vec2 home=flat(lamp.p);
        float range=glm::distance(home,b.center);
        if(range>4.98f)continue;
        vec2 p=home;
        for(auto item:lights)if(vec2(item)==home){
            vec2 d(item.z,item.w);
            if(decay>0.f){
                // Limit the spring return by metres per second. Fade
                // the residual when the vessel clears the contact zone.
                float len=std::max(.00001f,glm::length(d));
                float distance=std::max(decay*len,len-2.36f*dt);
                float release=glm::smoothstep(2.09f,2.64f,range);
                distance=std::max(0.f,distance-release*2.65f*dt);
                p+=d*(distance/len);
            }
            break;
        }
        auto open=[&](vec2 q){
            if(!openDisc(w,q,.226f))return false;
            for(int i=0;i<count;i++)
                if(glm::distance(q,vec2(next[i])+vec2(next[i].z,next[i].w))<.445f)return false;
            return true;
        };
        // A small lateral bias carries a float around a head-on bow.
        // The previous side wins once the lamp has moved off centre.
        auto push=[&](vec2 q){
            vec2 axis=keel(q),d=q-axis;
            float size=glm::length(d);
            if(size>=clear)return q;
            float tip=std::max(0.f,std::abs(glm::dot(q-b.center,f))-reach);
            float bias=std::abs(r.x)<.28f?(home.y>b.center.y?1.f:-1.f)*r.y:-r.x*glm::sign(home.x);
            if(size<.001f)d=bias*r;
            else if(tip>0.f){
                float side=glm::dot(d,r);
                float s=std::abs(side)>.18f?glm::sign(side):glm::sign(bias);
                d+=r*(s*glm::smoothstep(.02f,.48f,tip)*wake);
            }
            return axis+clear*glm::normalize(d);
        };
        vec2 goal=push(p);
        if(goal==home&&count==0)continue;
        if(!open(goal)){
            // Near a wall a pure normal displacement can put a float on
            // the steps. Look for a nearby point on the free side.
            float best=1.e5f;
            for(int i=0;i<82;i++){
                float radius=.024f+.0135f*i;
                float a=i*2.39996f;
                vec2 candidate=push(p+radius*vec2(cosf(a),sinf(a)));
                float cost=glm::distance(candidate,p)+.21f*glm::distance(candidate,home);
                if(cost<best&&open(candidate)){goal=candidate;best=cost;}
            }
        }
        if(glm::distance(goal,home)>.001f){
            next[count++]=vec4(home,goal-home);
            if(count==int(next.size()))break;
        }
    }
    lights=next;
}
} // namespace zh
