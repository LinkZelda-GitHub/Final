#include "pagoda_layout.hpp"
#include "walk_probe.hpp"

using namespace zh;
namespace {
using namespace test;
struct Journey : WalkProbe {
    const pagoda::Plan& tower;
    Journey(const World& world,const pagoda::Plan& plan,bool third,float fps,float pace)
        :WalkProbe(world,{5.457f*plan.sign,41.50f*plan.sign},third,fps,pace),tower(plan){}
    void step(float u,float v){go(tower.point(u,v));}
    void gallery(int floor){
        float y=tower.floor(floor);
        checkHeight(y);
        require(!std::strcmp(w.place(c.feet()),tower.name(floor)),"wrong gallery label");
        // The rear gallery goes *behind*, not through, the half landing.
        step(2.13f,2.18f);
        step(2.13f,-3.28f);
        step(-2.13f,-3.28f);
        step(-2.13f,2.18f);
        step(-.71f,2.18f);
        checkHeight(y);
        auto impact=[&](vec2 at,vec2 direction,float width){
            checkRail(at,y,direction,width);
        };
        for(float s:{-1.f,1.f})
            impact(tower.point(2.13f*s,0),{-tower.sign*s,0},tower.width(floor)-2.13f);
        impact(tower.point(0,-3.28f),{0,tower.sign},tower.rear(floor)-3.28f);
        if(floor)impact(tower.point(0,2.18f),{0,-tower.sign},tower.width(floor)-2.18f);
    }
    void visit(){
        float gate=5.16f*tower.sign;
        go({5.457f*tower.sign,49.25f*tower.sign});
        checkHeight(3.36f);
        go({gate,49.25f*tower.sign});
        go({gate,tower.point(0,2.18f).y});
        gallery(0);
        for(int i=1;i<tower.levels;i++){
            step(-.71f,-2.18f);
            checkHeight(tower.floor(i)-.5f*tower.storey);
            step(.71f,-2.18f);
            step(.71f,2.18f);
            gallery(i);
        }
        // Leaving flight from above a stack of decks returns to this
        // gallery, not to the street or to a different copy of the shaft.
        auto here=c.eye;
        c.toggleFlight(w);c.toggleFlight(w);
        require(glm::distance(c.eye,here)<.003f,"lost top-floor position on landing");
        c.perspective(w,!c.thirdPerson);
        for(int i=tower.levels-1;i>0;i--){
            step(.71f,2.18f);
            step(.71f,-2.18f);
            step(-.71f,-2.18f);
            step(-.71f,2.18f);
            checkHeight(tower.floor(i-1));
        }
        go({gate,tower.point(0,2.18f).y});
        go({gate,49.25f*tower.sign});
        checkHeight(3.36f);
        // Return along the opposite bank to prove the new doorway does
        // not simply replace the existing cross-river route.
        go({-5.457f*tower.sign,49.25f*tower.sign});
        go({-5.457f*tower.sign,41.50f*tower.sign});
        require(std::abs(c.feet().y-lane)<.002f,"failed to return to the street");
    }
};
}

int main(){
    try{
        World w;w.build();
        for(const auto& plan:{pagoda::north,pagoda::south}){
            int count=0;
            for(float fps:{24.f,60.f,120.f}){
                Journey route(w,plan,fps!=60.f,fps,fps==24.f?4.05f:2.15f);
                route.visit();
                count+=route.samples;
            }
            std::cout<<plan.levels<<" storeys, "<<count<<" steps sampled, galleries and return OK\n";
        }
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
