#include "occlusion.hpp"
#include <iostream>
#include <stdexcept>

using namespace zh;
namespace {
void require(bool value,const char* reason){
    if(!value)throw std::runtime_error(reason);
}
mat4 lens(vec3 eye,vec3 aim,float fov=60.f,float aspect=1.6f){
    return glm::perspective(glm::radians(fov),aspect,.075f,160.f)*glm::lookAt(eye,aim,up(1));
}
void wallChecks(){
    World w;
    w.box({0,2,-3},{6,4,.22f},vec3(1),Plaster);
    Occlusion oc(w);
    const vec3 eye{0,2,0},behind{0,2,-5};
    auto vp=lens(eye,behind);
    auto hidden=[&]{return oc.hidden(behind,vec3(.15f));};
    require(!hidden(),"uninitialized cover");
    oc.project(vp,-100.f);
    require(hidden(),"missed solid wall");
    require(!oc.hidden({0,2,-3},vec3(.25f)),"occluder hid itself");
    require(!oc.hidden(eye,vec3(1.7f)),"clipped box behind camera");
    oc.project(vp,.1f);
    require(!hidden(),"used a wall cut by the mirror plane");
    oc.project(lens(eye,{0,2,1}),-100.f);
    require(!hidden(),"camera turned, cover did not");

    World gate;
    for(float s:{-1.f,1.f})gate.box({s*1.43f,2,-3},{2.75f,4,.15f},vec3(1),Wood);
    gate.box({0,2,-2.2f},{4,4,.15f},vec3(1),Window);
    gate.hook={0,3,-2.4f};
    gate.box({0,2,-2.4f},{4,4,.15f},vec3(1),Wood);
    Occlusion gap(gate);
    gap.project(vp,-100.f);
    require(!gap.hidden(behind,vec3(.03f)),"closed a narrow gap or used a window or swinging prop");
    require(gap.hidden({1.64f,2,-5},vec3(.05f)),"missed the second jamb");
}
void riverChecks(){
    // Use a pair of known, zero-thickness occluders and an independent
    // ray/plane test. Move past and behind the gap and vary lens offsets.
    World w;
    for(float s:{-1.f,1.f})w.box({s*2.34f,1.55f,6},{4,3.f,.16f},vec3(1),Wood);
    Occlusion oc(w);
    constexpr vec2 warp(.145f,.213f);
    int visible=0,covered=0,trimmed=0;
    for(int i=0;i<180;i++){
        float t=2.f*PI*i/180.f;
        vec3 eye{6.41f*sinf(2*t),.55f+6.91f*sq(cosf(t)),6.f+7.f*cosf(3*t)};
        auto vp=lens(eye,{1.34f*cosf(t),0,4.f+1.5f*sinf(3*t)},57.f+18.f*sinf(t),1.63f+.5f*cosf(t));
        // Apply an off-axis projection without changing the nodal point.
        for(int j=0;j<4;j++)vp[j][1]+=.024f*sinf(2*t)*vp[j][3];
        auto region=ReflectionRegion::project(vp,vec3(0),{3.72f,51.f},warp);
        oc.project(vp,-100.f);
        auto water=oc.river(eye,region,warp);
        if(water.lo!=region.lo||water.hi!=region.hi)trimmed++;
        for(int iz=-25;iz<=33;iz++)for(int ix=-12;ix<=12;ix++){
            vec3 pt{.31f*ix,0,.43f*iz};
            vec4 clip=vp*vec4(pt,1);
            if(clip.w<.08f||glm::any(glm::greaterThan(glm::abs(vec3(clip)),vec3(clip.w))))continue;
            vec2 uv=vec2(clip)*(.5f/clip.w)+.5f;
            float u=std::abs(eye.z-pt.z)<.00001f?-1.f:(6.f-eye.z)/(pt.z-eye.z);
            vec3 cross=glm::mix(eye,pt,u);
            if(u>0&&u<1&&std::abs(cross.y-1.55f)<1.5f&&std::abs(std::abs(cross.x)-2.34f)<2){
                if(oc.hidden(pt,vec3(.02f)))covered++;
                continue;
            }
            visible++;
            require(!oc.hidden(pt,vec3(.02f)),"visible object rejected");
            vec2 lo=glm::max(vec2(0),uv-warp),hi=glm::min(vec2(1),uv+warp);
            require(water.visible()&&glm::all(glm::lessThanEqual(water.lo,lo+.0002f))&&
                    glm::all(glm::greaterThanEqual(water.hi,hi-.0002f)),"lost a visible water sample");
        }
    }
    require(visible>10000&&covered>1000&&trimmed>0,"insufficient visibility coverage");
    std::cout<<visible<<" visible samples, "<<covered<<" covered, "<<trimmed<<" mirrors cropped\n";
}
}
int main(){
    try{wallChecks();riverChecks();}
    catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
