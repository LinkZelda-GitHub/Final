#include "world.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
float bridgeWidth(float z) {return z<0 ? 1.72f : z==0 ? 1.54f : 1.37f;}
float bridgeHeight(float x,float z){
    float t=glm::clamp(std::abs(x)/reach,0.f,1.f);
    return lane+(z==0?1.95f:z<0?.58f:.88f)*(1-t*t);
}
static bool atDock(vec2 p){
    for(float z:docks){
        if(p.x>0&&z==9.8f)continue;
        if(std::abs(p.y-z)<1.21f)return true;
    }
    return false;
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
    vec2 q=glm::abs(vec2(c*p.x-s*p.y,s*p.x+c*p.y))-half;
    return glm::length(glm::max(q,vec2(0)))<padding;
}
bool World::walkable(vec2 p) const {
    float x=std::abs(p.x);
    if(x>18.5f||std::abs(p.y)>46.8f)return false;
    for(float z:bridges){
        float d=std::abs(p.y-z), width=bridgeWidth(z);
        if(x<reach+.2f&&d<width+.22f)return d<width-.34f;
    }
    if(x<bank+.17f)return x>=2.54f&&atDock(p);
    for(auto& o:walls)if(o.contains(p,.19f))return false;
    return true;
}
vec2 World::nearestPath(vec2 p) const {
    p=glm::clamp(p,vec2(-18,-46),vec2(18,46));
    if(walkable(p))return p;
    for(int r=1;r<=80;r++)for(int i=0;i<48;i++){
        float a=i*PI/24;
        vec2 q=p+vec2(cosf(a),sinf(a))*(.15f*r);
        if(walkable(q))return q;
    }
    return {0,27};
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
    if(fly||tour)return;
    inspecting=!inspecting;
    if(!inspecting)return;
    if(!thirdPerson)bodyYaw=yaw;
    inspectYaw=bodyYaw+194.f;
    inspectPitch=-2.5f;
    inspectDistance=portraitDefault;
}
void Camera::jump(int i) {
    inspecting=false;
    auto v=views.at(i);
    ++relocation;
    eye=v.eye; bodyYaw=yaw=v.yaw; pitch=v.pitch; fly=v.fly; tour=false;
}
void Camera::perspective(const World& w,bool third){
    inspecting=false;
    if(fly)toggleFlight(w);
    if(third&&!thirdPerson)bodyYaw=yaw;
    thirdPerson=third;
}
void Camera::toggleTour(const World& w){
    if(tour)toggleFlight(w);
    else {tour=true;cruise(0);}
}
void Camera::toggleFlight(const World& w) {
    inspecting=false;
    tour=false;
    if(fly){
        vec2 p=w.nearestPath({eye.x,eye.z});
        eye=onFoot(p.x,p.y);
        bodyYaw=yaw;
    }
    fly=!fly;
}
void Camera::move(const World& w,vec3 input,float distance) {
    if(glm::dot(input,input)<.0001f)return;
    inspecting=false;
    if(tour)toggleTour(w);
    vec3 f=forward(),r=glm::normalize(glm::cross(f,up(1)));
    if(!fly){f=glm::normalize(vec3(f.x,0,f.z));input.y=0;}
    vec3 d=f*input.z+r*input.x+up(input.y);
    d*=distance/std::max(1.f,glm::length(d));
    if(fly){
        eye=glm::clamp(eye+d,vec3(-26,.42f,-52),vec3(26,33,52));
        return;
    }
    vec2 p(eye.x,eye.z);
    int n=std::max(1,int(ceilf(distance/.09f)));
    for(int k=0;k<n;k++){
        vec2 q=p+vec2(d.x/n,0);
        if(w.walkable(q))p=q;
        q=p+vec2(0,d.z/n);
        if(w.walkable(q))p=q;
    }
    // Use the successful, post-collision displacement. Pushing on a railing
    // must neither rotate the body nor advance its gait.
    vec2 delta=p-vec2(eye.x,eye.z);
    // Approaching a fence almost head-on leaves a tiny tangential component.
    // Do not turn through 90 degrees or shuffle sideways because of it.
    if(glm::dot(delta,delta)<sq(.048f*distance))return;
    if(glm::dot(delta,delta)>1.e-10f)bodyYaw=glm::degrees(atan2f(delta.x,-delta.y));
    eye=onFoot(p.x,p.y);
}
void Camera::cruise(float dt){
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
    if(tour)return "泛舟";
    if(eye.y>10)return "云上枕河";
    if(std::abs(eye.x)<bank&&atDock({eye.x,eye.z}))return "浣花埠";
    if(std::abs(eye.x)>8&&std::abs(eye.x)<12&&(std::abs(eye.z)<2||std::abs(eye.z-27)<2))return "月洞门";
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
constexpr vec2 targets[]={{0,0},{.84f,0},{.87f,.37f},{1,1}};
float approach(float value,float goal,float step){
    return value+glm::clamp(goal-value,-step,step);
}
}
void Weather::choose(int index,bool instant){
    mode=(index%4+4)%4;
    if(instant){cloud=targets[mode].x;rain=targets[mode].y;wet=std::sqrt(rain);}
}
vec2 Weather::direction()const{
    return {cosf(glm::radians(angle)),sinf(glm::radians(angle))};
}
void Weather::tick(float dt){
    cloud=approach(cloud,targets[mode].x,.44f*dt);
    rain=approach(rain,targets[mode].y,.55f*dt);
    float targetWet=std::sqrt(rain);
    wet=approach(wet,targetWet,dt*(targetWet>wet?.32f:.049f));
    drift+=direction()*speed()*dt;
}
}

