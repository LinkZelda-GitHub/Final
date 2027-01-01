#pragma once
#include "world.hpp"
#include <algorithm>

namespace zh {
// Mesh panels are concatenated in construction order, including coplanar
// inscriptions and trim. Both index streams address the same vertices.
struct PanelRange {
    vec3 center,extent;
    struct Span {int first,count;} full,coarse;
};

// Bound the deformation in animate.glsl at wind = 3 in a full downpour.
// The hinge swings by <= .137 * 5.52 radians. A fringe can also bend
// independently through 1.08 radians along 16.8% of its length.
inline float panelMotion(const Vertex& v){
    int material=int(v.tint.w+.5f);
    float pad=material>=200?.35f:material>=100?.085f:0.f; // Bell swing and boat heave
    material%=100;
    if(v.hook.y==-2.f)pad+=2.72f; // floating lantern carried by the bow
    if(v.hook.y>0.f)
        pad+=glm::distance(v.p,v.hook)*(material==SilkFringe?.96f:.77f);
    if(material==Spring&&v.hook.y<0.f)pad+=.397f; // spray arc, longest lifetime .346 s
    if(material==Foliage)pad+=.88f*(.32f+std::abs(v.uv.y));
    if(material==WaterPlant||material==Petal||material==Grass||
       material==Leaves||material==Blossom||material==Willow)pad+=.57f;
    return pad;
}
struct TownPanels {
    Mesh mesh;
    std::vector<uint32_t> coarse;
    std::vector<PanelRange> ranges;

    explicit TownPanels(const World& world){
        size_t vertices=0,indices=0;
        for(auto& entry:world.blocks){
            vertices+=entry.second.mesh.v.size();
            indices+=entry.second.mesh.idx.size();
        }
        mesh.v.reserve(vertices);mesh.idx.reserve(indices);coarse.reserve(indices);
        for(auto& entry:world.blocks)append(entry.second.mesh);
    }
private:
    void append(const Mesh& m){
        const auto base=uint32_t(mesh.v.size());
        mesh.v.insert(mesh.v.end(),m.v.begin(),m.v.end());
        vec3 lo(1e9f),hi(-1e9f);
        int first=int(mesh.idx.size()),reduced=int(coarse.size());
        for(size_t at=0;at<m.idx.size();at+=3){
            // Small reflections keep five tassel strands. Omit tiny knots
            // but keep cloth awnings, matching the original low-detail mesh.
            const auto& v=m.v[m.idx[at]];
            int material=int(v.tint.w+.5f)%100;
            bool omit=(material==SilkFringe&&v.uv.x>=5.f)||
                      (material==Cloth&&v.hook.y>0.f&&glm::distance(v.p,m.v[m.idx[at+2]].p)<.035f);
            for(int j=0;j<3;j++){
                uint32_t i=m.idx[at+j];
                const auto& p=m.v[i];
                float pad=panelMotion(p);
                lo=glm::min(lo,p.p-pad);hi=glm::max(hi,p.p+pad);
                mesh.idx.push_back(base+i);
                if(!omit)coarse.push_back(base+i);
            }
            // Dense carvings stay together. Break long streets into short
            // runs to cull across the edges of a camera or reflection.
            int end=int(mesh.idx.size()),count=end-first;
            vec3 size=hi-lo;
            if(at+3<m.idx.size()&&count<3*488&&(count<3*128||glm::dot(size,size)<64.f))continue;
            ranges.push_back({.5f*(hi+lo),.5f*size+vec3(.015f),
                              {first,count},{reduced,int(coarse.size())-reduced}});
            first=end;reduced=int(coarse.size());
            lo=vec3(1e9f);hi=vec3(-1e9f);
        }
    }
};
}
