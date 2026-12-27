#pragma once
#include "world.hpp"

namespace zh::pagoda {
// Gate coordinates face the river in both towers. In the stair hall +V
// points back to the town; the first flight rises along -V at U = -.71.
struct Plan {
    float sign;
    vec2 center;
    float base;
    int levels;
    static constexpr float storey=3.54f,span=1.42f,turn=1.40f,well=2.74f;
    static constexpr float gateX=-5.16f;
    float width(int i) const {return 3.28f-.09f*i;}
    float rear(int i) const {return 4.1f-.04f*i;}
    float floor(int i) const {return base+storey*i;}
    vec2 point(float u,float v) const {return center-sign*vec2(u,v);}
    bool northward() const {return sign<0;}
    const char* entry() const {return northward()?"栖霞塔 · 登塔道":"醉月阁 · 登塔道";}
    const char* name(int i) const {
        static constexpr const char* tower[]={"栖霞塔 · 一层","栖霞塔 · 二层","栖霞塔 · 三层",
            "栖霞塔 · 四层","栖霞塔 · 五层","栖霞塔 · 六层"};
        static constexpr const char* loft[]={"醉月阁 · 一层","醉月阁 · 二层","醉月阁 · 三层"};
        return northward()?tower[i]:loft[i];
    }
};
inline const Plan north{-1,{-4.70f,-59.12f},6.24f,6};
inline const Plan south{ 1,{ 6.40f, 58.84f},4.08f,3};
}
