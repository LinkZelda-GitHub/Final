#include "world.hpp"
#include "canoe.hpp"
#include "traversal.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
float bridgeWidth(float z) {return z<0 ? 1.72f : z==0 ? 1.54f : 1.37f;}
float bridgeHeight(float x,float z){
    float t=glm::clamp(std::abs(x)/reach,0.f,1.f);
    return lane+(z==0?1.95f:z<0?.58f:.88f)*(1-t*t);
}
static float dockOffset(vec2 p){
    float nearest=100.f;
    for(float z:docks){
        if(p.x>0&&z==9.8f)continue;
        if(std::abs(p.y-z)<std::abs(nearest))nearest=p.y-z;
    }
    return nearest;
}
static constexpr float dockMargin=1.21f;
static bool atDock(vec2 p){return std::abs(dockOffset(p))<dockMargin;}
static float bridgeClearance(float x){
    // The square end caps extend farther than the intermediate finials.
    // Ease into a wider margin only as the walker reaches the abutments.
    return .338f+.084f*glm::smoothstep(reach-.85f,reach-.35f,x);
}
float ground(vec2 p) {
    if(std::abs(p.x)<bank&&atDock(p))
        return glm::clamp(lane-(bank-std::abs(p.x))*.51f,.34f,lane);
    for(float z:bridges)
        if(std::abs(p.y-z)<=bridgeWidth(z))return bridgeHeight(p.x,z);
    return lane;
}
bool Obstacle::contains(vec2 p,float padding) const {
    p-=center;
    vec2 q=glm::max(glm::abs(vec2(c*p.x-s*p.y,s*p.x+c*p.y))-half,vec2(0));
    return glm::dot(q,q)<padding*padding;
}
namespace {
// Return the normal of the same rounded rectangle that blocked the capsule.
// The last safe sample is used for the tangent, avoiding flips when a foot
// passes a post or slides across the corner of a turned pavilion.
vec2 outside(const Obstacle& o,vec2 p){
    p-=o.center;
    vec2 d(o.c*p.x-o.s*p.y,o.s*p.x+o.c*p.y);
    vec2 a=d-glm::clamp(d,-o.half,o.half);
    float l=glm::length(a);
    if(l<1.e-6f)return {};
    return vec2(o.c*a.x+o.s*a.y,o.c*a.y-o.s*a.x)/l;
}
struct WalkContact {
    vec2 normal{};
    bool curb=false;
};
bool clearStep(const World& w,vec2 p,float height,WalkContact* contact=nullptr){
    float x=std::abs(p.x),zAbs=std::abs(p.y);
    auto stop=[&](vec2 n){if(contact)contact->normal=n;return false;};
    if(!sceneInside(p)){
        auto d=sceneClamp(p)-p;
        return stop(glm::dot(d,d)>0?glm::normalize(d):vec2{});
    }
    // Outlying hills are playable where there is a real triangle. Never
    // extend the nominal street height out over the valley.
    if((x>18.5f||zAbs>46.8f)&&std::abs(w.floorAt(p,height)-height)>.23f)return stop({});
    bool raised=height>lane+.32f;
    if(inRiver(p)&&height<.15f)return stop({glm::sign(p.x),0});
    if(inPond(p))return stop({});
    if((!raised||zAbs<41.f)&&zAbs<50.5f){
        if(x<reach+.2f)for(float z:bridges){
            float d=std::abs(p.y-z),width=bridgeWidth(z);
            if(d<width+.22f){
                float inner=d-width+bridgeClearance(x),outer=width+.22f-d;
                if(inner<0)return true;
                // From the lane the walker first meets the end of the
                // post. Use the closest face on each side of the corner.
                if(reach+.2f-x<std::min(inner,outer))return stop({glm::sign(p.x),0});
                return stop({0,inner<outer?-glm::sign(p.y-z):glm::sign(p.y-z)});
            }
        }
        if(x<bank+.17f){
            if(!raised&&x>=2.54f){
                float side=dockOffset(p);
                if(std::abs(side)<dockMargin)return true;
                // At the last tread the side edge faces along the river.
                // Keep the uphill part of an oblique stride onto the lane.
                if(std::abs(side)-dockMargin<bank+.17f-x)return stop({0,-glm::sign(side)});
            }
            return stop({glm::sign(p.x),0});
        }
    }
    auto touches=[&](const Obstacle& o,float radius,float top){
        if(!o.contains(p,radius))return false;
        if(contact)*contact={outside(o,p),top<=height+.213f};
        return true;
    };
    // Leave shoulder clearance beside a raised flight. The step query
    // excludes the tread supporting the walker and empty space below
    // wooden stairs, so it does not block normal ascent or passage.
    if(auto hit=w.stairBlock(p,height,walkHeight,shinRadius,.213f))
        return stop(outside(hit->area,p));
    for(const auto& o:w.nearWalls(p)){
        if(height>=lane+o.height-.031f||height+walkHeight<=lane-.02f)continue;
        float radius=std::max(o.half.x,o.half.y)>.44f?shoulderRadius:shinRadius;
        if(touches(o,radius,lane+o.height))return false;
    }
    for(const auto& b:w.nearBarriers(p)){
        if(b.top<=height+.031f||b.bottom>=height+walkHeight)continue;
        // A sloping rail gradually moves from hip to shoulder level.
        float room=glm::smoothstep(1.24f,1.67f,b.top-height);
        if(touches(b.area,glm::mix(shinRadius,shoulderRadius,room),b.top))return false;
    }
    for(const auto& b:w.nearFaces(p)){
        if(b.top<=height+.04f||b.bottom>=height+walkHeight)continue;
        if(touches(b.area,shinRadius,b.top))return false;
    }
    for(const auto& d:w.doors){
        if(d.sill.y>=height+walkHeight||d.sill.y+d.height<=height)continue;
        vec2 q=d.local(p);
        if(std::abs(q.y)>.35f||std::abs(q.x)>d.width+.4f)continue;
        for(int side:{-1,1})if(touches(d.leaf(side),shoulderRadius+.008f,d.sill.y+d.height))return false;
    }
    return true;
}
// A short frame can end a few millimetres below the crest that a
// longer stride would clear. Check the remaining rise along the requested
// heading. Only the actual step may be committed, never this probe.
bool clearsCrest(const World& w,vec2 p,float start,vec2 q,float next){
    constexpr float span=.034f,maxRise=.036f;
    vec2 step=q-p;
    float distance=glm::length(step);
    if(distance<.00001f||distance>=span||next>start+maxRise)return false;
    vec2 end=p+step*(span/distance),slope{};
    float top=w.terrainAt(end,&slope);
    if(top<next-.001f||top>start+maxRise||glm::dot(slope,slope)>sq(maxWalkGrade))return false;
    auto supported=[&](vec2 at,float y){
        return std::abs(w.floorAt(at,start)-y)<.001f&&!w.onSteps(at,y)&&clearStep(w,at,y);
    };
    if(std::abs(w.terrainAt(p)-start)>.001f||w.onSteps(p,start)||!supported(end,top))return false;
    vec2 middle=(q+end)*.5f;
    float h=w.terrainAt(middle);
    return h>=next-.001f&&h<=top+.001f&&supported(middle,h);
}
}
bool World::canStand(vec2 p,float height) const{return clearStep(*this,p,height);}
// A surface may support the feet while still being too steep to walk
// uphill. Share the directional check with click-to-walk path planning.
bool walkableGrade(const World& w,vec2 at,float floor,vec2 direction,vec2* normal){
    if(std::abs(at.x)<=18.f&&std::abs(at.y)<=46.f)return true;
    vec2 slope{};
    float dirt=w.terrainAt(at,&slope);
    if(std::abs(floor-dirt)>=.006f||glm::dot(slope,slope)<=sq(maxWalkGrade)||
       glm::dot(direction,slope)<=0||w.onSteps(at,floor))return true;
    if(normal)*normal=-glm::normalize(slope);
    return false;
}
bool World::walkable(vec2 p) const{
    return canStand(p,floorAt(p,ground(p)));
}
vec3 World::landing(vec2 p,float referenceY) const{
    p=sceneClamp(p);
    auto floor=[&](vec2 q){return vec3(q.x,floorAt(q,referenceY),q.y);};
    auto safe=[&](vec3 q){return canStand({q.x,q.z},q.y);};
    vec3 here=floor(p);
    if(safe(here))return here;
    for(int r=1;r<=80;r++)for(int i=0;i<48;i++){
        float a=i*PI/24;
        vec3 q=floor(p+vec2(cosf(a),sinf(a))*(.15f*r));
        if(safe(q))return q;
    }
    return floor({0,27});
}
vec2 World::nearestPath(vec2 p) const{
    vec3 q=landing(p,lane);
    return {q.x,q.z};
}

static vec3 onFoot(float x,float z){return {x,ground({x,z})+eyeHeight,z};}
const std::array<View,9> views{{
    {onFoot(.08f,26.035f),-.52f,-1.45f,false,"听雨桥"},
    {onFoot(4.84f,18.80f),-.8f,-4.f,false,"灯市长街"},
    {{-1.31f,1.18f,10.85f},6.8f,3.f,true,"水上看桥"},
    {onFoot(.27f,-1.065f),-3.5f,.67f,false,"望月桥"},
    {onFoot(-4.98f,-14.22f),164.f,-2.6f,false,"乌篷埠"},
    {onFoot(-1.33f,-29.19f),-1.f,5.5f,false,"风荷廊"},
    {{12.5f,18.4f,41.5f},-17.f,-18.f,true,"云上枕河"},
    {onFoot(15.19f,-2.76f),0,-22.f,false,"听风园"},
    {onFoot(-12.45f,.12f),90,-2.3f,false,"月洞门"}
}};
vec3 Camera::forward() const {
    float y=glm::radians(yaw), p=glm::radians(pitch);
    return {sinf(y)*cosf(p),sinf(p),-cosf(y)*cosf(p)};
}
void Camera::inspect(){
    if(fly||tour||boat.active()||traverse.controlling())return;
    inspecting=!inspecting;
    if(!inspecting)return;
    if(!thirdPerson)bodyYaw=yaw;
    inspectYaw=bodyYaw+194.f;
    inspectPitch=-2.5f;
    inspectDistance=portraitDefault;
}
void Camera::jump(int i) {
    traverse={};
    inspecting=false;
    boat.leave();
    auto v=views.at(i);
    ++relocation;
    eye=v.eye; bodyYaw=yaw=v.yaw; pitch=v.pitch; fly=v.fly; tour=false;
}
void Camera::perspective(const World& w,bool third){
    inspecting=false;
    if(fly)toggleFlight(w);
    if(third&&!thirdPerson&&!boat.active()&&!traverse.controlling())bodyYaw=yaw;
    if(traverse.active()){traverse.manualView=true;traverse.autoView=false;}
    thirdPerson=third;
}
void Camera::toggleTour(const World& w){
    if(tour)toggleFlight(w);
    else {traverse={};tour=true;cruise(0);}
}
void Camera::toggleFlight(const World& w) {
    traverse={};
    inspecting=false;
    boat.leave();
    tour=false;
    fly=!fly;
    if(!fly){
        bodyYaw=yaw;
        resumeFromFlight(*this,w);
    }
}
void Camera::move(const World& w,vec3 input,float distance,bool allowDrop) {
    if(boat.active()||traverse.controlling()||glm::dot(input,input)<.0001f)return;
    inspecting=false;
    if(tour){
        toggleTour(w);
        if(traverse.controlling())return;
    }
    vec3 f=forward(),r=glm::normalize(glm::cross(f,up(1)));
    if(!fly){f=glm::normalize(vec3(f.x,0,f.z));input.y=0;}
    vec3 d=f*input.z+r*input.x+up(input.y);
    d*=distance/std::max(1.f,glm::length(d));
    if(fly){
        eye=glm::clamp(eye+d,vec3(sceneMin.x,.42f,sceneMin.y),vec3(sceneMax.x,63,sceneMax.y));
        return;
    }
    if(traverse.perched){walkPerch(*this,w,d);return;}
    vec2 p(eye.x,eye.z);
    float height=eye.y-eyeHeight;
    float stride=glm::length(d);
    int n=std::max(1,int(ceilf(stride/.069f)));
    // A sweep uses several short probes in a slow frame. Share the
    // height budget across them, including the tangent after a contact.
    // Otherwise the walker can take three steps down into a narrow
    // trough before the camera sees the first one.
    const float startHeight=height,maxRise=std::max(.224f,1.24f*stride);
    auto probe=[&](vec2 q,float& floor,WalkContact* contact=nullptr,bool direct=false){
        // Commit and test the same foot height. Reconstructing it from
        // the eye can otherwise widen a rail by one ulp after a legal hit.
        floor=(w.floorAt(q,height)+eyeHeight)-eyeHeight;
        if(std::abs(floor-height)>.221f||(allowDrop&&std::abs(floor-startHeight)>maxRise)){
            // Approach a flight from a landing, not from the void beside it.
            auto run=w.stepAt(p,height);
            if(contact&&run)contact->normal={-run->forward.y,run->forward.x};
            return false;
        }
        if(floor>height+.00001f&&!walkableGrade(w,q,floor,q-p,contact?&contact->normal:nullptr)&&
           !(direct&&clearsCrest(w,p,height,q,floor)))return false;
        return clearStep(w,q,floor,contact);
    };
    // A descending handrail can move from hip to shoulder height. The
    // bridge caps also widen toward the bank. When the horizontal slide
    // hits the same surface again, find the shallowest clear tangent.
    auto followEdge=[&](vec2 previous,vec2 normal,vec2 incoming,vec2& step,float& floor){
        float alignment=glm::dot(previous,normal);
        if(alignment<.80f)return false; // a separate wall or a sharp corner
        vec2 along=glm::normalize(step);
        // Cover the change in direction at a rounded joint plus the
        // slope of the widening rail. Cap the search before inward pressure
        // cancels forward motion. Projecting the input avoids a speed boost.
        float lo=0.f,hi=.32f+std::max(0.f,-glm::dot(along,normal)/alignment);
        float pressure=-glm::dot(incoming,previous);
        if(pressure>0)hi=std::min(hi,.75f*glm::length(step)/pressure);
        auto project=[&](float slope){
            vec2 axis=along+previous*slope;
            return axis*(glm::dot(incoming,axis)/glm::dot(axis,axis));
        };
        float level;
        if(!probe(p+project(hi),level))return false;
        for(int i=0;i<8;i++){
            float mid=(lo+hi)*.5f,trial;
            if(probe(p+project(mid),trial)){hi=mid;level=trial;}
            else lo=mid;
        }
        step=project(hi);
        floor=level;
        return true;
    };
    for(int k=0;k<n;k++){
        vec2 step(d.x/n,d.z/n),previous{},incoming{};
        for(int slide=0;slide<3;slide++){
            WalkContact hit{};
            float floor;
            // A projected slide or binary contact probe cannot borrow
            // support from a different heading to get up a steep bank.
            if(probe(p+step,floor,&hit,allowDrop&&slide==0)||
               (slide&&followEdge(previous,hit.normal,incoming,step,floor))){
                if(allowDrop&&steepDrop(w,p,height,p+step,floor)){
                    eye={p.x,height+eyeHeight,p.y};
                    walkPerch(*this,w,vec3(step.x,0,step.y)*float(n-k));
                    return;
                }
                p+=step;height=floor;break;
            }
            // Navigation previews intentionally avoid drops. A deliberate
            // manual stride can pass a bare ledge, using the same swept
            // collision and gravity as a step off a roof. Rails still stop it.
            vec2 q=p+step;
            bool quay=std::abs(q.x)<bank+.173f&&std::abs(q.y)<48.41f&&
                      height<=lane+.008f&&(std::abs(q.x)<std::abs(p.x)||atDock(p));
            // A boot can cross the low cheek of a pavilion stair or
            // a stone sill. Reuse the swept ledge solver so the foot is
            // supported on top and can step down freely on the far side.
            if(allowDrop&&sceneInside(q)&&(quay||hit.curb||floor<height-.221f)){
                eye={p.x,height+eyeHeight,p.y};
                walkPerch(*this,w,vec3(step.x,0,step.y)*float(n-k));
                return;
            }
            // Reach the actual contact point before projecting the rest of
            // the step. Separate X/Z retries would produce a stair-step
            // trajectory and alternating foot targets on a diagonal wall.
            float lo=0.f,hi=1.f,level=height;
            vec2 normal=hit.normal;
            for(int i=0;i<9;i++){
                float mid=(lo+hi)*.5f;
                WalkContact edge{};
                if(probe(p+mid*step,floor,&edge)){lo=mid;level=floor;}
                else {hi=mid;normal=edge.normal;}
            }
            p+=step*lo;height=level;
            vec2 left=step*(1-lo);
            if(glm::dot(normal,normal)<.5f){
                // An unguarded edge between two decks has no solid face.
                // Retain the longer component that remains on the deck.
                vec2 a(left.x,0),b(0,left.y);
                if(std::abs(left.y)>std::abs(left.x))std::swap(a,b);
                if(probe(p+a,floor)){p+=a;height=floor;}
                else if(probe(p+b,floor)){p+=b;height=floor;}
                break;
            }
            vec2 tangent=left-normal*glm::dot(left,normal);
            if(glm::dot(tangent,tangent)<std::max(1.e-11f,.013f*glm::dot(step,step)))break;
            previous=normal;
            incoming=left;
            step=tangent;
        }
    }
    // Use the successful, post-collision displacement. Pushing on a railing
    // must neither rotate the body nor advance its gait.
    vec2 delta=p-vec2(eye.x,eye.z);
    // Approaching a fence almost head-on leaves a tiny tangential component.
    // Do not turn through 90 degrees or shuffle sideways because of it.
    // At an inside corner a second tangent can point back along the
    // first. Reject motion away from the requested direction so that
    // the feet do not shuffle in and out of the same narrow seam.
    if(glm::dot(delta,delta)<sq(.048f*distance)||glm::dot(delta,vec2(d.x,d.z))<=0.f)return;
    if(glm::dot(delta,delta)>1.e-10f)bodyYaw=glm::degrees(atan2f(delta.x,-delta.y));
    eye={p.x,height+eyeHeight,p.y};
}
void Camera::cruise(float dt){
    boat.leave();
    inspecting=false;
    fly=true;
    tourTime=fmodf(tourTime+dt,72.f);
    float a=tourTime*2*PI/72;
    float z=24.5f*cosf(a);
    eye={1.14f*sinf(a*3),1.45f+3.25f*expf(-sq(z/5.2f))+.95f*sq(cosf(a)),z};
    yaw=90-96*tanhf(4*sinf(a)) + 6*sinf(a*5);
    pitch=1-9*expf(-sq(z/6.f));
}
const char* Camera::location() const {
    if(boat.active())return "行舟";
    if(traverse.spring)return eye.x< -35.32f?"栖云峰 · 石泉":"西山 · 溪涧";
    if(traverse.inWater()&&inPond({eye.x,eye.z}))return "听风园 · 鱼池";
    if(!fly&&!tour&&feet().y<=lane+.19f){
        for(const auto& pier:piers){
            float x=pier.side*eye.x;
            if(x>=1.98f&&x<=4.92f&&std::abs(eye.z-pier.z)<1.21f)return pier.name;
        }
    }
    if(traverse.inWater()){
        for(float z:bridges)if(std::abs(eye.z-z)<bridgeWidth(z))
            return z==0?"望月桥下":z>0?"听雨桥下":"风荷廊下";
        return "枕河";
    }
    if(tour)return "泛舟";
    if(!fly&&std::abs(eye.z)>50.f)return eye.z<0?"栖霞塔":"醉月阁";
    if(eye.x< -33.5f)return "栖云峰";
    if(eye.y>10)return "云上枕河";
    if(std::abs(eye.x)>8&&std::abs(eye.x)<12&&(std::abs(eye.z)<2||std::abs(eye.z-27)<2))return "月洞门";
    if(eye.x< -18.5f)return "西山";
    if(std::abs(eye.x)>12)return eye.x<0?"竹里巷":"听风园";
    if(std::abs(eye.z)<2.1f)return "望月桥";
    if(eye.z>24&&eye.z<30)return "听雨桥";
    if(eye.z<-25&&eye.z>-31)return "风荷廊";
    if(eye.z<-31)return "栖霞塔";
    if(eye.z>30)return "南渡口";
    if(std::abs(eye.x)<bank)return "枕河";
    return eye.z>0?"灯市长街":"乌篷埠";
}
void Clock::choose(int i){
    seasonTarget=float((i%4+4)%4);
    daysElapsed=0;
}
void Clock::tick(float dt){
    if(running){
        hour+=24*dt/daySeconds;
        if(cycle&&hour>=24){
            daysElapsed+=int(hour/24);
            if(daysElapsed>=daysPerSeason){
                int remainder=daysElapsed%daysPerSeason;
                choose(int(seasonTarget)+daysElapsed/daysPerSeason);
                daysElapsed=remainder;
            }
        }
        hour=fmodf(hour,24);
    }
    float d=fmodf(seasonTarget-season+6,4)-2;
    if(d<=-2)d=2;
    if(std::abs(d)<dt*.72f)season=seasonTarget;
    else season=fmodf(season+4+copysignf(dt*.72f,d),4);
}
vec4 Clock::weights() const {
    vec4 w(0);
    float s=glm::smoothstep(0.f,1.f,season-floorf(season));
    int i=int(season)%4;
    w[i]=1-s;w[(i+1)%4]=s;
    return w;
}
namespace {
// Cloud cover, rain and waterborne mist. Preserve the four existing presets.
constexpr vec3 targets[]={{0,0,0},{.84f,0,0},{.87f,.37f,0},{1,1,0},
                          {.52f,0,1.f},{.76f,.18f,.53f}};
static_assert(sizeof(targets)/sizeof(targets[0])==Weather::count);
float approach(float value,float goal,float step){
    return value+glm::clamp(goal-value,-step,step);
}
}
void Weather::choose(int index,bool instant){
    mode=(index%count+count)%count;
    mistTarget=targets[mode].z;
    if(instant){
        cloud=targets[mode].x;rain=targets[mode].y;wet=std::sqrt(rain);mist=mistTarget;
    }
}
vec2 Weather::direction()const{
    return {cosf(glm::radians(angle)),sinf(glm::radians(angle))};
}
void Weather::tick(float dt){
    cloud=approach(cloud,targets[mode].x,.44f*dt);
    rain=approach(rain,targets[mode].y,.55f*dt);
    mist=approach(mist,mistTarget,dt*(mistTarget>mist?.32f:.23f));
    float targetWet=std::sqrt(rain);
    wet=approach(wet,targetWet,dt*(targetWet>wet?.32f:.049f));
    drift+=direction()*speed()*dt;
}
}
