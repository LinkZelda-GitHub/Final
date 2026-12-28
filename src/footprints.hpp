#pragma once
#include "traveler.hpp"
#include <algorithm>

namespace zh {
// One record per actual transfer of weight. Age is measured in animation
// seconds. Nothing here depends on the frame rate or the camera orientation.
class Footprints {
public:
    static constexpr int capacity=12;
    struct Mark {
        vec4 center;   // xyz and current wave radius
        vec4 shape;    // sole direction, ripple energy, signed snow impression
    };
    struct Data {
        vec4 bounds;   // XZ minimum and maximum of all contributing marks
        std::array<Mark,capacity> marks;
    };
    static_assert(sizeof(Data)==(1+2*capacity)*sizeof(vec4));

    void clear(){
        count=0;
        suspended=false;
        lift[0]=lift[1]=0;
    }
    int sample(Data& out,const std::array<Traveler::Boot,2>& boots,float dt,float wet,float snow,
               bool offGround=false,float impact=0.f){
        if(dt<0||dt>.35f||(snow<.015f&&wet<.04f)){
            clear();
            return 0;
        }
        int kept=0;
        for(int i=0;i<count;i++){
            auto s=steps[i];
            s.age+=dt;
            if(wet<.04f||s.age>=.54f)s.ripple=0;
            if(snow<.015f||s.age>=3.1f)s.print=0;
            if(s.ripple>0||s.print>0)steps[kept++]=s;
        }
        count=kept;
        // Air time lets old rings and snow marks fade normally. Don't
        // stamp a hanging boot on the wall. Each sole makes just one new
        // mark after touchdown, scaled by the speed before floor contact.
        if(offGround)lift[0]=lift[1]=0;
        else if(suspended&&impact>0.f)lift[0]=lift[1]=glm::mix(.055f,.18f,impact);
        suspended=offGround;
        for(int i=0;!offGround&&i<2;i++){
            auto& boot=boots[i];
            if(!boot.planted){
                lift[i]=std::max(lift[i],boot.clearance);
                continue;
            }
            if(boot.clearance>.014f||lift[i]<=0)continue;
            float peak=lift[i];
            lift[i]=0;
            // A heel rolling off the stone, a tiny balance correction or
            // standing motionless must not keep emitting wave fronts.
            if(peak<.018f)continue;
            float pressure=.46f+.54f*glm::smoothstep(.022f,.155f,peak);
            float wave=wet>=.04f&&std::abs(boot.center.y-lane)<.06f?pressure:0.f;
            float print=snow>=.015f?pressure:0.f;
            if(!wave&&!print)continue;
            count=std::min(count+1,capacity);
            for(int j=count-1;j>0;j--)steps[j]=steps[j-1];
            steps[0]={boot.center,boot.forward,0,wave,print,i?1.f:-1.f};
        }
        vec2 low(1e6f),high(-1e6f);
        for(int i=0;i<count;i++){
            const auto& s=steps[i];
            float t=s.age;
            float r=.046f+t*(.97f-.62f*t);
            float energy=s.ripple*(1-glm::smoothstep(.056f,.54f,t));
            float print=s.print*(1-glm::smoothstep(1.74f,3.1f,t));
            auto& m=out.marks[i];
            m.center=vec4(s.point,r);
            m.shape=vec4(s.axis,energy,print*s.side);
            vec2 p(s.point.x,s.point.z);
            float range=energy>0?r+.135f:.18f;
            low=glm::min(low,p-range);
            high=glm::max(high,p+range);
        }
        out.bounds=vec4(low,high);
        return count;
    }
private:
    struct Step {
        vec3 point;
        vec2 axis;
        float age,ripple,print,side;
    };
    std::array<Step,capacity> steps;
    float lift[2]{};
    int count=0;
    bool suspended=false;
};
} // namespace zh
