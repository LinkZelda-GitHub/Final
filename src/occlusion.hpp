#pragma once
#include "world.hpp"
#include <algorithm>
#include "reflection_bounds.hpp"

namespace zh {
// CPU coverage test for closed, static architecture. A tile is considered
// occluded only when its four corners are strictly inside a single projected
// face. Holes, open doors and gaps between adjoining walls stay visible.
// Store a conservative *farthest* depth in metres, never a depth sample.
class Occlusion {
    static constexpr int W=64,H=36;
    static constexpr float far=1.e8f;
    struct Quad {
        vec3 center,u,v;
        float bottom;
    };
    std::vector<Quad> walls;
    std::array<float,W*H> depth;
    mat4 matrix{1};
    vec3 forward{};
    bool ready=false;
    static vec2 screen(vec4 q){
        return (.5f*vec2(q)/q.w+.5f)*vec2(W,H);
    }
    void add(const Instance& wall){
        if(wall.hinge.y>0.f)return;
        int mat=int(wall.tint.w+.5f);
        if(mat!=Wood&&mat!=Paving&&mat!=Bricks&&mat!=Rock&&mat!=BlueBrick&&
           mat!=Plaster&&mat!=Tile&&mat!=Trim&&mat!=Lacquer)return;
        // A rectangle through the middle of a box is always behind its
        // near face. Shrinking it slightly avoids coplanar ties at seams.
        glm::mat3 axes(wall.model);
        int cut=0;
        auto span=[&](int i){return glm::dot(axes[i],axes[i]);};
        for(int i=1;i<3;i++)if(span(i)<span(cut))cut=i;
        int a=(cut+1)%3,b=(cut+2)%3;
        if(std::min(span(a),span(b))<.36f||span(a)*span(b)<1.94f)return;
        vec3 u=axes[a]*.499f,v=axes[b]*.499f,c(wall.model[3]);
        walls.push_back({c,u,v,c.y-std::abs(u.y)-std::abs(v.y)});
    }
    void cover(const Quad& wall){
        vec4 c=matrix*vec4(wall.center,1),a=matrix*vec4(wall.u,0),b=matrix*vec4(wall.v,0);
        vec4 r=glm::abs(a)+glm::abs(b);
        if(c.w-r.w<.115f||c.w+r.w>=far||std::abs(c.x)>c.w+r.x+r.w||std::abs(c.y)>c.w+r.y+r.w)return;
        vec2 p[4]={screen(c-a-b),screen(c+a-b),screen(c+a+b),screen(c-a+b)};
        vec2 lo=glm::max(vec2(0),glm::min(glm::min(p[0],p[1]),glm::min(p[2],p[3])));
        vec2 hi=glm::min(vec2(W,H),glm::max(glm::max(p[0],p[1]),glm::max(p[2],p[3])));
        if(hi.x<lo.x+1||hi.y<lo.y+1)return;
        int x0=int(ceilf(lo.x)),x1=int(hi.x);
        int y0=int(ceilf(lo.y)),y1=int(hi.y);
        if(x0>=x1||y0>=y1)return;
        // Orient all four half spaces inwards. Inset by the support of
        // a half-tile square plus a subpixel safety margin.
        vec2 centre=screen(c);
        vec4 dx,dy,bias;
        for(int i=0;i<4;i++){
            vec2 e=p[(i+1)%4]-p[i],n(-e.y,e.x);
            if(glm::dot(n,centre-p[i])<0)n=-n;
            dx[i]=n.x;dy[i]=n.y;
            bias[i]=glm::dot(n,vec2(.5f)-p[i])-.518f*(std::abs(n.x)+std::abs(n.y));
        }
        float back=c.w+r.w+.015f;
        for(int y=y0;y<y1;++y){
            auto score=bias+dy*float(y)+dx*float(x0);
            for(int x=x0;x<x1;++x){
                if(std::min(std::min(score.x,score.y),std::min(score.z,score.w))>0.f)
                    depth[y*W+x]=std::min(depth[y*W+x],back);
                score+=dx;
            }
        }
    }
public:
    explicit Occlusion(const World& world){
        for(auto& kv:world.blocks)for(auto& item:kv.second.items[Box])add(item);
    }
    void project(mat4 vp,float minY){
        if(ready&&vp==matrix&&minY==lastFloor)return;
        ready=true;lastFloor=minY;
        matrix=vp;
        forward=glm::abs(vec3(vp[0].w,vp[1].w,vp[2].w));
        depth.fill(far);
        for(auto& wall:walls)if(wall.bottom>minY)cover(wall);
    }
    // Intersect the same tile footprints with the river plane. Inverse
    // clip-space coordinates are affine over a tile. Bound numerator and
    // denominator separately so even a one-pixel glimpse of a bridge opening
    // retains its mirror, including the normal-map displacement margin.
    ReflectionRegion river(vec3 eye,ReflectionRegion region,vec2 warp) const{
        if(!ready||!region.visible()||std::abs(eye.y)<.18f)return region;
        mat4 inv=glm::inverse(matrix);
        float height=std::abs(eye.y);
        vec2 origin(eye.x,eye.z);
        auto plane=[&](vec4 r){
            float d=std::copysign(1.f,eye.y)*(eye.y*r.w-r.y);
            return vec3(height*(vec2(r.x,r.z)-origin*r.w)+origin*d,d);
        };
        vec3 dx=plane(inv[0])*(2.f/W),dy=plane(inv[1])*(2.f/H);
        vec3 first=plane(inv[3]-inv[0]-inv[1])+.5f*(dx+dy);
        vec3 pad=(glm::abs(dx)+glm::abs(dy))*.506f+vec3(.0002f);
        int x0=W,y0=H,x1=0,y1=0;
        for(int y=0;y<H;y++){
            vec3 xyz=first+float(y)*dy;
            for(int x=0;x<W;++x,xyz+=dx){
                float d=xyz.z+pad.z;
                if(d<=0||height>depth[y*W+x]*d)continue;
                if(std::abs(xyz.x)>pad.x+3.73f*d||std::abs(xyz.y)>pad.y+51.01f*d)continue;
                x0=std::min(x0,x);x1=std::max(x1,x+1);
                y0=std::min(y0,y);y1=std::max(y1,y+1);
            }
        }
        vec2 size(W,H);
        return {glm::max(region.lo,vec2(x0,y0)/size-warp),
                glm::min(region.hi,vec2(x1,y1)/size+warp)};
    }
    bool hidden(vec3 center,vec3 half) const{
        if(!ready)return false;
        vec4 c=matrix*vec4(center,1);
        float r=glm::dot(half,forward),front=c.w-r-.012f;
        if(front<=.08f)return false;
        // Bound the homogeneous numerator and denominator independently.
        // The rectangle may be wider than the object, never narrower.
        vec2 d=glm::abs(vec2(matrix[0]))*half.x+glm::abs(vec2(matrix[1]))*half.y+
               glm::abs(vec2(matrix[2]))*half.z;
        vec2 a=vec2(c)-d,b=vec2(c)+d;
        float k=1.f/front,l=1.f/(c.w+r+.012f);
        vec2 size(W*.5f,H*.5f);
        auto lo=glm::max(vec2(0),size*(1.f+glm::min(a*k,a*l))-.015f);
        auto hi=glm::min(vec2(W-1,H-1),size*(1.f+glm::max(b*k,b*l))+.015f);
        if(hi.x<0||hi.y<0||lo.x>=W||lo.y>=H)return false;
        for(int y=int(lo.y);y<=int(hi.y);y++)
            for(int x=int(lo.x);x<=int(hi.x);x++)if(depth[y*W+x]>=front)return false;
        return true;
    }
private:
    float lastFloor=0;
};
} // namespace zh
