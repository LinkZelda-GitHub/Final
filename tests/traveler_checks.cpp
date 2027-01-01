#include "traveler.hpp"
#include "terrain.hpp"
#include "walk_input.hpp"
#include "traversal.hpp"
#include "footprints.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace zh;
void require(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
float clearance(vec3 p){return p.y-ground({p.x,p.z});}
void checkMesh(const Mesh& mesh){
    require(!mesh.v.empty()&&!mesh.idx.empty()&&mesh.idx.size()%3==0,"missing traveler");
    for(auto i:mesh.idx)require(i<mesh.v.size(),"index out of range");
    for(const Vertex& v:mesh.v){
        require(std::isfinite(glm::length(v.p))&&std::isfinite(glm::length(v.uv))
            &&std::isfinite(glm::length(v.tint)),"invalid vertex");
        require(std::abs(glm::length(v.n)-1.f)<.001f,"non-unit normal");
    }
}

// Select the shoe and hand vertices once, in the initial standing pose.
// All subsequent measurements use the animated mesh actually sent to GL.
struct Landmarks {
    std::vector<size_t> shoe[2],hand[2],elbow[2];
    size_t crown=0;
    Landmarks(const Mesh& m,vec3 origin){
        for(size_t i=0;i<m.v.size();i++){
            const auto& v=m.v[i];
            vec3 p=(v.p-origin)/travelerScale;
            int side=p.x>0?1:0;
            if(p.y<.040f)shoe[side].push_back(i);
            if(int(v.tint.w)==ActorSkin&&p.y<.87f)hand[side].push_back(i);
            // A narrow band through the outer sleeve tracks the elbow
            // without exposing the implementation's joint transforms.
            if(std::abs(p.x)>.216f&&p.y>1.059f&&p.y<1.113f&&std::abs(p.z-.03f)<.071f)
                elbow[side].push_back(i);
            if(v.p.y>m.v[crown].p.y)crown=i;
        }
        for(int i=0;i<2;i++)require(!shoe[i].empty()&&!hand[i].empty(),"incomplete limbs");
        for(const auto& sleeve:elbow)require(!sleeve.empty(),"missing elbow marker");
        float tall=m.v[crown].p.y-origin.y;
        require(tall>1.53f&&tall<1.70f,"unexpected adult height");
    }
    float low(const Mesh& m,int i)const{
        float minimum=100;
        for(size_t idx:shoe[i])minimum=std::min(minimum,clearance(m.v[idx].p));
        return minimum;
    }
    float elbowZ(const Mesh& m,int i)const{
        float center=0;
        for(size_t idx:elbow[i])center+=m.v[idx].p.z;
        return center/float(elbow[i].size());
    }
    vec3 palm(const Mesh& m,int i)const{
        vec3 center{};
        for(size_t idx:hand[i])center+=m.v[idx].p;
        return center/float(hand[i].size());
    }
    vec3 soleCenter(const Mesh& m,int i)const{
        vec3 center{};
        for(size_t idx:shoe[i])center+=m.v[idx].p;
        return center/float(shoe[i].size());
    }
};
constexpr vec3 start{7,lane,18};
void checkStride(Traveler& actor,const Landmarks& marks,int fps,float speed){
    actor.reset(start,0);
    auto& mesh=actor.mesh();
    vec3 p=start;
    float dt=1.f/fps;
    std::array<vec3,2> prev{marks.soleCenter(mesh,0),marks.soleCenter(mesh,1)};
    std::array<float,2> high{},locked{},best{};
    bool raised[2]={};
    int strikes=0,last=-1;
    float before=mesh.v[marks.crown].p.y;
    float opposite=0,footMotion=0,handMotion=0;
    for(int k=1;k<=fps*3;k++){
        p=start-dz(k*dt*speed);
        actor.update(p,0,dt);
        const auto soles=actor.soles();
        for(int i=0;i<2;i++){
            float y=marks.low(mesh,i);
            require(y>-.009f,"shoe under street");
            high[i]=std::max(high[i],y);
            require(std::abs(y-clearance(soles[i]))<.023f,"misplaced sole contact");
            vec3 center=marks.soleCenter(mesh,i);
            bool fixed=y<.008f&&glm::distance(prev[i],center)<.025f*dt;
            prev[i]=center;
            locked[i]=fixed?locked[i]+dt:0.f;
            best[i]=std::max(best[i],locked[i]);
            if(y>.052f)raised[i]=true;
            if(raised[i]&&y<.011f){
                require(last!=i,"repeated strike on one side");
                last=i;strikes++;raised[i]=false;
            }
        }
        float feet=soles[0].z-soles[1].z;
        float hands=marks.palm(mesh,0).z-marks.palm(mesh,1).z;
        footMotion+=feet*feet;
        handMotion+=hands*hands;
        opposite-=feet*hands;
        float now=mesh.v[marks.crown].p.y;
        if(k>fps/2)require(std::abs(now-before)<2.4f*dt,"abrupt vertical jump");
        before=now;
    }
    require(strikes>=5,"missing alternation");
    require(std::min(high[0],high[1])>.072f,"no foot lift");
    // At 24 Hz the flat portion of a sprint contact spans only one interval.
    require(std::min(best[0],best[1])>=.065f-dt,"foot skates during support");
    require(handMotion>fps*.055f&&opposite>.47f*std::sqrt(footMotion*handMotion),
        "hands do not counter the stride");

    // A blocked move supplies zero displacement. Allow a single settling
    // step, then neither sole may move even though breathing continues.
    for(int k=0;k<fps/2;k++)actor.update(p,0,dt);
    prev=actor.soles();
    vec3 head=mesh.v[marks.crown].p;
    float breathing=0;
    for(int k=0;k<fps;k++){
        actor.update(p,0,dt);
        breathing=std::max(breathing,glm::distance(mesh.v[marks.crown].p,head));
        for(int i=0;i<2;i++)
            require(glm::distance(prev[i],actor.soles()[i])<.0001f&&marks.low(mesh,i)<.008f,
                    "blocked traveler keeps walking");
    }
    require(breathing>.001f,"frozen idle");
    checkMesh(mesh);
}
void checkArmSwing(Traveler& actor,const Landmarks& marks){
    constexpr float dt=1.f/120;
    const auto& mesh=actor.mesh();
    auto sample=[&](float speed){
        actor.reset(start,0);
        float reach=0,loop=0,palmEnergy=0,elbowEnergy=0;
        float prevPalm=0,prevElbow=0,drop=0;
        float prevHeight[2]={};
        bool raised[2]={};
        int landings=0;
        for(int k=1;k<=335;k++){
            actor.update(start-dz(k*dt*speed),0,dt);
            if(k<78)continue;
            float hands=marks.palm(mesh,1).z-marks.palm(mesh,0).z;
            float elbows=marks.elbowZ(mesh,1)-marks.elbowZ(mesh,0);
            // The signed area traced by elbow and hand displacements
            // vanishes if both swing as one rigid pendulum.
            loop+=prevElbow*hands-prevPalm*elbows;
            palmEnergy+=hands*hands;
            elbowEnergy+=elbows*elbows;
            reach=std::max(reach,std::abs(hands));
            prevPalm=hands;prevElbow=elbows;
            for(int i=0;i<2;i++){
                float height=marks.low(mesh,i);
                if(height>.039f)raised[i]=true;
                if(raised[i]&&height<.0045f){
                    drop=std::max(drop,(prevHeight[i]-height)/dt);
                    raised[i]=false;
                    ++landings;
                }
                prevHeight[i]=height;
            }
        }
        float scale=std::sqrt(palmEnergy*elbowEnergy)*dt;
        require(loop>1.15f*scale,"hands move in lockstep with elbows");
        require(landings>=3&&drop<.66f,"abrupt shoe landing");
        return reach;
    };
    float slow=sample(1.15f),brisk=sample(2.15f);
    require(slow>.13f&&brisk>1.32f*slow,"stride speed ignored by arm swing");
}
void checkWeightShift(Traveler& actor,const Landmarks& marks){
    // Follow the actual belt and shoulder yoke instead of duplicating the
    // skeleton's joint numbers. Measure fore-aft motion on each side.
    actor.reset(start,0);
    const auto& m=actor.mesh();
    auto cloth=[&](vec3 target){
        float best=.04f;
        size_t marker=m.v.size();
        for(size_t i=0;i<m.v.size();i++){
            if(int(m.v[i].tint.w)!=ActorCloth)continue;
            float d=glm::distance(m.v[i].p,start+target*travelerScale);
            if(d<best){best=d;marker=i;}
        }
        require(marker<m.v.size(),"missing gait reference point");
        return marker;
    };
    auto pair=[&](float x,float y,float z){
        return std::array<size_t,2>{cloth({-x,y,z}),cloth({x,y,z})};
    };
    auto belt=pair(.168f,1.005f,.01f),yoke=pair(.124f,1.375f,-.077f);
    auto twist=[&](const auto& ids){return m.v[ids[1]].p.z-m.v[ids[0]].p.z;};
    const float waist=twist(belt),chest=twist(yoke);
    auto measure=[&](float speed){
        actor.reset(start,0);
        float step=0,high=0,low=100,palm=0,hips=0,shoulders=0,counter=0;
        for(int k=1;k<=120;k++){
            actor.update(start-dz(k*speed/60.f),0,1.f/60,true);
            if(k<30)continue;
            float y=m.v[marks.crown].p.y;
            high=std::max(high,y);
            low=std::min(low,y);
            step=std::max(step,std::abs(marks.soleCenter(m,0).z-marks.soleCenter(m,1).z));
            palm=std::max(palm,marks.palm(m,0).y-start.y);
            float a=twist(belt)-waist,b=twist(yoke)-chest;
            hips+=a*a;shoulders+=b*b;counter-=a*b;
        }
        if(speed>.5f&&speed<3.f)
            require(hips>.01f&&shoulders>.01f&&counter>.59f*std::sqrt(hips*shoulders),
                    "shoulders and hips do not counter-rotate");
        if(speed<.5f&&speed>0)require(high-low<.025f,"exaggerated weight shift at low speed");
        if(speed>3.f)require(palm>1.01f*travelerScale,"running hand never comes up past the belt");
        return step;
    };
    float slow=measure(.38f),brisk=measure(2.15f),back=measure(-2.15f);
    measure(3.7f);
    require(slow>.12f&&slow<.56f*brisk,"slow steps use a full walking stride");
    require(back>.49f*brisk&&back<.94f*brisk,"missing short backward steps");
}
void checkStandingTurn(Traveler& actor,const Landmarks& marks){
    const auto& m=actor.mesh();
    for(int fps:{24,120}){
        actor.reset(start,0);
        auto planted=actor.soles();
        for(int k=0;k<fps/4;k++)actor.update(start,8,1.f/fps,true);
        for(int i=0;i<2;i++)
            require(glm::distance(planted[i],actor.soles()[i])<.001f,"feet dragged by a small glance");
        for(float yaw:{179.f,68.f,-25.f}){
            std::array<float,2> lift{};
            for(int k=0;k<fps;k++){
                auto before=actor.soles();
                actor.update(start,yaw,1.f/fps,true);
                auto after=actor.soles();
                require(std::min(glm::distance(before[0],after[0]),glm::distance(before[1],after[1]))<.002f,
                        "both boots sliding during a standing turn");
                require(glm::distance(marks.soleCenter(m,0),marks.soleCenter(m,1))>.125f,
                        "overlapping boots during a standing turn");
                for(int i=0;i<2;i++)lift[i]=std::max(lift[i],marks.low(m,i));
            }
            auto soles=actor.soles();
            vec3 right(cosf(glm::radians(yaw)),0,sinf(glm::radians(yaw)));
            require(glm::dot(right,soles[1]-soles[0])>.16f,"turn failed to settle on new heading");
            for(int i=0;i<2;i++)require(lift[i]>.023f&&marks.low(m,i)<.008f,"missing turn step");
        }
    }
}
void checkPivot(Traveler& actor,const Landmarks& marks){
    actor.reset(start,0);
    const auto& mesh=actor.mesh();
    vec3 p=start;
    constexpr float dt=1.f/120;
    std::array<vec3,2> previous{},velocity{};
    float peak=0;
    for(int k=0;k<330;k++){
        // Turn a corner, double back and hit a wall mid-stride.
        float yaw=k<110?0.f:k<200?90.f:-90.f;
        if(k<280)p+=(k<110?dz(-1.f):dx(k<200?1.f:-1.f))*(2.15f*dt);
        actor.update(p,yaw,dt);
        for(int i=0;i<2;i++){
            vec3 hand=marks.palm(mesh,i),now=(hand-previous[i])/dt;
            if(k>65)peak=std::max(peak,glm::distance(now,velocity[i]));
            velocity[i]=now;
            previous[i]=hand;
        }
    }
    require(peak<4.f,"arm snapped during a change of direction");

    // Reverse at different points in the step cycle. The two boots
    // must have room to pass each other even at a full about-face.
    actor.reset(start,0);
    p=start;
    float separation=1.f;
    for(int k=1;k<=284;k++){
        bool reverse=(k/28)%2!=0;
        p+=dz((reverse?1.f:-1.f)*2.15f/60.f);
        actor.update(p,reverse?180.f:0.f,1.f/60);
        separation=std::min(separation,
            glm::distance(marks.soleCenter(mesh,0),marks.soleCenter(mesh,1)));
    }
    require(separation>.117f,"overlapping boots on repeated turns");
}
// Drive the controller and the rendered skeleton over the same triangles.
// A fast downhill stride used to leave both boots suspended as the
// estimated support plane dropped faster than an ankle could follow.
void checkHillsides(){
    Traveler actor(Traveler::Output::Palette);
    for(int hz:{24,60,144})for(bool sprint:{false,true})for(bool across:{false,true})
    for(float grade:{.83f,-.83f,1.19f,-1.19f}){
        World w;
        const vec3 start(-32,18,12);
        auto point=[&](float x,float z){return start+vec3(x,grade*(across?x:-z),z);};
        land::quad(w,point(-7,-18),point(-7,1),point(7,1),point(7,-18));
        actor.setWorld(&w);
        actor.reset(start,0);
        Camera c;
        c.eye=start+up(eyeHeight);
        c.thirdPerson=true;
        c.yaw=c.bodyYaw=0;
        WalkInput input;
        std::array<vec3,2> previous{};
        int bearing[2]{};
        float dt=1.f/hz,hipHeight=0;
        for(int frame=0;frame<3*hz;frame++){
            input.move(w,c,{0,1},2.15f,sprint,false,dt,true,true);
            actor.traversal(c,dt);
            if(frame<hz/2)continue;
            auto boots=actor.boots();
            auto support=actor.soles();
            auto pose=actor.palette();
            float contact=1;
            for(int i=0;i<2;i++){
                auto p=support[i];
                float gap=p.y-w.terrainAt({p.x,p.z});
                require(gap>-.004f&&gap<.117f,"hillside boot left its support plane");
                contact=std::min(contact,gap);
                if(boots[i].planted&&boots[i].clearance<.013f)bearing[i]++;
                vec3 knee=vec3(pose.joints[5+i]*vec4(i?.091f:-.091f,.510f,0,1))-c.feet();
                if(frame>hz/2)require(glm::distance(previous[i],knee)<4.8f*dt,
                                     "knee snapped over a steep bank");
                previous[i]=knee;
            }
            require(contact<.018f,"both feet airborne on a steep hillside");
            float hip=(pose.joints[0]*vec4(0,.956f,0,1)).y-c.feet().y;
            if(frame>hz/2)require(std::abs(hip-hipHeight)<.85f*dt,"bobbed on a bank");
            hipHeight=hip;
        }
        for(int frames:bearing)require(frames>hz,"one leg carried the entire slope");
        require(start.z-c.eye.z>1.8f,"stalled on a traversable hillside");
        if(!across)require(std::abs(c.feet().y-start.y)<(sprint?3.14f:2.32f),
                          "unbounded vertical speed on a hillside");
    }
}
void checkGrade(Traveler& actor,const Landmarks& marks,float z,float from,float to,float speed){
    float direction=to>from?1.f:-1.f;
    float yaw=90*direction;
    vec3 p{from,ground({from,z}),z};
    actor.reset(p,yaw);
    int count=int(std::ceil(std::abs(to-from)*60/speed));
    for(int k=1;k<=count;k++){
        p.x=glm::mix(from,to,float(k)/count);
        p.y=ground({p.x,z});
        actor.update(p,yaw,1.f/60);
        float feet[2]={marks.low(actor.mesh(),0),marks.low(actor.mesh(),1)};
        require(std::min(feet[0],feet[1])>-.018f,"shoe below grade");
        if(speed<2.2f)require(std::min(feet[0],feet[1])<.022f,"floating on grade");
        for(int i=0;i<2;i++)require(std::abs(clearance(actor.soles()[i])-feet[i])<.022f,
            "contact misses hill");
    }
    for(int k=0;k<42;k++)actor.update(p,yaw,1.f/60);
    for(int i=0;i<2;i++)require(marks.low(actor.mesh(),i)<.012f,"foot did not settle");
}
// The camera's smooth ramp lies as much as half a riser below a tread.
// Compare the animated outsole vertices to the actual horizontal boards.
// Rotating the assembly also catches solvers tied to one world axis.
void checkSteps(Traveler& actor,const Landmarks& marks){
    World world;
    constexpr int count=13;
    constexpr float depth=.27f,rise=.179f,end=depth*count,top=rise*count;
    {
        Frame room(world,{11,lane,16},.25f*PI);
        world.stairs({0,0,0},{0,top,-end},1.22f,count,"flight");
        world.deck({0,top,-end-1},2,2,"balcony");
    }
    actor.setWorld(&world);
    const auto& run=world.steps.front();
    const vec3 axis(run.forward.x,0,run.forward.y);
    const float yaw=glm::degrees(atan2f(axis.x,-axis.z));
    auto point=[&](float s){
        vec3 p=run.lower+axis*s;
        p.y=world.floorAt({p.x,p.z},run.height(s,true));
        return p;
    };
    const auto& mesh=actor.mesh();
    auto clearance=[&](int foot){
        float gap=1000;
        for(size_t j:marks.shoe[foot]){
            vec3 p=mesh.v[j].p;
            float tread=floorf(glm::dot(p-run.lower,axis)/depth+.0001f)+1;
            float y=lane+rise*glm::clamp(tread,0.f,float(count));
            gap=std::min(gap,p.y-y);
        }
        return gap;
    };
    auto rest=[&](vec3 p,float direction){
        for(int i=0;i<38;i++)actor.update(p,direction,1.f/60);
        for(int i=0;i<2;i++){
            float height=clearance(i);
            require(height>-.007f&&height<.012f,"boot not resting on the tread");
            vec3 sole=actor.soles()[i];
            require(std::abs(sole.y-world.footing({sole.x,sole.z},p.y))<.014f,
                    "stair contact shadow off the board");
        }
    };
    auto walk=[&](float from,float to,float direction,float speed,bool first){
        int n=int(ceilf(std::abs(to-from)*60/speed));
        std::array<int,2> locked{},raised{};
        actor.reset(point(from),direction);
        for(int k=1;k<=n;k++){
            auto before=actor.soles();
            actor.update(point(glm::mix(from,to,float(k)/n)),direction,1.f/60,first);
            for(int i=0;i<2;i++){
                float gap=clearance(i);
                require(gap>-.007f,"boot penetrated a stair");
                if(gap>.061f)++raised[i];
                if(gap<.011f&&glm::distance(before[i],actor.soles()[i])<.002f)++locked[i];
            }
        }
        for(int i=0;i<2;i++){
            require(raised[i]>3,"missing upward knee action");
            require(locked[i]>2,"missing stationary support on the stairs");
        }
        rest(point(to),direction);
    };
    walk(-.64f,end+.71f,yaw,1.23f,false);
    walk(end+.39f,-.43f,yaw+180.f,2.15f,false);
    walk(.67f,2.35f,yaw+90.f,1.17f,true);
    // A quarter turn partway up the staircase rolls the boot towards
    // the next nosing. Include the toe cap as well as the flat contact ring.
    actor.reset(point(.588f),yaw-90.f);
    for(int k=1;k<=55;k++){
        vec3 p=point(.588f+k*1.22f/60);
        actor.update(p,yaw-90.f*std::max(0.f,1.f-k*7.f/60),1.f/60,true);
        for(int i=0;i<2;i++)require(clearance(i)>-.004f,"toe clipped a stair while turning");
    }
    rest(point(.588f+55*1.22f/60),yaw);
    // The same X/Z can be the outdoor pavement or the balcony overhead.
    vec3 terrace=point(end+1.f);
    for(float height:{lane,terrace.y}){
        terrace.y=height;
        actor.reset(terrace,yaw);
        for(auto p:actor.soles())require(std::abs(p.y-height)<.009f,"wrong floor under balcony");
    }
    actor.setWorld(nullptr);
}
// On release the gaze turns from a level landing towards the stairs.
// The new flight enters the foot probe halfway through the recovery step.
void checkLandingTurn(){
    World world;world.build();
    Traveler actor(Traveler::Output::Palette);
    actor.setWorld(&world);
    struct Crossing {vec3 from;float yaw,turn;};
    const Crossing crossings[]={
        {{5.017f,3.36f,47.83f},90,-90},          // upper lookout
        {{-12.793072f,1.f,-15.970818f},45,90}    // foot of the pavilion
    };
    for(auto crossing:crossings)for(int hz:{20,60,144}){
        Camera c;
        c.thirdPerson=false;
        c.eye=crossing.from+up(eyeHeight);
        c.yaw=c.bodyYaw=crossing.yaw;
        actor.reset(c.feet(),c.yaw);
        WalkInput input;
        float dt=1.f/hz;
        for(int n=-hz/4;n<hz;n++){
            vec3 eye=c.eye;
            auto previous=actor.boots();
            auto last=actor.palette();
            if(n>=0)c.yaw=crossing.yaw+crossing.turn*std::min(1.f,4.f*(n+1)*dt);
            input.move(world,c,n<0?vec2(0,1):vec2{},2.15f,false,false,dt,true,true);
            trackFoot(c,world,eye,dt);
            actor.traversal(c,dt);
            if(n<0)continue;
            require(glm::distance(c.feet(),crossing.from)>.4f&&c.eye==eye,"missed the landing stop");
            auto boots=actor.boots();
            auto pose=actor.palette();
            for(int i:{0,1}){
                vec4 knee(i?.091f:-.091f,.51f,0,1);
                float shift=glm::distance(previous[i].center,boots[i].center);
                require(shift<4.f*dt&&glm::distance(pose.joints[5+i]*knee,last.joints[5+i]*knee)<4.f*dt,
                        "boot or knee snapped on a landing turn");
                if(n>.8f*hz)
                    require(boots[i].planted&&shift<.002f&&glm::distance(boots[i].center,c.feet())<.18f&&
                            std::abs(boots[i].center.y-c.feet().y)<.012f,"boot left the landing during a stop");
            }
        }
    }
}
// Use actual post-collision deltas, including the last partial step on
// approach and the turn onto the tangent of a wall. Inspect the animated
// leather, toes, knee guards and hanging thigh plates, not just the ankles.
void checkCloseQuarters(Traveler& actor){
    const auto skin=actor.skinVertices();
    std::vector<size_t> legs;
    auto lower=[](int joint){return (joint>=3&&joint<=8)||joint==20||joint==21;};
    for(size_t j=0;j<skin.size();j++){
        auto v=skin[j].weights;
        if(lower(int(v.x))||lower(int(v.y)))legs.push_back(j);
    }
    require(legs.size()>1000,"missing leg skin");
    const auto& mesh=actor.mesh();
    struct Approach {float speed,slide,yaw;int fps;bool first;};
    const Approach paths[]={{2.15f,0,0,60,false},{3.7f,-.52f,.67f,24,false},
                            {5.84f,-.81f,-.44f,120,true},{1.24f,0,-.6f,45,true}};
    for(float h:{.14f,.76f,2.f})for(auto path:paths){
        World room;
        Frame local(room,start,path.yaw);
        room.barrier({0,.5f*h,-.09f},{4,h,.18f});
        room.barrier({-1.05f,.5f*h,1},{.18f,h,2.36f});
        auto inverse=glm::transpose(glm::mat3(room.frame));
        Camera camera;
        camera.eye=room.pos({.52f,eyeHeight,1.55f});
        camera.bodyYaw=camera.yaw=glm::degrees(-path.yaw);
        actor.setWorld(&room);
        actor.reset(camera.feet(),camera.yaw);
        float dt=1.f/path.fps;
        float duration=(path.slide?3.68f:1.62f)/path.speed;
        for(int i=0;i*dt<duration+.95f;i++){
            auto before=actor.boots();
            camera.move(room,{path.slide,0,1},dt*path.speed);
            actor.update(camera.feet(),path.first?camera.yaw:camera.bodyYaw,dt,path.first);
            for(auto j:legs){
                vec3 q=inverse*(mesh.v[j].p-start);
                require(q.y>=h||std::min(q.z,q.x+.96f)>=0.f,"leg passed through a solid");
            }
            auto boots=actor.boots();
            for(int foot=0;foot<2;foot++){
                require(glm::distance(boots[foot].center,before[foot].center)<dt*(3.3f*path.speed+1.4f),
                        "foot snapped near obstacle");
                if(i*dt<duration+.58f)continue;
                require(boots[foot].planted&&boots[foot].clearance<.008f,
                        "boot kept kicking after reaching wall");
                require(glm::distance(before[foot].center,boots[foot].center)<.0002f,
                        "boot drift while pushing against wall");
            }
        }
        vec3 end=inverse*(camera.feet()-start);
        require(end.z<.232f&&(!path.slide||end.x<-.724f),"close approach did not reach wall");
    }
    actor.setWorld(nullptr);
}

void checkShortCuts(Traveler& actor,const Landmarks& marks){
    // Returning to the starting view can move less than a metre, yet it
    // must not pull the old stride and torso momentum into the new view.
    const auto& mesh=actor.mesh();
    for(float distance:{.70f,.95f}){
        actor.reset(start,0);
        for(int i=1;i<=25;i++)
            actor.update(start-dz(distance*i/25),0,1.f/60);
        actor.update(start,0,distance>.8f?.04f:.02f,true);
        auto soles=actor.soles();
        vec3 crown=mesh.v[marks.crown].p;
        actor.reset(start,0);
        for(int i=0;i<2;i++)
            require(glm::distance(actor.soles()[i],soles[i])<.001f,"short cut retained foot contact");
        require(glm::distance(crown,mesh.v[marks.crown].p)<.001f,"short cut retained body inertia");
    }
    // The maximum user-set sprint stays a continuous stride uphill and
    // downhill, including when display intervals vary.
    constexpr float fastest=3.4f*1.72f;
    vec3 p(-6,ground({-6,0}),0);
    actor.reset(p,90);
    float high[2]={};
    for(int i=0;p.x<6;i++){
        float dt=i%2?1.f/24:1.f/144;
        p.x+=fastest*dt;
        p.y=ground({p.x,p.z});
        actor.update(p,90,dt);
        for(int j=0;j<2;j++)high[j]=std::max(high[j],marks.low(mesh,j));
    }
    require(std::min(high[0],high[1])>.085f,"normal sprint mistaken for a cut");
}
void checkLandingMarks(){
    Footprints trail;
    Footprints::Data data{};
    std::array<Traveler::Boot,2> feet{{
        {{-.08f,lane,0},{0,-1},0,true},{{.08f,lane,0},{0,-1},0,true}
    }};
    auto sample=[&](bool flying,float impact,float dt=.016f){
        return trail.sample(data,feet,dt,.8f,.64f,flying,impact);
    };
    require(sample(false,0)==0,"initial pose created prints");
    require(sample(true,0)==0,"airborne footprints");
    require(sample(false,.85f)==2,"hard landing needs both heels");
    float pressure=data.marks[0].shape.z;
    require(pressure>.9f&&data.marks[0].shape.w*data.marks[1].shape.w<0,"bad landing force");
    require(sample(false,.75f)==2,"landing stamped twice");
    for(int i=0;i<4;++i)require(sample(true,0,.16f)==2,"jump erased marks early");
    require(data.marks[0].shape.z==0,"a wet ripple outlasted the snow mark");
    require(sample(false,.1f)==4&&data.marks[0].shape.z<pressure,"lighter landing");
    for(int i=0;i<16;++i)sample(true,0,.2f);
    require(sample(false,0)==0,"stale mark after a climb");
}
void checkFootprints(){
    Traveler actor(Traveler::Output::Palette);
    for(float speed:{.38f,2.15f,5.84f}){
        int expected=0;
        for(int fps:{24,60,144}){
            vec3 p{5.16f,lane,17.95f};
            actor.reset(p,0);
            Footprints trail;
            Footprints::Data data;
            float dt=1.f/fps;
            int count=0,side=0;
            for(int i=0;i<fps;i++)
                require(!trail.sample(data,actor.boots(),dt,1,1),"idle foot emitted a mark");
            for(int i=1;i<=fps*4;i++){
                p.z=17.95f-i*dt*speed;
                actor.update(p,0,dt);
                auto feet=actor.boots();
                int n=trail.sample(data,feet,dt,.84f,.91f);
                require(n>=0&&n<=Footprints::capacity,"footprint limit");
                if(!n)continue;
                const auto& step=data.marks[0];
                // The first wave has the width of the sole. A repeat draw of
                // the same pose must neither age it nor add a second imprint.
                if(step.center.w>.047f)continue;
                int leg=step.shape.w>0?1:0;
                require(side*step.shape.w<=0&&step.shape.w!=0,"double heel strike");
                bool paving=std::abs(feet[leg].center.y-lane)<.06f;
                require((step.shape.z>0)==paving,"ripple crossed a raised landing");
                require(feet[leg].planted&&feet[leg].clearance<=.014f,"print above ground");
                require(glm::length(vec3(step.center)-feet[leg].center)<1.e-5f,
                        "heel strike slipped");
                require(std::abs(glm::length(vec2(step.shape))-1.f)<.001f,"sole direction");
                require(trail.sample(data,feet,0,.84f,.91f)==n,"repeat frame stamped twice");
                side=leg?1:-1;
                count++;
            }
            require(count>=5&&(!expected||count==expected),"frame-dependent footfalls");
            expected=count;
            for(int i=0;i<14;i++)trail.sample(data,actor.boots(),.25f,1,1);
            require(!trail.sample(data,actor.boots(),0,1,1),"expired footprint");
        }
    }
}

void checkOrientation(Traveler& actor){
    actor.reset(start,179);
    vec3 p=start;
    for(int k=0;k<160;k++){
        float a=k<20?-179.f:k<65?0.f:90.f;
        p+=vec3(sinf(glm::radians(a)),0,-cosf(glm::radians(a)))*.038f;
        actor.update(p,a,1.f/60);
        if(k%20==19){
            auto soles=actor.soles();
            vec3 side(cosf(glm::radians(a)),0,sinf(glm::radians(a)));
            require(glm::dot(soles[1]-soles[0],side)>.058f,"crossed feet after turn");
        }
    }
    actor.update(start,0,1.f/60);
    for(vec3 p:actor.soles())require(glm::distance(p,start)<.19f,"teleport kept old contacts");
    actor.reset(start,0);
    std::vector<vec3> still;
    for(auto& v:actor.mesh().v)still.push_back(v.p);
    actor.setWind({3,1});
    actor.reset(start,0);
    float motion=0;
    for(size_t i=0;i<still.size();i++){
        auto& v=actor.mesh().v[i];
        if(int(v.tint.w)==ActorCloth&&still[i].z>start.z+.13f)
            motion=std::max(motion,glm::distance(v.p,still[i]));
    }
    require(motion>.04f,"ribbons ignore air velocity");
}
void checkWalkingEye(Traveler& actor,const Landmarks& marks){
    actor.reset(start,0);
    const auto& mesh=actor.mesh();
    int count=actor.firstPersonIndices();
    require(count>0&&count%3==0&&size_t(count)<mesh.idx.size(),"first-person index range");
    std::vector<bool> visible(mesh.v.size());
    for(int i=0;i<count;i++){
        visible[mesh.idx[i]]=true;
        const auto& v=mesh.v[mesh.idx[i]];
        require(int(v.tint.w)!=ActorHair&&v.p.y<start.y+1.63f*travelerScale,"head in first-person mesh");
    }
    for(const auto& boot:marks.shoe)
        for(auto i:boot)require(visible[i],"boot omitted from first-person mesh");
    // Forward, backward, both side steps and a reverse diagonal. The
    // camera faces -Z throughout, including the two backwards walks.
    for(vec3 dir:{dz(-1),dz(1),dx(1),dx(-1),glm::normalize(dx(1)+dz(1))}){
        vec3 p=start;
        actor.reset(p,0);
        std::array<int,2> rests{},best{};
        std::array<float,2> lift{};
        for(int j=0;j<150;j++){
            p+=dir*(2.15f/60);
            auto prev=actor.soles();
            actor.update(p,0,1.f/60,true);
            for(int i=0;i<2;i++){
                float y=marks.low(mesh,i);
                lift[i]=std::max(lift[i],y);
                float move=glm::distance(actor.soles()[i],prev[i]);
                require(y>-.012f&&move<.29f,"first-person foot contact");
                rests[i]=y<.011f&&move<.001f?rests[i]+1:0;
                best[i]=std::max(best[i],rests[i]);
            }
            require(marks.palm(mesh,0).x<marks.palm(mesh,1).x,"turning through the walking eye");
        }
        for(int i=0;i<2;i++)
            require(lift[i]>.066f&&best[i]>=3,"missing first-person swing or support phase");
    }
    // Toggle throughout a forward walk. The planted feet must match a
    // second uninterrupted walk to within one millimetre.
    Traveler reference;
    reference.reset(start,0);actor.reset(start,0);
    for(int k=1;k<=150;k++){
        vec3 p=start-dz(k*2.15f/60);
        reference.update(p,0,1.f/60);
        actor.update(p,0,1.f/60,(k/17)%2==0);
        for(int i=0;i<2;i++)
            require(glm::distance(reference.soles()[i],actor.soles()[i])<.001f,"perspective interrupted stride");
    }
}
void checkInterruptedSteps(Traveler& actor,const Landmarks& marks){
    // Restart before the stop animation has finished. Holding on to a
    // previous swing origin used to snap a boot across the body here.
    actor.reset(start,0);
    vec3 p=start;
    const auto& m=actor.mesh();
    float speed=0;
    constexpr float dt=1.f/120;
    for(int frame=0;frame<420;frame++){
        float t=frame*dt;
        bool move=fmodf(t,.41f)<.28f;
        float yaw=frame>=185?180.f:0.f;
        float goal=frame<102?2.15f:3.70f;
        speed=move?std::min(goal,speed+dt*2.15f/.095f):0;
        p+=dz((yaw==0?-1.f:1.f)*speed*dt);
        std::array<vec3,2> oldFoot{marks.soleCenter(m,0),marks.soleCenter(m,1)};
        std::array<vec3,2> oldHand{marks.palm(m,0),marks.palm(m,1)};
        actor.update(p,yaw,dt);
        for(int i=0;i<2;i++){
            require(glm::distance(oldFoot[i],marks.soleCenter(m,i))<.131f,"foot snapped on restart");
            require(glm::distance(oldHand[i],marks.palm(m,i))<.130f,"hand snapped on restart");
        }
    }
    checkMesh(m);
}
}
int main(){
    try{
        Traveler actor;
        checkMesh(actor.mesh());
        const auto& proxy=actor.proxyIndices();
        require(!proxy.empty()&&proxy.size()%3==0&&proxy.size()<actor.mesh().idx.size()/2,
                "secondary silhouette reduction");
        for(auto i:proxy)require(i<actor.mesh().v.size(),"secondary index out of range");
        auto triangles=actor.mesh().idx;
        auto size=actor.mesh().v.size();
        actor.reset(start,0);
        Landmarks marks(actor.mesh(),start);
        for(int fps:{24,60,144}){
            checkStride(actor,marks,fps,2.15f);
            checkStride(actor,marks,fps,3.7f);
        }
        checkGrade(actor,marks,0,-6,6,2.15f);
        checkGrade(actor,marks,0,6,-6,3.70f);
        checkGrade(actor,marks,27,6,-6,2.15f);
        checkGrade(actor,marks,-16,4.3f,2.57f,1.5f);
        checkSteps(actor,marks);
        checkLandingTurn();
        checkHillsides();
        checkCloseQuarters(actor);
        checkArmSwing(actor,marks);
        checkWeightShift(actor,marks);
        checkStandingTurn(actor,marks);
        checkPivot(actor,marks);
        checkInterruptedSteps(actor,marks);
        checkWalkingEye(actor,marks);
        checkShortCuts(actor,marks);
        checkOrientation(actor);
        checkFootprints();
        checkLandingMarks();
        require(actor.mesh().idx==triangles&&size==actor.mesh().v.size(),"topology changed");
        checkMesh(actor.mesh());
        std::cout<<"Traveler geometry, locomotion and contact checks passed\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
