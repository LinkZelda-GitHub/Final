#include "walk_input.hpp"
#include "traversal.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
struct Ramp {
    float speed,distance;
};
// Exact area of a speed ramp. Reaching the target part way through a
// frame leaves a rectangle at the new speed for the rest of that frame.
Ramp approach(float speed,float goal,float acceleration,float dt){
    float t=std::min(dt,std::abs(goal-speed)/acceleration);
    float end=speed+glm::clamp(goal-speed,-acceleration*dt,acceleration*dt);
    return {end,(speed+end)*.5f*t+goal*(dt-t)};
}
float pace(const World& world,const Camera& c,vec2 dir,float base,bool sprint){
    vec3 foot=c.feet();
    vec2 p(foot.x,foot.z);
    auto run=world.stepAt(p,foot.y);
    // A fast approach can cover .29 m in one long frame. Keep this probe
    // fixed while braking so we don't lose the stair at the first riser.
    if(!run&&sprint){
        if(auto next=world.stepAt(p+dir*.40f,foot.y)){
            auto local=next->local(p);
            float along=glm::dot(dir,next->forward);
            if(next->count>1&&std::abs(along)>.68f&&
               ((local.y<0&&along>0)||(local.y>next->run*next->count&&along<0)))run=next;
        }
    }
    float goal=base*(sprint?1.72f:1.f);
    if(run){
        float across=std::abs(glm::dot(dir,run->forward));
        float grade=run->rise/run->run;
        goal*=glm::mix(1.f,glm::clamp(1.f-.64f*grade,.53f,.90f),across);
        if(run->count>1){
            float limit=grade>.50f?(sprint?2.10f:1.24f):(sprint?2.28f:1.47f);
            goal=std::min(goal,limit);
        }
    }
    return goal;
}
void brakeForImpact(const World& w,const Camera& c,vec2 axis,vec2 dir,
                    float base,float dt,vec2& velocity,vec2& travel,bool allowDrop){
    // Preview the same capsule as navigation uses, including low obstacles
    // and the current positions of the sliding doors. Brake for a head-on
    // approach only. A diagonal slide must still carry us along the wall.
    float forward=glm::dot(travel,axis);
    float speed=glm::dot(velocity,axis);
    float minimum=base*.09f,brake=base/.08f;
    float peak=std::max(speed,forward/dt);
    if(peak<=minimum)return;
    float stopping=.5f*(sq(peak)-sq(minimum))/brake;
    float lead=peak*dt+stopping;
    Camera preview=c;
    preview.move(w,{axis.x,0,axis.y},lead,allowDrop);
    if(preview.traverse.flying()||preview.traverse.inWater())return;
    vec2 d(preview.eye.x-c.eye.x,preview.eye.z-c.eye.z);
    float free=glm::dot(dir,d);
    if(free>lead-.0001f||glm::length(d-dir*free)>.11f*(lead-free))return;
    // Bound the travel as well as the end speed by the area of the
    // braking ramp. This keeps a long frame from hitting the wall first.
    float coast=glm::clamp((free-stopping)/peak,0.f,dt);
    float entry=std::sqrt(sq(minimum)+2.f*brake*std::max(0.f,free));
    auto envelope=approach(std::min(peak,entry),minimum,brake,dt-coast);
    travel-=axis*std::max(0.f,forward-peak*coast-envelope.distance);
    velocity-=axis*std::max(0.f,speed-envelope.speed);
}
vec2 steer(vec2& velocity,vec2 dir,float target,float base,float dt){
    // Resolve the old motion into the desired heading and a short residual
    // side step. The latter settles sooner, keeping a corner tight enough
    // for a landing or a narrow doorway. A reversal brakes through zero.
    vec2 side(-dir.y,dir.x);
    float forward=glm::dot(velocity,dir),lateral=glm::dot(velocity,side);
    float braking=std::min(dt,std::max(0.f,-forward)*.023f/base);
    float coast=.5f*forward*braking;
    if(forward<0)forward=std::min(0.f,forward+braking*base/.023f);
    coast+=.5f*forward*braking;
    float oldSide=std::abs(lateral);
    float sprintTime=std::max(0.f,oldSide-base)*.023f/base;
    float extra=std::min(dt,sprintTime);
    float decel=std::max(0.f,oldSide-extra*base/.023f);
    auto across=approach(decel,0.f,base/.057f,dt-extra);
    across.distance+=.5f*(oldSide+decel)*extra;
    float change=target-forward;
    float acceleration=base/(change>0?.095f:.055f);
    // Avoid gaining speed on diagonal taps. During a shallow turn the
    // new forward component and the old side component finish together.
    float sideTime=sprintTime+std::min(oldSide,base)*.057f/base;
    if(change>0&&sideTime>braking)
        acceleration=std::min(acceleration,change/(sideTime-braking));
    auto along=approach(forward,target,acceleration,dt-braking);
    velocity=dir*along.speed+side*std::copysign(across.speed,lateral);
    return dir*(along.distance+coast)+side*std::copysign(across.distance,lateral);
}
}
void WalkInput::move(const World& world,Camera& camera,vec2 axis,float baseSpeed,
                     bool sprint,bool precise,float dt,bool assist,bool allowDrop){
    float amount=glm::length(axis);
    if(!(amount>1.e-5f)||!std::isfinite(amount)||!(baseSpeed>0)||!std::isfinite(baseSpeed)||!(dt>0)||
       camera.fly||camera.tour||camera.boat.active()){
        reset();return;
    }
    if(camera.relocation!=relocation){reset();relocation=camera.relocation;}
    dt=std::min(dt,.05f);
    axis/=amount;
    float yaw=glm::radians(camera.yaw);
    vec2 right(cosf(yaw),sinf(yaw)),front(right.y,-right.x);
    vec2 dir=right*axis.x+front*axis.y;
    bool balanced=assist&&camera.traverse.perched&&balanceOnRail(world,camera.feet(),dir);
    if(balanced)axis={glm::dot(dir,right),glm::dot(dir,front)};
    float goal=pace(world,camera,dir,baseSpeed,sprint&&!precise);
    if(balanced)goal=std::min(goal,sprint&&!precise?2.44f:1.58f);
    if(camera.traverse.spring)
        goal*=1.f-.31f*glm::smoothstep(.025f,.35f,camera.traverse.waterDepth);
    goal*=std::min(1.f,amount)*(precise?.45f:1.f);
    vec2 travel;
    if(assist){
        travel=steer(velocity,axis,goal,baseSpeed,dt);
        brakeForImpact(world,camera,axis,dir,baseSpeed,dt,velocity,travel,allowDrop);
    }else{
        // Classic direct steering also serves pointer routes. Respect the
        // controller's requested slowdown immediately near a destination.
        float speed=glm::length(velocity);
        if(amount<.9999f)speed=std::min(speed,goal);
        auto along=approach(speed,goal,baseSpeed/.095f,dt);
        velocity=axis*along.speed;
        travel=axis*along.distance;
    }
    float distance=glm::length(travel);
    if(distance<1.e-7f)return;
    vec3 start=camera.eye;
    float prior=camera.bodyYaw;
    camera.move(world,{travel.x/distance,0,travel.y/distance},distance,allowDrop);
    vec2 moved(camera.eye.x-start.x,camera.eye.z-start.z);
    // Never store a full sprint against a wall. A sideways move after a
    // blocked push must start from rest, just as a fresh key press does.
    // A reversal can integrate to less than a position ULP. That one
    // frame of negligible displacement is not a collision.
    float actual=glm::length(moved);
    vec2 requested=right*travel.x+front*travel.y;
    bool same=glm::dot(lastIntent,dir)>.86f;
    if(lastIntent==vec2{}){
        // Starting from rest already facing the requested direction is
        // also a continuous heading, even against a post on frame one.
        float a=glm::radians(prior);
        same=glm::dot(dir,vec2(sinf(a),-cosf(a)))>.999f;
    }
    lastIntent=dir;
    if(distance>.00001f&&actual<distance*.065f){
        // Contact at the seam between two posts can alternate between
        // tiny displacements with opposite signs. Stop the run without
        // discarding the last stable heading or the player's held input.
        velocity={};
        camera.bodyYaw=prior;
        contact=.186f;
        return;
    }
    // Clip the capsule immediately, but spread a deflection of the torso
    // over a short part of one stride. Between balusters the collision
    // normal can change several times within the same planted footstep.
    // A deliberate turn, a release or a camera cut supersedes the filter.
    if(!same||camera.traverse.active()){contact=0;return;}
    // At high refresh rates even a 4-degree contact change can look
    // like a flick. Scale the activation angle down with frame time.
    if(glm::length(moved-requested)>std::min(.047f,3.6f*dt)*distance){
        contact=.186f;
        if(actual<dt*.055f||glm::dot(moved,requested)<=0.f){
            camera.bodyYaw=prior;
            return;
        }
    }else contact=std::max(0.f,contact-dt);
    if(contact<=0)return;
    float angle=std::remainder(camera.bodyYaw-prior,360.f);
    float speed=glm::clamp(actual/dt/baseSpeed,.14f,1.25f);
    float limit=(136.f+124.f*speed)*dt;
    float weight=glm::smoothstep(0.f,.095f,contact);
    float eased=angle*(1.f-expf(-dt*14.5f));
    float turn=glm::clamp(glm::mix(angle,eased,weight),-limit,limit);
    camera.bodyYaw=std::remainder(prior+turn,360.f);
    if(std::abs(angle-turn)>.05f)contact=std::max(contact,dt+.001f);
}
} // namespace zh
