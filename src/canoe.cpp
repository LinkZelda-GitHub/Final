#include "canoe.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
vec2 flat(vec3 p){return {p.x,p.z};}
vec3 point(vec2 p,float h){return {p.x,h,p.y};}
float ease(float x){return glm::smoothstep(0.f,1.f,x);}
float turnTo(float a,float b){return std::remainder(b-a,360.f);}
float parallel(float angle){return 180.f*std::round(angle/180.f);}
float damp(float a,float target,float rate,float dt){
    return glm::mix(a,target,1.f-std::exp(-rate*dt));
}
bool openDisc(const World& w,vec2 p,float radius){
    // Water gates, mooring posts and the foot of each submerged stair.
    if(std::abs(p.y)+radius>44.6f||std::abs(p.x)+radius>bank-.115f)return false;
    if(std::abs(p.x)+radius>2.25f)for(const auto& pier:piers)
        if(p.x*pier.side>0&&std::abs(p.y-pier.z)<1.67f+radius)return false;
    for(float z:bridges){
        // The main arch is clear in the centre. The two timber bridges
        // leave a single navigable bay inside their braced trestles.
        if(std::abs(p.y-z)<bridgeWidth(z)+.165f+radius&&
            std::abs(p.x)+radius>(z==0?2.64f:1.89f))return false;
    }
    for(const auto& o:w.hulls){
        if(std::abs(p.y-o.center.y)>3.48f+radius)continue;
        vec2 d=p-o.center;
        float z=std::abs(d.x*o.s+d.y*o.c);
        if(z>2.94f+radius)continue;
        float x=std::abs(d.x*o.c-d.y*o.s);
        float hull=.867f-.57f*sq(std::max(0.f,z-radius)/2.86f);
        if(x<hull+radius)return false;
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
    return pressure;
}
void steer(Canoe& b,const World& w,vec2 keys,float dt,bool sprint){
    float target=keys.y*(keys.y<0?1.66f:sprint?4.22f:2.72f);
    // The first stroke pushes away from the quay, as for a real launch.
    // No target course or auto-steering after this brief lateral impulse.
    if(b.pushOff<1.f&&(b.pushOff>0.f||glm::dot(keys,keys)>.001f)){
        float u=std::min(1.f,b.pushOff+dt/1.16f);
        vec2 q=b.center-vec2(piers[b.destination].side*1.243f*(ease(u)-ease(b.pushOff)),0.f);
        if(navigable(w,q,b.yaw))b.center=q;
        b.pushOff=u;
        target*=.096f+.904f*glm::smoothstep(.48f,.93f,u);
    }
    float steer=keys.x*(107.f-8.f*std::abs(b.speed));
    b.turnRate=damp(b.turnRate,steer,keys.x?9.f:16.f,dt);
    b.speed=damp(b.speed,target,keys.y?3.55f:4.83f,dt);
    if(std::abs(b.speed)<.007f)b.speed=0;
    float yaw=b.yaw+b.turnRate*dt;
    if(navigable(w,b.center,yaw))b.yaw=yaw;
    else{
        // Scull around the obstructed end of the hull. Merely rejecting
        // rotation can trap a boat broadside against a flight of steps.
        vec2 before=b.forward(),after{sinf(glm::radians(yaw)),-cosf(glm::radians(yaw))};
        for(float pivot:{1.05f,-1.05f}){
            vec2 translated=b.center+pivot*(before-after);
            if(navigable(w,translated,yaw)){b.center=translated;b.yaw=yaw;break;}
        }
    }
    vec2 delta=b.speed*dt*b.forward();
    if(navigable(w,b.center+delta,b.yaw))b.center+=delta;
    else{
        // Ease along the bank on a glancing stroke. A head-on stop cancels
        // momentum, so reversing always works immediately.
        float fraction=0.f;
        for(auto step:{vec2(0,delta.y),vec2(delta.x,0)})
            if(glm::length(step)>.18f*glm::length(delta)&&navigable(w,b.center+step,b.yaw)){
                b.center+=step;fraction=glm::length(step)/glm::length(delta);break;
            }
        b.speed*=fraction>.5f?.97f:0.f;
    }
    float effort=std::max(std::abs(b.speed)*.56f,std::abs(b.turnRate)/100.f);
    b.drive=damp(b.drive,std::min(effort,1.f),6.4f,dt);
    float sign=b.speed<-.02f?-1.f:1.f;
    b.cycle=std::remainder(b.cycle+sign*dt*b.drive*(2.92f+.62f*std::abs(b.speed)),2*PI);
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
    vec2 f{sinf(glm::radians(yaw)),-cosf(glm::radians(yaw))};
    if(!openDisc(w,center,.452f))return false;
    for(float s:{-1.f,1.f}){
        for(auto part:{vec2(.364f,.441f),vec2(.721f,.399f),vec2(.982f,.311f),vec2(1.18f,.197f)})
            if(!openDisc(w,center+s*f*part.x,part.y))return false;
    }
    return true;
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
        float yaw=parallel(b.yaw);
        // Test the actual tie-up arc in advance, including the stern. Do
        // not pull a player through the bank just because E was pressed.
        for(int i=1;i<=48;i++){
            float u=i/48.f;
            if(!navigable(w,glm::mix(b.center,destination,u),glm::mix(b.yaw,yaw,u)))return false;
        }
        b.state=Canoe::Landing;b.beginYaw=b.yaw;b.endYaw=yaw;
        b.beginBody=dock.side*90.f;
    }else if(glm::distance(destination,b.center)>.01f){
        b.state=Canoe::Calling;
    }else{
        b.state=Canoe::Boarding;
        b.pushOff=0;
        b.bankSide=clearance(w,b,1)-clearance(w,b,-1);
        b.beginYaw=c.yaw;b.beginBody=c.following()?c.bodyYaw:c.yaw;
        b.transition=-glm::distance(flat(c.eye),edge)/1.71f;
        c.inspecting=false;
    }
    b.pier=point(edge,floor);
    b.origin=b.center;b.target=destination;b.destination=index;
    b.turnRate=b.speed=0;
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
        for(int i=0;i<n;i++)steer(b,w,keys,dt/n,sprint);
        c.yaw+=b.yaw-initial;
    }else if(b.state==Canoe::Boarding){
        b.transition+=dt;
        if(b.transition<0){
            vec2 p=flat(c.eye),goal=flat(b.pier);
            vec2 q=glm::mix(p,goal,dt/(dt-b.transition));
            float h=w.floorAt(q,c.feet().y);
            if(!w.canStand(q,h)){b.leave();return;}
            c.bodyYaw=glm::degrees(atan2f(goal.x-p.x,p.y-goal.y));
            b.beginBody=c.following()?c.bodyYaw:c.yaw;
            c.eye=point(q,h+eyeHeight);return;
        }
        b.weight=ease(b.transition/1.17f);
        c.yaw=b.beginYaw+turnTo(b.beginYaw,b.yaw)*b.weight;
        if(b.transition>=1.17f)b.state=Canoe::Paddling;
    }else{
        b.transition+=dt;
        float u=ease(b.transition/1.54f);
        b.center=glm::mix(b.origin,b.target,u);
        b.yaw=glm::mix(b.beginYaw,b.endYaw,u);
        c.yaw+=b.yaw-initial;
        b.drive=damp(b.drive,0.f,6.f,dt);
        b.weight=1-ease((b.transition-1.54f)/1.09f);
        if(b.transition>=2.63f){
            b.state=Canoe::Moored;b.drive=b.weight=b.speed=b.bankSide=0;
            c.eye=b.pier+up(eyeHeight);c.bodyYaw=b.beginBody;
            return;
        }
    }
    float nearby=clearance(w,b,1)-clearance(w,b,-1);
    b.bankSide=damp(b.bankSide,nearby,14.7f,dt);
    c.bodyYaw=b.yaw;
    c.eye=glm::mix(b.pier+up(eyeHeight),point(b.center,1.068f),b.weight);
}
RowPose rowingPose(const Canoe& b,float t){
    RowPose pose;
    vec2 f=b.forward();
    vec3 forward=point(f,0),right=point({-f.y,f.x},0);
    float rock=.016f*sinf(1.74f*t+.33f*b.center.y)+.005f*sinf(t*3.2f-.4f*b.center.x);
    vec3 origin=point(b.center,rock);
    float a=b.cycle,drive=b.drive;
    float low=1.f-glm::smoothstep(1.77f,3.9f,std::abs(std::abs(b.center.y+.5f)-27.5f));
    float near=std::abs(b.bankSide);
    float spin=drive*sinf(a),pitch=drive*cosf(a);
    float bladeAngle=glm::mix(.675f*spin,b.bankSide*(.49f+.158f*drive),near);
    pose.hull=translate(origin)*turn(-glm::radians(b.yaw));
    pose.seat=origin+up(.325f)-forward*.105f;
    pose.reach=bladeAngle*.207f;
    pose.lean=.073f+.082f*drive*sinf(2*a+.45f)+.174f*low;
    // A double-bladed paddle slides across the lap on the recovery, then
    // dips alternately on the port and starboard side on the power stroke.
    vec3 center=pose.seat+up(.246f+.094f*drive-.063f*low)+forward*(.301f+.021f*drive+.087f*low);
    center+=up(.056f*near)-right*(.067f*b.bankSide);
    vec2 tilt(bladeAngle,-.357f*pitch*(1.f-.29f*near));
    vec3 shaft=right*sqrtf(std::max(.01f,1.f-glm::dot(tilt,tilt)))+up(tilt.x)+forward*tilt.y;
    float raise=glm::smoothstep(.46f,.93f,b.weight);
    // At the quay lay the paddle along the two decks. Rotate it flat,
    // lift and turn it towards the grips without sweeping the stone steps.
    vec3 rest=origin+right*.112f+up(.363f);
    center=glm::mix(rest,center,raise)+up(.107f*sinf(PI*raise));
    shaft=glm::normalize(glm::mix(-forward,shaft,raise));
    vec3 face=glm::mix(-up(1),-forward,raise);
    vec3 blade=glm::normalize(glm::cross(shaft,face));
    pose.oar=mat4(vec4(shaft,0),vec4(blade,0),vec4(glm::cross(shaft,blade),0),vec4(center,1));
    pose.left=center-.237f*shaft;pose.right=center+.237f*shaft;
    return pose;
}
} // namespace zh
