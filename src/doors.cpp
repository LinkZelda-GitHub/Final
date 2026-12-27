#include "world.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
vec3 along(vec2 v,float d){return {v.x*d,0,v.y*d};}
}
vec2 Door::local(vec2 p) const{
    p-=vec2(sill.x,sill.z);
    return {glm::dot(p,axis),glm::dot(p,vec2(-axis.y,axis.x))};
}
float Door::offset() const{
    return (.5f*width+.043f)*glm::smoothstep(0.f,1.f,progress);
}
Obstacle Door::leaf(int side) const{
    float distance=side*(.25f*width+offset());
    return {vec2(sill.x,sill.z)+distance*axis,{.25f*width,.065f},axis.x,-axis.y};
}
bool Door::occupied(vec3 feet) const{
    vec2 p=local({feet.x,feet.z});
    return std::abs(p.y)<.43f&&std::abs(p.x)<width*.5f+.31f&&
        feet.y<sill.y+height&&feet.y+walkHeight>sill.y;
}
void Door::pose(std::vector<Instance>& out) const{
    out=leaves;
    vec4 d(along(axis,offset()),0);
    for(size_t i=0;i<out.size();i++)out[i].model[3]+=i<out.size()/2?-d:d;
}
void World::door(vec3 sill,float width,float height,vec3 wood,const char* label){
    vec2 axis=glm::normalize(vec2(frame[0].x,frame[0].z));
    doors.push_back({pos(sill),axis,width,height,label,false,0,{}});
    auto& parts=doors.back().leaves;
    // Both faces are finished: a recessed lower panel, a latticed paper
    // light and a pair of brass finger pulls fitted to the meeting stiles.
    const vec3 bronze=rgb(0xb48244),light=rgb(0xc8b084);
    const float w=width*.5f,t=.069f;
    for(float side:{-1.f,1.f}){
        vec3 center=sill+dx(side*w*.5f);
        auto part=[&](float x,float y,float z,float a,float b,float c,vec3 color,Surface mat=Wood){
            mat4 m=frame*translate(center+vec3(x,y,z));
            parts.push_back({glm::scale(m,vec3(a,b,c)),vec4(color,float(mat)),{}});
        };
        float opening=height-.91f;
        for(float k:{-1.f,1.f})
            part(k*(w-t)*.5f,height*.5f,0,t,height-.008f,.083f,wood);
        for(float y:{.081f,.805f,height-.069f})
            part(0,y,0,w-2*t,.123f,.081f,wood);
        part(0,.441f,0,w-2*t,.607f,.052f,wood*1.157f);
        part(0,.865f+(opening-.084f)*.5f,0,w-2*t,opening-.084f,.028f,light,Window);
        for(int k=-2;k<=2;k++)
            part(k*(w-2*t)/6,.866f+(opening-.084f)*.5f,0,.024f,opening-.084f,.05f,wood);
        for(float k:{.12f,.21f,.5f,.79f,.88f})
            part(0,.865f+(opening-.084f)*k,0,w-2*t,.025f,.052f,wood);
        for(float face:{-1.f,1.f}){
            for(float k:{-1.f,1.f}){
                part((w*.5f-.125f)*k,.44f,face*.029f,.023f,.45f,.015f,wood*.68f);
                part(0,.44f+.226f*k,face*.029f,w-.227f,.023f,.015f,wood*.68f);
            }
            float pull=side*(-w*.5f+.035f);
            part(pull,1.076f,face*.045f,.058f,.249f,.013f,bronze,Metal);
            part(pull,1.076f,face*.053f,.041f,.157f,.007f,rgb(0x3e2b1c),Metal);
            part(pull,1.076f,face*.067f,.019f,.191f,.018f,bronze,Metal);
            for(float k:{-1.f,1.f})
                part(pull,1.076f+.094f*k,face*.056f,.025f,.026f,.036f,bronze,Gold);
        }
    }
    // A recessed channel and lintel stay fixed while the leaves move.
    box(sill+up(height+.046f),{width*2+.18f,.085f,.119f},wood*.86f,Wood);
    box(sill+up(.002f),{width+.005f,.006f,.042f},bronze,Metal);
}
int World::nearbyDoor(vec3 feet) const{
    int pick=-1;
    float best=1.61f*1.61f;
    for(size_t i=0;i<doors.size();i++){
        const auto& d=doors[i];
        if(std::abs(feet.y-d.sill.y)>.46f)continue;
        vec2 v=d.local({feet.x,feet.z});
        float ds=glm::dot(v,v);
        if(std::abs(v.x)<.5f*d.width+.32f&&ds<best){pick=int(i);best=ds;}
    }
    return pick;
}
bool World::toggleDoor(vec3 feet){
    int i=nearbyDoor(feet);
    if(i<0)return false;
    auto& d=doors[i];
    if(d.opening&&d.occupied(feet))return false;
    d.opening=!d.opening;
    return true;
}
void World::tickDoors(float dt,vec3 feet){
    for(auto& d:doors){
        // Reopen before the moving edges ever reach a user's shoulders,
        // including a player who runs back into the opening while it closes.
        if(!d.opening&&d.progress>0&&d.occupied(feet))d.opening=true;
        d.progress=glm::clamp(d.progress+std::max(dt,0.f)*(d.opening?1.72f:-1.44f),0.f,1.f);
    }
}
}
