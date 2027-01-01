#include "traveler.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace zh;
using Pose=Traveler::Palette;
void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
vec3 point(const Pose& p,int joint,vec3 local){
    return vec3(p.joints[joint]*vec4(local,1));
}
float change(const Pose& a,const Pose& b){
    float worst=0;
    for(size_t j=0;j<a.joints.size();j++){
        auto r=glm::mat3(b.joints[j])/travelerScale;
        check(std::abs(glm::determinant(r)-1)<.001f,"deformed joint");
        auto difference=glm::transpose(glm::mat3(a.joints[j])/travelerScale)*r;
        float cosine=(difference[0][0]+difference[1][1]+difference[2][2]-1)*.5f;
        worst=std::max(worst,glm::degrees(acosf(glm::clamp(cosine,-1.f,1.f))));
    }
    return worst;
}
void wall(Traveler& actor){
    // One full stride along an oblique wall. The nearest boot and the
    // opposite hand stay planted even while their partners change holds.
    auto skin=actor.skinVertices();
    Camera c;
    c.bodyYaw=c.yaw=113;
    c.thirdPerson=true;
    const vec3 wall=-c.forward();
    auto& t=c.traverse;
    t.phase=Traverse::Climb;
    t.normal=wall;
    t.grip={8,7,10};
    t.velocity=up(1.552f);
    std::array<float,2> lifted{},reached{};
    Pose previous{};
    for(int i=0;i<=64;i++){
        t.cycle=i/64.f;
        t.reach=3.7f-.776f*t.cycle;
        c.eye=t.grip+wall*.30f+up(eyeHeight-t.reach);
        actor.traversal(c,i?1/128.f:0);
        auto p=actor.palette();
        if(i)check(change(previous,p)<15.f,"wall stride flipped");
        previous=p;
        const auto& mesh=actor.mesh();
        float boot[2]={10,10},hand[2]={10,10};
        for(size_t k=0;k<mesh.v.size();k++){
            float gap=glm::dot(mesh.v[k].p-t.grip,wall);
            check(gap>-.009f,"wall penetration");
            auto w=skin[k].weights;
            int j=int(w.z>.5f?w.y:w.x);
            if(j==7||j==8)boot[j-7]=std::min(boot[j-7],gap);
            if(j==13||j==14)hand[j-13]=std::min(hand[j-13],gap);
        }
        check(std::min(std::max(boot[0],hand[1]),std::max(boot[1],hand[0]))<.022f,
              "lost diagonal grip");
        for(int k=0;k<2;k++){
            lifted[k]=std::max(lifted[k],boot[k]);
            reached[k]=std::max(reached[k],hand[k]);
        }
    }
    for(int i=0;i<2;i++)check(lifted[i]>.067f&&reached[i]>.066f,"limb sliding on wall");

    // A sidestep uses the same supporting diagonal. Track the sockets in
    // world coordinates while the torso moves along the wall.
    vec3 right=glm::cross(up(1),wall),edge=t.grip;
    t.velocity=right*1.552f;
    for(int i=0;i<=22;i++){
        t.cycle=.106f+i/64.f;
        t.grip=edge+right*(.776f*t.cycle);
        c.eye=t.grip+wall*.30f+up(eyeHeight-t.reach);
        actor.traversal(c,i?1/128.f:0);
        auto p=actor.palette();
        if(!i)previous=p;
        for(int joint:{8,13}){
            vec3 q=joint==8?vec3(.091f,.078f,0):vec3(-.137f,.751f,-.005f);
            check(glm::distance(point(previous,joint,q),point(p,joint,q))<.011f,
                  "loaded limb slid during sidestep");
        }
    }
}
// Turn a full grip into a sideways reach, descend, then retrace the
// last reach. A changing input must not drag both diagonals at once.
void changeHolds(Traveler& actor){
    for(int hz:{24,60,144}){
        Camera c;
        c.thirdPerson=true;
        c.yaw=c.bodyYaw=0;
        auto& t=c.traverse;
        t.phase=Traverse::Climb;
        t.normal={0,0,1};
        t.grip={0,11,0};
        t.reach=9;
        t.velocity=up(1.52f);
        c.eye=t.grip+t.normal*.30f+up(eyeHeight-t.reach);
        actor.traversal(c,0);
        auto previous=actor.palette();
        int drifting=0;
        float dt=1.f/hz;
        for(int frame=0;frame<4*hz;frame++){
            float time=frame*dt;
            t.velocity=time<.79f?up(1.52f):time<1.9f?dx(1.52f):
                       time<2.6f?up(-1.52f):time<3.f?up(1.52f):vec3(0);
            t.cycle+=dt*glm::length(t.velocity)/.776f;
            t.grip.x+=dt*t.velocity.x;
            t.reach-=dt*t.velocity.y;
            c.eye=t.grip+t.normal*.30f+up(eyeHeight-t.reach);
            actor.traversal(c,dt);
            auto pose=actor.palette();
            if(frame%(hz/5)==0){
                // Changing the view does not advance the climbing clock.
                c.thirdPerson=false;
                actor.traversal(c,0);
                c.thirdPerson=true;
                auto view=actor.palette();
                for(size_t i=0;i<pose.joints.size();i++)
                    check(view.joints[i]==pose.joints[i],"camera switch moved a climbing joint");
            }
            float load[2]{};
            for(int i=0;i<2;i++){
                float s=i?1.f:-1.f;
                vec3 shoe(.091f*s,0,-.123f),hand(.137f*s,.751f,-.005f);
                auto speed=[&](int j,vec3 p){
                    return glm::distance(point(pose,j,p),point(previous,j,p))*hz;
                };
                load[i]=std::max(load[i],speed(7+i,shoe));
                load[1-i]=std::max(load[1-i],speed(13+i,hand));
                if(time>3.90f){
                    check(point(pose,7+i,shoe).z<.103f&&point(pose,13+i,hand).z<.036f,
                          "limb stayed lifted when resting on wall");
                }
            }
            float slip=std::min(load[0],load[1]);
            check(slip<1.83f&&std::max(load[0],load[1])<7.28f,
                  "sudden hand or foot transfer on reversal");
            if(slip>.03f)++drifting;
            previous=pose;
        }
        check(drifting<.51f*hz,"both diagonals slid while changing holds");
    }
}
void turnToWall(Traveler& actor){
    World w;
    vec3 base(8,lane,10);
    w.barrier(base+vec3(0,.61f,-.2f),{5,1.22f,.4f});
    actor.setWorld(&w);
    for(float yaw:{74.f,180.f}){
        Camera c;
        c.thirdPerson=true;
        auto& t=c.traverse;
        t.phase=Traverse::Climb;
        t.normal={0,0,1};
        t.start=base+vec3(0,0,.221f);
        t.grip=base+up(1.22f);
        t.reach=1.22f;
        actor.reset(t.start,yaw);
        Pose prev=actor.palette();
        for(int i=1;i<=32;i++){
            t.age=i*.01f;
            float gap=glm::mix(.221f,.3f,glm::smoothstep(0.f,.165f,t.age));
            c.eye=base+vec3(0,eyeHeight,gap);
            actor.traversal(c,.01f);
            auto p=actor.palette();
            check(change(prev,p)<31.f,"knee flipped on approach");
            for(const auto& v:actor.mesh().v){
                vec3 d=v.p-t.grip;
                check(std::max(d.y,d.z)>-.012f,"body crossed wall during turn");
            }
            prev=p;
        }
    }
    actor.setWorld(nullptr);
}
void mantle(Traveler& actor,float height,float inset,float cycle){
    Camera c;
    c.thirdPerson=true;
    auto& t=c.traverse;
    t.phase=Traverse::Mantle;
    t.normal={0,0,1};
    t.grip={8,6,10};
    t.ledge=t.grip.y;
    t.start=t.grip+vec3(0,-height,.3f);
    t.end=t.grip-vec3(0,0,inset);
    t.reach=height;
    t.cycle=cycle;
    World w;
    w.barrier({8,3.5f,10-inset},{3,5,2*inset});
    actor.setWorld(&w);
    Pose prev{};
    for(int i=0;i<=56;i++){
        float u=t.progress=i/56.f;
        auto feet=glm::mix(t.start,t.end,glm::smoothstep(.34f,.993f,u));
        feet.y=glm::mix(t.start.y,t.end.y,glm::smoothstep(0.f,.706f,u))+.128f*sinf(PI*u);
        c.eye=feet+up(eyeHeight);
        actor.traversal(c,i?.013f:0);
        auto p=actor.palette();
        if(i)check(change(prev,p)<31.f,"knee or wrist flipped over the edge");
        prev=p;
        float bottom=100;
        for(auto& v:actor.mesh().v){
            vec3 d=v.p-t.grip;
            check(std::max(d.y,d.z)>-.012f,"intersected ledge during vault");
            bottom=std::min(bottom,d.y);
        }
        if(i==56)check(bottom>-.003f&&bottom<.012f,"unstable landing on ledge");
    }
    actor.update(t.end,0,.01f);
    auto landed=actor.palette();
    for(int i=0;i<2;i++){
        vec3 ankle(i?.091f:-.091f,.078f,0);
        check(glm::distance(point(landed,7+i,ankle),point(prev,7+i,ankle))<.032f,
              "foothold moved on transition to walking");
    }
    actor.setWorld(nullptr);
}
void kickAndLand(Traveler& actor){
    Camera c;
    c.thirdPerson=true;
    auto& t=c.traverse;
    t.phase=Traverse::Climb;
    t.normal={0,0,1};
    t.reach=1.26f;
    t.grip={7,lane+4,18};
    c.eye=t.grip+t.normal*.30f+up(eyeHeight-t.reach);
    actor.traversal(c,0);
    auto prev=actor.palette();
    t.phase=Traverse::Air;
    c.bodyYaw=180;
    for(int i=1;i<=90;i++){
        t.velocity={0,4.58f-.146f*i,3.35f};
        c.eye+=t.velocity*.01f;
        t.altitude=c.feet().y-lane;
        actor.traversal(c,.01f);
        auto p=actor.palette();
        check(change(prev,p)<27.f,"snap on reverse wall jump");
        prev=p;
    }
    check(prev.joints[0][2].z<-.8f,"wall jump did not turn away");
    auto pos=c.feet();
    pos.y=lane;
    float low=100,rest=0;
    for(int i=0;i<50;i++){
        actor.update(pos,c.bodyYaw,.01f);
        rest=point(actor.palette(),0,{0,.956f,0}).y;
        low=std::min(low,rest);
    }
    check(rest-low>.048f&&rest-low<.17f,"landing failed to take the weight");
}
void sail(Traveler& actor){
    Camera c;
    c.thirdPerson=true;
    c.eye={5,9,8};
    auto& t=c.traverse;
    t.phase=Traverse::Glide;
    t.velocity={0,-3,-7};
    t.altitude=7;
    actor.setWind({1.4f,-.68f});
    std::vector<uint32_t> topology;
    Pose prev{};
    for(int i=1;i<=30;i++){
        c.thirdPerson=i<24;
        t.wing=std::min(1.f,i/22.f);
        t.bank=glm::clamp((i-26)*.25f,-1.f,1.f);
        actor.traversal(c,i==1?0:.012f);
        const Mesh& m=actor.wing();
        check(!m.v.empty()&&!m.idx.empty()&&m.idx.size()%3==0,"missing glider");
        if(i==1)topology=m.idx;
        check(topology==m.idx&&*std::max_element(m.idx.begin(),m.idx.end())<m.v.size(),
              "history buffer topology changed during deployment");
        const auto p=actor.palette();
        if(i>1)check(change(prev,p)<30.f,"wrist snapped while deploying");
        if(!c.following())check(glm::length(actor.firstPersonLean())<.001f,
                                "first-person grip shifted off the bar");
        prev=p;
        vec3 low(1.e6f),high(-1.e6f);
        float left=0,right=0;
        int l=0,r=0;
        for(auto& v:m.v){
            check(std::isfinite(glm::length(v.p))&&std::abs(glm::length(v.n)-1)<.001f,
                  "bad wing vertex");
            vec3 d=v.p-c.feet();
            low=glm::min(low,d);
            high=glm::max(high,d);
            if(d.x< -1.6f){left+=d.y;l++;}
            if(d.x>1.6f){right+=d.y;r++;}
        }
        // Endpoints of the centre rod must follow each wrist even while
        // opening. The outside of the rod sits just inside the grasp.
        for(int k=0;k<2;k++){
            float s=k?1.f:-1.f;
            vec3 palm=point(p,13+k,{s*.137f,.751f,-.005f});
            check(glm::distance(m.v[k].p,palm)<.02f,"grip detached from control bar");
        }
        if(i==22||i==30){
            check(high.x-low.x>3.9f&&l&&r,"sail did not unfurl");
            check((left/l-right/r)*t.bank>.54f,"incorrect wing bank");
        }
    }
    actor.update({7,lane,18},0,.01f);
    check(actor.wing().v.empty()&&actor.wing().idx.empty(),"wing visible on foot");
}
void balance(Traveler& actor){
    World w;
    // A cap narrower than the normal standing pose. Move along it and
    // turn through the angle where the feet exchange leading positions.
    w.barrier({8,1.24f,10},{.118f,.48f,8});
    actor.setWorld(&w);
    vec3 p(8,1.48f,12);
    actor.reset(p,0);
    Pose prev=actor.palette();
    for(int i=0;i<=235;i++){
        if(i<80)p.z-=2.15f/60;
        actor.update(p,i<110?0.f:(i-110)*1.85f,1/60.f);
        auto boots=actor.boots();
        auto pose=actor.palette();
        check(change(prev,pose)<27.f,"unsteady turn on rail");
        prev=pose;
        for(auto& b:boots)if(b.planted)
            check(std::abs(b.center.x-p.x)<.088f&&std::abs(b.center.y-p.y)<.012f,
                  "supporting boot missed the railing");
        auto left=point(pose,13,{-.137f,.751f,-.005f});
        auto right=point(pose,14,{.137f,.751f,-.005f});
        check(glm::distance(left,right)>.91f,"arms did not counterbalance");
    }
    // Two exact roof triangles meet on a sharp ridge. Both the uphill
    // and the downhill face must support the boot during the transfer.
    for(float side:{-1.f,1.f})
        w.tiles.push_back({{6,10},{4,0},{0,4*side},{6,0,-1.48f},side/16});
    auto roof=[](float z){return 6.f-.37f*std::abs(z-10.f);};
    for(int i=0;i<=80;i++){
        p.z=8.8f+i*.03f;p.y=roof(p.z);
        if(i==0)actor.reset(p,180);
        else actor.update(p,180,1/60.f);
        auto pose=actor.palette();
        if(i)check(change(prev,pose)<28.f,"ankle snapped on roof ridge");
        prev=pose;
        for(auto& v:actor.mesh().v)
            check(v.p.y>roof(v.p.z)-.012f,"boot cut through roof tile");
    }
    actor.setWorld(nullptr);
}
void runPastPosts(Traveler& actor){
    World w;
    for(int j=0;j<=12;j++)w.barrier({8,2,2.f+j},{.16f,2,.16f});
    actor.setWorld(&w);
    for(float speed:{3.698f,5.848f}){
        vec3 p{8.299f,lane,16};
        actor.reset(p,0);
        float low=100,high=-100;
        while(p.z>4){
            p.z-=speed/60;
            actor.update(p,0,1/60.f);
            if(p.z>11)continue;
            float x=point(actor.palette(),0,{0,.956f,0}).x;
            low=std::min(low,x);
            high=std::max(high,x);
        }
        check(high-low<.057f,"weaving at consecutive posts");
    }
    actor.setWorld(nullptr);
}
}
int main(){
    try{
        Traveler actor(Traveler::Output::Palette);
        wall(actor);
        changeHolds(actor);
        turnToWall(actor);
        mantle(actor,1.26f,.39f,.031f);
        mantle(actor,.47f,.04f,.63f);
        kickAndLand(actor);
        sail(actor);
        balance(actor);
        runPastPosts(actor);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
