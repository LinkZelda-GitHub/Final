#pragma once
#include "pagoda_layout.hpp"
#include "ridge_layout.hpp"
#include "peak.hpp"
#include <algorithm>

namespace zh {
// These marks are optional. They only remember places reached on foot
// or by paddle in this session, and never trigger movement or a camera cut.
struct Landmark {
    vec3 point;
    const char* title;
    const char* way;
    float radius;
    bool water=false;
};
inline const std::array<Landmark,8> highlights{{
    {{-2.57f,pagoda::north.floor(5),-59.f},"栖霞晚钟","沿西岸北行，经望河台西门，登六层东廊",2.04f},
    {{6.4f,pagoda::south.floor(2),56.46f},"醉月阁","沿东岸南行，绕过戏台，登三层看河湾",2.42f},
    {{ridge::summitX,ridge::top,ridge::summitZ},"观澜亭","从竹里巷的两处山门任选一条路上山",2.8f},
    {{ridge::passX,ridge::bridge,ridge::stream},"听泉桥","在山腰茶径北端转向西，过桥听泉",1.37f},
    {{9.52f,4.56f,-9.87f},"茶香连廊","进兰亭茶或东岸桂花酿，上二楼",1.49f},
    {{-8.70f,4.56f,17.66f},"绣桥连廊","进听雨阁或西岸锦绣坊，上二楼",1.49f},
    {{15.19f,lane,-2.76f},"听风园","沿望月桥向东，穿过月洞门看鱼",2.38f},
    {{0,0,0},"桥下泛舟","在石阶处按 E 乘船，划过望月桥",2.72f,true}
}};
// The two trailhead pins live on the same map but don't change the
// walking and boating journal when the player uses a practice shortcut.
inline constexpr std::array<Landmark,2> peakMarks{{
    {peak::approach,"栖云峰麓","从观澜亭向西到岩壁，抓住后向上攀爬。",1.6f},
    {peak::summit,"栖云峰","逐段攀登，在岩台恢复耐力。到顶后面朝河道起跳。",2.4f}
}};
inline const Landmark& mapSite(size_t i){
    return i<highlights.size()?highlights[i]:peakMarks[i-highlights.size()];
}
struct FieldGuide {
    std::array<bool,highlights.size()> seen{};
    struct Pin {
        vec3 point{};
        const char* title=nullptr;
        bool level=false;
    } pin;
    int newest=-1;
    float discoveredAt=-10.f;
    float lastGlide=0,bestGlide=0;
    void visit(const Camera& c,float time=-10.f){
        if(c.tour||c.fly||c.inspecting||c.traverse.controlling())return;
        if(!c.boat.active()&&c.traverse.landedGlide()){
            lastGlide=c.traverse.glideMeters;
            bestGlide=std::max(bestGlide,lastGlide);
        }
        for(size_t i=0;i<highlights.size();++i){
            auto& mark=highlights[i];
            if(seen[i]||mark.water!=c.boat.active())continue;
            vec3 d=c.feet()-mark.point;
            if(std::abs(d.y)<.72f&&sq(d.x)+sq(d.z)<sq(mark.radius)){
                seen[i]=true;
                newest=int(i);
                discoveredAt=time;
            }
        }
    }
    int count() const{return int(std::count(seen.begin(),seen.end(),true));}
    void set(const Landmark& mark){pin={mark.point,mark.title,!mark.water};}
    void clear(){pin={};}
};
} // namespace zh
