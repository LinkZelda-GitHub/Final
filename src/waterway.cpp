#include "waterway.hpp"
#include "canoe.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
// The visible steps stop just above the waterline. The lower course is
// under water at its leading edge. Use the centre of each tread for the
// camera ramp, so the gradient is continuous into the original stairs.
float landingDistance(vec2 p){
    float dz=100.f;
    for(auto& pier:piers)
        if(pier.side*p.x>0)dz=std::min(dz,std::abs(pier.z-p.y));
    return dz;
}
}
bool atWaterStair(vec2 p,float margin){
    return std::abs(p.x)>=2.19f-margin&&landingDistance(p)<=1.415f+margin;
}
float dockFloor(vec2 p){
    float x=std::abs(p.x);
    if(x<2.10f||landingDistance(p)>1.415f)return -1000.f;
    if(x<2.26f)return glm::mix(0.f,.17f,(x-2.10f)/.16f);
    if(x<2.44f)return glm::mix(.17f,.34f,(x-2.26f)/.18f);
    return glm::clamp(.34f+.5f*(x-2.44f),.34f,lane);
}
float waterSurface(vec2 p){
    return inRiver(p)?0.f:inPond(p)?pondLevel:-1000.f;
}
float waterBed(vec2 p){
    if(inPond(p))return lane+.016f;
    if(!inRiver(p))return -1000.f;
    // A winding deep channel and two shelves. The steps have a broader
    // gravel fan. Different banks need not have the same depth at a bend.
    float x=std::abs(p.x);
    float bend=std::sin(p.y*.349f+.43f),sway=std::sin(p.y*.79f-p.x*.22f);
    float cross=x+std::copysign(.185f,p.x)*bend+.088f*sway;
    float shelf=glm::smoothstep(1.35f,3.38f,cross);
    float h=glm::mix(-2.29f+.16f*sway,-.322f+.054f*bend,shelf);
    float z=landingDistance(p);
    if(z<3.22f){
        // The entire ramp is shoulder-wide. Smooth the two ends but keep
        // the middle nearly linear so there is no sudden underwater step.
        float u=glm::clamp((x-.075f)/2.025f,0.f,1.f);
        float gravel=-2.25f*(1.f-glm::mix(u,glm::smoothstep(0.f,1.f,u),.38f));
        float fan=(1.f-glm::smoothstep(1.42f,3.22f,z))*glm::smoothstep(0.f,.49f,x);
        h=glm::mix(h,gravel,fan);
    }
    return h;
}
float canoeTop(const Canoe& boat,vec2 p,float radius,vec2* separation){
    constexpr float stem=1.308f;
    vec2 d=p-boat.center;
    if(glm::dot(d,d)>sq(1.47f+radius))return -1000.f;
    vec2 f=boat.forward(),side(-f.y,f.x);
    float sx=glm::dot(d,side),sz=glm::dot(d,f);
    float x=std::abs(sx),z=std::abs(sz);
    if(z>stem+radius||x>.427f+radius)return -1000.f;
    // Same curve as the rendered ribs plus the narrow trim. Offsetting
    // BOTH axes by the capsule radius creates square corners that can
    // close the real passage between the bow and a landing. Find the
    // nearest point on the curved side for hands, walking and swimming.
    auto width=[](float t){return .427f-.174f*sq(t)-.168f*sq(sq(t));};
    float t=std::min(1.f,z/stem);
    if(x>width(t)){
        if(radius<=0)return -1000.f;
        float lo=std::max(0.f,(z-radius)/stem);
        if(x>width(lo)+radius)return -1000.f;
        // Squared distance is convex on this quadrant. Bisect its
        // derivative, including the flat end at the tip of the hull.
        for(int i=0;i<12;i++){
            float m=.5f*(lo+t);
            float gradient=stem*(stem*m-z)+m*(.348f+.672f*m*m)*std::max(0.f,x-width(m));
            if(gradient<0)lo=m;else t=m;
        }
    }
    vec2 gap{std::max(0.f,x-width(t)),std::max(0.f,z-stem*t)};
    if(glm::dot(gap,gap)>sq(radius)+1.e-12f)return -1000.f;
    if(separation)*separation=side*copysignf(gap.x,sx)+f*copysignf(gap.y,sz);
    return .271f+.179f*sq(sq(t));
}
float underpass(vec2 p){
    float x=std::abs(p.x);
    for(float z:bridges)if(std::abs(p.y-z)<bridgeWidth(z)+.12f){
        if(z==0)return -.434f+2.66f*std::sqrt(std::max(0.f,1-sq(x/3.77f)));
        return bridgeHeight(x,z)-.244f;
    }
    if(std::abs(p.y)>=48.30f)
        return 2.08f*std::sqrt(std::max(0.f,1-sq(x/2.68f)))-.05f;
    return 1000.f;
}
bool waterClear(const World& w,const Canoe& boat,vec2 p,float radius,float feet){
    bool garden=inPond(p);
    if(garden){
        vec2 d=glm::abs(p-pondCenter);
        if(d.x+radius>=1.465f||d.y+radius>=2.422f)return false;
    }else{
        if(!inRiver(p)||std::abs(p.x)+radius>=bank-.0315f||std::abs(p.y)+radius>=riverEnd)return false;
        if(canoeTop(boat,p,radius)>-1.f)return false;
    }
    float floor=std::max(waterBed(p),-floatDepth);
    // During splashdown the body can still be considerably higher than
    // its eventual wading / floating height. A stroke may enter an arch
    // only after the crown of the head has cleared the stone.
    float head=std::max(floor,feet)+walkHeight-.035f;
    if(!garden){
        vec2 side{p.x+std::copysign(radius,p.x),p.y};
        if(underpass(side)<head)return false;
        // Broad stairs are wadeable only across the low edge. The sides
        // are vertical masonry. This also stops a swimmer cutting through
        // the corner of a riser or surfacing inside the landing.
        if(std::abs(p.x)>2.19f-radius&&landingDistance(p)>1.415f&&
           atWaterStair(p,radius))return false;
    }
    auto blocked=[&](const Barrier& b){
        return b.bottom<head&&b.top>floor+.085f&&b.area.contains(p,radius);
    };
    for(const auto& b:w.nearFaces(p))if(blocked(b))return false;
    for(const auto& b:w.nearBarriers(p))if(blocked(b))return false;
    return true;
}

void buildWaterway(World& w){
    // The two long quay walls are split at the seven real stairways.
    // Keep the lip at its rendered X so the contact point is identical
    // whether approached from above, from a wall grip or from the water.
    for(float side:{-1.f,1.f}){
        float begin=-48.4f;
        auto wall=[&](float end){
            w.faceBarrier({side*(bank+.112f),-.33f,(begin+end)*.5f},
                          {.287f,2.66f,end-begin});
        };
        for(const auto& pier:piers)if(pier.side==side){
            wall(pier.z-1.415f);
            begin=pier.z+1.415f;
            vec3 p{side*2.26f,.025f,pier.z};
            w.box(p,{.14f,.29f,2.83f},rgb(0x868881),Rock);
            w.box(p+up(.118f)-dx(side*.071f),{.014f,.034f,2.812f},rgb(0xa2a697),Rock);
            for(float k:{-1.f,1.f}){
                vec3 post{side*2.41f,.25f,pier.z+1.52f*k};
                w.faceBarrier(post,{.276f,1.06f,.276f});
                // The end face of each tread is solid. A fall beside the
                // stairs should slide down the stone, not enter it sideways.
                for(int i=0;i<7;i++){
                    float top=i==6?.17f:.89f-.11f*i;
                    float x=i==6?2.26f:bank-.11f-.22f*i;
                    w.faceBarrier({side*x,(top-.125f)*.5f,pier.z+1.408f*k},
                                  {i==6?.14f:.22f,top+.125f,.014f});
                }
            }
        }
        wall(48.4f);
        // Wall behind the arched recess and the square sides of its mouth.
        w.faceBarrier({0,.91f,side*50.54f},{5.55f,2.34f,.25f});
        for(float k:{-1.f,1.f})
            w.faceBarrier({5.39f*k,1.39f,side*49.4f},{5.44f,3.58f,2.f});
    }
}
} // namespace zh
