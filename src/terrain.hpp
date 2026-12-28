#pragma once
#include "world.hpp"
#include <algorithm>
#include <cmath>

namespace zh::land {
// Record the projected triangles as they are drawn. In particular, a
// bilinear height or a second sample of the landscape's noise function
// would put the soles well below the diagonal on a steep switchback.
inline void store(std::vector<RoofFacet>& list,vec3 a,vec3 b,vec3 c){
    vec2 u{b.x-a.x,b.z-a.z},v{c.x-a.x,c.z-a.z};
    float det=u.x*v.y-u.y*v.x;
    if(std::abs(det)>.000001f)
        list.push_back({{a.x,a.z},u,v,{a.y,b.y-a.y,c.y-a.y},1.f/det});
}
// Track the actual water triangles over each rock shelf. A vertical
// curtain or its spray does not provide a floor or hold the player up.
inline void spring(World& w,Mesh& mesh,Vertex a,Vertex b,Vertex c,Vertex d,bool pool){
    mesh.quad(a,b,c,d);
    if(!pool)return;
    store(w.springs,a.p,b.p,c.p);
    store(w.springs,a.p,c.p,d.p);
}
inline void face(World& w,vec3 a,vec3 b,vec3 c){
    // The longest follow arm can reach beyond the gameplay boundary.
    constexpr float fringe=7.5f;
    if(std::min({a.x,b.x,c.x})>sceneMax.x+fringe||std::max({a.x,b.x,c.x})<sceneMin.x-fringe||
       std::min({a.z,b.z,c.z})>sceneMax.y+fringe||std::max({a.z,b.z,c.z})<sceneMin.y-fringe)return;
    store(w.terrain,a,b,c);
}
inline void quad(World& w,vec3 a,vec3 b,vec3 c,vec3 d){
    face(w,a,b,c);
    face(w,a,c,d);
}
inline void patch(World& w,const Vertex& a,const Vertex& b,const Vertex& c,const Vertex& d){
    w.block((a.p+c.p)*.5f).mesh.quad(a,b,c,d);
    quad(w,a.p,b.p,c.p,d.p);
}
inline void plane(World& w,vec3 top,float width,float depth){
    vec3 x=dx(.5f*width),z=dz(.5f*depth);
    quad(w,top-x-z,top-x+z,top+x+z,top+x-z);
}
inline void box(World& w,vec3 centre,vec3 size,vec3 colour,Surface material){
    w.box(centre,size,colour,material);
    plane(w,centre+up(.5f*size.y),size.x,size.z);
}
// Knee braces lie in a vertical plane of their local frame. Give the
// inclined timber a sequence of narrow contacts so the open triangle
// below it remains passable. A single box would close the channel.
inline void brace(World& w,vec3 a,vec3 b,float r,vec3 colour){
    w.beam(a,b,r,colour,Wood,true);
    vec3 d=glm::abs(b-a);
    int pieces=std::max(1,int(std::ceil(std::max({d.x,d.y,d.z})/.105f)));
    vec3 axis=glm::normalize(d);
    vec3 size=d/float(pieces)+2.f*r*glm::sqrt(glm::max(vec3(0),vec3(1)-axis*axis));
    for(int i=0;i<pieces;i++)w.faceBarrier(glm::mix(a,b,(i+.5f)/pieces),size);
}
// A suspended street lamp leaves the passage below it open. Use the
// paper shade's extents, excluding the free-swinging tassels and cord.
inline vec2 shadeRadii(bool yellow,int print){
    vec2 r=yellow?vec2(.202f,.347f):vec2(.273f,.304f);
    if(print==RiverWaves)r*=vec2(1.054f,.918f);
    if(print>=16&&!yellow)r*=vec2(.944f,1.063f);
    return r;
}
inline void hangingLamp(World& w,vec3 hook,float scale,bool yellow=false,int print=FortuneMark){
    w.lantern(hook,scale,yellow,print);
    vec2 r=shadeRadii(yellow,print)*scale;
    w.faceBarrier(hook-up(.55f*scale),2.f*vec3(r.x,r.y,r.x));
}
// Match the taper of the trunk in its own frame. Tree roots may be a
// dozen metres above the street and the upper shaft can lean over a path.
inline void trunk(World& w,vec3 a,vec3 b,float ra,float rb){
    auto root=w.pos(a);
    if(!sceneInside({root.x,root.z}))return;
    float lean=glm::length(vec2(b.x-a.x,b.z-a.z));
    int count=glm::clamp(int(ceilf(lean/(ra+rb))),1,5);
    for(int i=0;i<count;i++){
        float k=i/float(count),t=(i+1)/float(count);
        vec3 p=glm::mix(a,b,k),q=glm::mix(a,b,t);
        float r=glm::mix(ra,rb,k);
        w.barrier((p+q)*.5f,glm::abs(q-p)+vec3(2*r,0,2*r));
    }
}
// Support contacts use the instanced mesh, including frame rotations.
template<class Emit>
inline void shell(const World& w,Shape kind,mat4 transform,Emit emit){
    transform=w.frame*transform;
    const auto& mesh=w.shapes[kind];
    auto point=[&](size_t i){
        vec3 p=mesh.v[mesh.idx[i]].p;
        // Rendering leaves a submillimetre UV seam at each pole.
        if(sq(p.x)+sq(p.z)<.0000001f)p.x=p.z=0;
        return vec3(transform*vec4(p,1));
    };
    for(size_t i=0;i<mesh.idx.size();i+=3)
        emit(point(i),point(i+1),point(i+2));
}
inline void crown(World& w,vec3 centre,vec3 extent,vec3 colour,Surface material,float angle=0){
    mat4 transform=glm::scale(translate(centre)*turn(angle),extent);
    w.add(Crown,transform,colour,material);
    shell(w,Crown,transform,[&](vec3 a,vec3 b,vec3 c){
        face(w,a,b,c);
        // The gate stones straddle the quay. Over the water their upper
        // skin is an independent landing, not part of the river bed.
        if(std::min({std::abs(a.x),std::abs(b.x),std::abs(c.x)})<bank&&
           glm::cross(b-a,c-a).y>.00001f)w.roofQuad(a,b,c,c);
    });
}
inline void finial(World& w,vec3 centre,float radius,float halfHeight,vec3 colour){
    mat4 transform=glm::scale(translate(centre),vec3(radius,halfHeight,radius));
    w.add(Ball,transform,colour,Gold);
    // Block the solid central section, leaving the entire rounded upper
    // shell available as a foothold on the stepped spire.
    w.faceBarrier(centre,{1.28f*radius,.5f*halfHeight,1.28f*radius});
    shell(w,Ball,transform,[&](vec3 a,vec3 b,vec3 c){
        if(glm::cross(b-a,c-a).y>.00001f)w.roofQuad(a,b,c,c);
    });
}
} // namespace zh::land
