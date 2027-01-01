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
struct Pace {
    float speed,acceleration;
};
Pace pace(const World& world,const Camera& c,vec2 dir,float base,bool sprint,bool precise){
    vec3 foot=c.feet();
    vec2 p(foot.x,foot.z);
    const float flat=base*(sprint?1.72f:1.f),streetPush=base/.095f;
    auto onSteps=[&](const StairRun* run){
        float goal=flat,acceleration=streetPush;
        float axis=glm::dot(dir,run->forward);
        float across=std::abs(axis);
        float grade=run->rise/run->run;
        goal*=glm::mix(1.f,glm::clamp(1.f-.64f*grade,.53f,.90f),across);
        if(run->count>1){
            float limit=grade>.50f?(sprint?2.10f:1.24f):(sprint?2.28f:1.47f);
            // Limit the component across the nosings in treads/second.
            // Leave room to sidestep. Higher risers need a longer push,
            // while a descent can begin the next step a little earlier.
            float cadence=(sprint?2.84f:1.96f)+.19f*glm::clamp(base-2.15f,-1.f,1.25f);
            cadence+=.17f*(1.f-glm::smoothstep(.11f,.19f,run->rise))-.14f*std::min(axis,0.f);
            // Precise movement scales the whole velocity again below.
            if(precise)cadence*=1.29f;
            float flight=cadence*run->run/std::max(.38f,across);
            goal=std::min({goal,limit,flight});
            float s=run->local(p).y,end=run->run*run->count;
            float outside=std::max(-s,s-end);
            bool approach=(s<0&&axis>0)||(s>end&&axis<0);
            float distance=approach?.26f+.69f*across:.12f+.51f*across;
            float landing=glm::smoothstep(approach?.22f:.08f,distance,outside);
            // Leave time for the weight transfer from rest. Using the
            // full street acceleration reaches a short tread's speed in
            // a single frame and rushes the very first knee lift.
            float push=goal*(precise?.45f:1.f)/(.09f+.052f*across);
            acceleration=glm::mix(std::min(push,acceleration),acceleration,landing);
            goal=glm::mix(goal,flat,landing);
        }
        return Pace{goal,acceleration};
    };
    auto run=world.stepAt(p,foot.y);
    Pace current=run?onSteps(run):Pace{flat,streetPush};
    // On a corner landing the old flight's last flat tread can overlap
    // the approach to the next. Keep the slower pace through the turn.
    float s=run?run->local(p).y:0.f;
    if(!run||s<=0.f||s>=run->run*(run->count-.5f)){
        for(float probe:{.66f,-.34f}){
            if(run&&probe<0)break;
            auto next=world.stepAt(p+dir*probe,foot.y);
            if(!next||next==run||next->count<=1)continue;
            vec2 local=next->local(p);
            float axis=glm::dot(dir,next->forward);
            float along=axis*probe,end=next->run*next->count;
            if(!((local.y<0&&along>0)||(local.y>end&&along<0)))continue;
            // On a diagonal the walker may still be outside the width of
            // the stairs. Check where the path crosses the actual opening.
            if(run||std::abs(local.x)>.5f*next->width+.02f){
                if(probe<0||std::abs(axis)<.38f)continue;
                float edge=axis>0?0.f:end;
                vec2 crossing=p+dir*((edge-local.y)/axis);
                float level=next->lower.y+(axis>0?0.f:next->rise*next->count);
                if(std::abs(next->local(crossing).x)>.5f*next->width||std::abs(level-foot.y)>.1f)continue;
                // A return rail can separate the top landing from the
                // descending flight. Don't brake while rounding its end.
                if(axis<0&&!world.canStand((p+crossing)*.5f,foot.y))continue;
            }
            Pace incoming=onSteps(next);
            return incoming.speed<current.speed?incoming:current;
        }
    }
    if(run)return current;
    float goal=flat;
    if(!c.traverse.perched&&!c.traverse.spring&&(std::abs(p.x)>18.f||std::abs(p.y)>46.f)){
        // Measure progress on the rendered bank. On a steep grade the
        // trailing leg has to lift the pack, or brake it on the way down.
        // Crossing the grade needs a smaller adjustment for balance.
        vec2 gradient;
        float earth=world.terrainAt(p,&gradient);
        if(std::abs(earth-foot.y)<.021f){
            float along=std::min(1.43f,std::abs(glm::dot(dir,gradient)));
            float side=std::min(1.43f,std::abs(glm::dot(vec2(-dir.y,dir.x),gradient)));
            // Read the rise under the next step before planting the
            // leading boot on a steeper triangle. Ignore disconnected
            // terrain on the far side of a ledge.
            constexpr float look=.52f;
            float ahead=std::abs(world.terrainAt(p+dir*look)-earth)/look;
            along=std::max(along,ahead*(1.f-glm::smoothstep(1.32f,1.55f,ahead)));
            float slope=sq(along);
            goal/=std::sqrt(1.f+(4.1f+1.4f*slope)*slope+1.85f*sq(side));
            if(along>.01f)goal=std::min(goal,(sprint?1.04f:.767f)/along);
        }
    }
    return {goal,streetPush};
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
// Take the outside line along a rail with slightly projecting posts.
// Steering into each 4 cm recess only to be deflected by the next post
// made every stride lurch. Require a continuous rail backing the posts
// and an oblique approach, so openings and isolated corners stay free.
vec2 followRail(const World& world,const Camera& c,vec2 step,float length){
    vec3 foot=c.feet();
    vec2 p(foot.x,foot.z),normal{};
    const Barrier* rail=nullptr;
    float gap=.49f,depth=0;
    auto barriers=world.nearBarriers(p);
    for(const auto& b:barriers){
        if(b.top<=foot.y+.031f||b.bottom>=foot.y+walkHeight)continue;
        auto& o=b.area;
        float span=std::max(o.half.x,o.half.y);
        float thin=std::min(o.half.x,o.half.y);
        if(span<.54f||thin>.19f)continue;
        vec2 n=o.half.x>o.half.y?vec2(o.s,o.c):vec2(o.c,-o.s);
        float d=glm::dot(p-o.center,n);
        if(std::abs(d)-thin>=gap||std::abs(d)-thin<shinRadius-.015f)continue;
        n*=glm::sign(d);
        float toward=-glm::dot(step,n);
        if(toward<.10f*length||toward>.94f*length||
           std::abs(glm::dot(p+step-o.center,vec2(n.y,-n.x)))>span)continue;
        rail=&b;
        gap=std::abs(d)-thin;
        normal=n;
        depth=thin;
    }
    if(!rail)return step;
    vec2 tangent(normal.y,-normal.x);
    float keep=0;
    for(const auto& b:barriers){
        if(b.top<=foot.y+.031f||b.bottom>=foot.y+walkHeight||
           b.bottom>rail->top||b.top<rail->bottom)continue;
        auto& o=b.area;
        if(std::max(o.half.x,o.half.y)>.176f)continue;
        vec2 axes=glm::abs(vec2(o.c*normal.x-o.s*normal.y,o.s*normal.x+o.c*normal.y));
        float radius=glm::dot(axes,o.half);
        float offset=glm::dot(o.center-rail->area.center,normal)-depth;
        float front=offset+radius;
        if(front<.005f||front>.125f||offset-radius>.008f)continue;
        float edge=std::abs(glm::dot(p+step-o.center,tangent))-glm::dot(vec2(axes.y,axes.x),o.half);
        float room=glm::smoothstep(1.24f,1.67f,b.top-foot.y);
        float extent=front+glm::mix(shinRadius,shoulderRadius,room)+.0005f;
        keep=std::max(keep,glm::mix(extent,shinRadius,glm::smoothstep(.219f,.47f,edge)));
    }
    if(keep<=shinRadius)return step;
    // Limit the correction by distance travelled. If we started with
    // a shoulder already inside the line, ease back over a few steps.
    float limit=std::min(-glm::dot(step,normal),.34f*std::abs(glm::dot(step,tangent)));
    return step+normal*std::max(0.f,std::min(limit,keep-gap)-glm::dot(step,normal));
}
vec2 steer(vec2& velocity,vec2 dir,float target,float base,float push,float dt){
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
    float acceleration=change>0?push:base/.055f;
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
    auto gait=pace(world,camera,dir,baseSpeed,sprint&&!precise,precise);
    float goal=gait.speed;
    if(balanced)goal=std::min(goal,sprint&&!precise?2.44f:1.58f);
    if(camera.traverse.spring)
        goal*=1.f-.31f*glm::smoothstep(.025f,.35f,camera.traverse.waterDepth);
    goal*=std::min(1.f,amount)*(precise?.45f:1.f);
    vec2 travel;
    if(assist){
        travel=steer(velocity,axis,goal,baseSpeed,gait.acceleration,dt);
        brakeForImpact(world,camera,axis,dir,baseSpeed,dt,velocity,travel,allowDrop);
    }else{
        // Classic direct steering also serves pointer routes. Respect the
        // controller's requested slowdown immediately near a destination.
        float speed=glm::length(velocity);
        if(amount<.9999f)speed=std::min(speed,goal);
        auto along=approach(speed,goal,goal>speed?gait.acceleration:baseSpeed/.095f,dt);
        velocity=axis*along.speed;
        travel=axis*along.distance;
    }
    float distance=glm::length(travel);
    if(distance<1.e-7f)return;
    vec3 start=camera.eye;
    float prior=camera.bodyYaw;
    vec2 requested=right*travel.x+front*travel.y;
    if(assist&&!camera.traverse.perched&&!camera.traverse.inWater()&&!precise){
        vec2 step=followRail(world,camera,requested,distance);
        if(step!=requested)travel={glm::dot(step,right),glm::dot(step,front)};
    }
    camera.move(world,{travel.x/distance,0,travel.y/distance},distance,allowDrop);
    vec2 moved(camera.eye.x-start.x,camera.eye.z-start.z);
    // Never store a full sprint against a wall. A sideways move after a
    // blocked push must start from rest, just as a fresh key press does.
    // A reversal can integrate to less than a position ULP. That one
    // frame of negligible displacement is not a collision.
    float actual=glm::length(moved);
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
