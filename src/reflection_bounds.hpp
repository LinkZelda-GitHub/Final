#pragma once
#include "world.hpp"
#include <algorithm>

namespace zh {
// UV bounds in the original (uncropped) viewport. A plane and its image
// under reflection have exactly the same clip coordinates on the plane.
struct ReflectionRegion {
    vec2 lo{0},hi{1};
    bool visible()const{return hi.x>lo.x&&hi.y>lo.y;}
    static ReflectionRegion project(const mat4& vp,vec3 center,vec2 size,vec2 margin){
        // Clip in homogeneous space first. Projecting the corners directly
        // misses most of the river whenever the eye straddles its near edge.
        std::array<vec4,16> a{},b{};
        int n=0;
        for(vec2 sign:{vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,1)}){
            vec2 p=sign*size;
            a[n++]=vp*vec4(center+vec3(p.x,0,p.y),1);
        }
        for(int plane=0;plane<6;plane++){
            int axis=plane/2;
            auto side=[=](vec4 q){return q.w+(plane%2?q[axis]:-q[axis]);};
            int count=0;
            vec4 prev=a[n-1];
            float d=side(prev);
            for(int i=0;i<n;i++){
                vec4 next=a[i];
                float e=side(next);
                if((d<0)!=(e<0))b[count++]=glm::mix(prev,next,d/(d-e));
                if(e>=0)b[count++]=next;
                d=e;prev=next;
            }
            if(!count)return {vec2(1),vec2(0)};
            n=count;a.swap(b);
        }
        vec2 lo(1),hi(0);
        for(int i=0;i<n;i++){
            vec2 uv=vec2(a[i])*(.5f/a[i].w)+.5f;
            lo=glm::min(lo,uv);hi=glm::max(hi,uv);
        }
        return {glm::max(vec2(0),lo-margin),glm::min(vec2(1),hi+margin)};
    }
    // Two extra texels for bilinear filtering and helper invocations.
    glm::ivec4 pixels(int w,int h)const{
        glm::ivec2 extent(w,h);
        auto a=glm::max(glm::ivec2(0),glm::ivec2(glm::floor(lo*vec2(extent)))-2);
        auto b=glm::min(extent,glm::ivec2(glm::ceil(hi*vec2(extent)))+2);
        return {a,b-a};
    }
};
}
