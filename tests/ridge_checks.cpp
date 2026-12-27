#include "ridge_layout.hpp"
#include "walk_probe.hpp"

using namespace zh;
namespace {
using namespace test;
using namespace ridge;
struct Journey : WalkProbe {
    Journey(const World& world,bool third,float fps,float pace)
        :WalkProbe(world,{alleyX,north.gate},third,fps,pace){}
    void stopAtRail(vec2 direction,float limit){
        checkRail(xz(c.eye),c.feet().y,direction,limit);
    }
    // The covered tea walk and the summit share X/Z. Check both the
    // direction of approach and a return from free flight on each level.
    void leaveAndReturn(float height,const char* name){
        checkHeight(height);
        vec3 here=c.eye;
        c.toggleFlight(w);c.toggleFlight(w);
        require(glm::distance(c.eye,here)<.003f,"wrong level on landing");
        require(!std::strcmp(w.place(c.feet()),name),"wrong place");
        c.perspective(w,!c.thirdPerson);
    }
    void hike(Approach from,Approach to){
        auto a=ascent(from),b=ascent(to);
        go(a[0]);checkHeight(lane);
        go(a[1]);checkHeight(first);
        go(a[2]);checkHeight(tea);
        go(a[3]);checkHeight(bridge);
        if(from.dir>0){
            go({passX,stream});leaveAndReturn(bridge,"听泉桥");
            stopAtRail({-1,0},passX-brow);
        }
        go(a[4]);checkHeight(top);
        go(a[5]);
        go({valleyX,summitZ});leaveAndReturn(top,"观澜亭");
        stopAtRail({1,0},outside-valleyX);
        go({-26.78f,summitZ-1.45f});go({-26.78f,summitZ+1.45f});
        go(b[5]);go(b[4]);
        go(b[3]);checkHeight(bridge);
        go(b[2]);checkHeight(tea);
        go(b[1]);checkHeight(first);
        go(b[0]);checkHeight(lane);
        // Climb back to the lower fork, then follow the other contour.
        go(b[1]);go(b[2]);
        auto spring=[&]{
            go({valleyX,stream});leaveAndReturn(tea,"听泉桥");
            stopAtRail({1,0},outside-valleyX);
        };
        auto rack=[&]{
            go({valleyX,-4.14f});go({-29.f,-4.14f});checkHeight(tea);
            stopAtRail({-1,0},1.19f);
            go({valleyX,-4.14f});
        };
        if(to.dir>0)spring();else rack();
        go({valleyX,summitZ});leaveAndReturn(tea,"西山茶径");
        if(to.dir>0)rack();else spring();
        go(a[2]);go(a[1]);go(a[0]);
        checkHeight(lane);
    }
};
}

int main(){
    try{
        World world;world.build();
        int count=0;
        for(float fps:{24.f,60.f,120.f}){
            Journey walk(world,fps!=60.f,fps,fps==24.f?4.05f:2.15f);
            walk.hike(ridge::north,ridge::south);
            walk.hike(ridge::south,ridge::north);
            count+=walk.samples;
        }
        std::cout<<"West ridge, "<<count<<" walk and camera samples, both circuits OK\n";
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
