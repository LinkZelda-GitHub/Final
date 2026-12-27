#include "camera_rig.hpp"
#include "showcase.hpp"
#include "movement.hpp"
#include "reflection_bounds.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace zh;
namespace {
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
bool near(float x,float y){return std::abs(x-y)<.0001f;}
void lenses(){
    World w;
    CameraRig rig(w);
    Options opt;
    Camera player;
    player.jump(startView);
    rig.evaluate(player,opt,0,1.78f);
    player.eye+=dx(.054f);
    auto step=rig.evaluate(player,opt,.028f,1.78f);
    require(!step.relocated&&!step.cut,"ordinary walking must not reset the gait");
    player.jump(startView);
    auto back=rig.evaluate(player,opt,.056f,1.78f);
    require(back.relocated&&back.cut,"short jump must clear inertia and image history");
    player.perspective(w,true);
    auto follow=rig.evaluate(player,opt,.076f,1.78f);
    require(!follow.relocated&&follow.cut,"perspective must preserve the current step");
    player.perspective(w,false);
    for(float aspect:{.78f,1.333f,1.778f,2.34f}){
        for(int style=0;style<4;style++){
            opt.style=style;
            for(float pitch:{-73.f,-35.f,-14.f,.0f,9.f,32.f,68.f}){
                player.pitch=pitch;
                auto lens=rig.evaluate(player,opt,0,aspect);
                require(lens.view.eye==player.eye&&near(lens.arm,0)&&near(lens.actorOpacity,0),
                        "first-person anchor");
                auto view=glm::lookAt(player.eye,player.eye+lens.view.forward(),up(1));
                auto vp=lens.projection(aspect,.075f,244.f)*view;
                vec4 aim=vp*vec4(player.eye+player.forward()*9.f,1);
                require(near(aim.x/aim.w,0)&&near(aim.y/aim.w,0),"optical centre drift");
                float expected=player.fov-(style==2?7.f*opt.art[2].depth:0.f);
                require(near(lens.view.fov,expected),"style FOV");
                if(style==2&&std::abs(pitch)<16.f&&pitch!=0)
                    require(std::abs(lens.view.pitch)<std::abs(player.pitch),"ink vertical correction");
                // A point on the water plane must be fixed by the reflection.
                vec4 p(1.71f,0.f,-12.185f,1.f);
                auto mirror=vp*glm::scale(mat4(1),vec3(1,-1,1));
                require(glm::length(vp*p-mirror*p)<.0001f,"reflection registration");
            }
        }
    }
    player.pitch=-15;
    opt.style=1;
    rig.evaluate(player,opt,1,1.6f);
    opt.style=2;
    float prev=player.fov;
    for(int i=1;i<=90;i++){
        auto fov=rig.evaluate(player,opt,1+i/60.f,1.6f).view.fov;
        require(fov<=prev&&prev-fov<.88f,"discontinuous style lens");
        prev=fov;
    }
    require(near(prev,player.fov-7*opt.art[2].depth),"lens did not converge");
}
void blocked(){
    World w;
    // A wall intruding into the arm but not into walking space.
    w.box({0,2.5f,1.92f},{3.f,4.f,.25f},vec3(1),BlueBrick);
    CameraRig rig(w);
    Options opt;
    Camera c;
    c.thirdPerson=true;
    c.eye=up(lane+eyeHeight);
    float t=0;
    auto sample=[&]{return rig.evaluate(c,opt,t+=1.f/60,16.f/9);};
    auto held=sample();
    require(held.arm>1.48f&&held.view.eye.z<1.68f,"wall did not shorten boom");
    require(held.actorOpacity>.999f,"unexpectedly hid character");
    c.yaw=90;
    float old=held.arm;
    for(int i=0;i<90;i++){
        auto next=sample();
        require(next.arm>=old&&next.arm-old<.24f,"camera popped out after wall");
        old=next.arm;
    }
    require(near(old,c.followDistance),"camera remains against wall");
    c.yaw=0;
    require(near(sample().arm,held.arm),"rotated through wall");
    for(int i=0;i<15;i++){c.eye.z+=.095f;sample();}
    auto tight=sample();
    require(tight.actorOpacity<.001f&&tight.view.eye.y>c.eye.y-.08f,"camera inside face");
    require(tight.view.eye.z<1.68f,"close camera crossed wall");
    c.eye.z=-12;
    require(near(sample().arm,c.followDistance),"teleport inherited wall zoom");
    // An overhanging mesh panel outside the walkable collision grid.
    World eaves;
    eaves.panel({-1,1.1f,1.8f},{1,1.1f,1.8f},{1,4,1.8f},{-1,4,1.8f},vec3(1),Wood);
    CameraRig tightRig(eaves);
    c.eye=up(lane+eyeHeight);
    require(tightRig.evaluate(c,opt,0,1.6f).view.eye.z<1.68f,"triangle collision");
}
void inTown(){
    World w;w.build();
    CameraRig rig(w);
    Camera c;c.jump(startView);
    Options opt;
    float t=0;
    c.perspective(w,true);
    Lens start=rig.evaluate(c,opt,t,1.78f);
    require(start.arm>2.89f&&start.actorOpacity>.999f,"blocked initial camera");
    int hidden=0,retracted=0,poses=0;
    for(int i=0;i<int(views.size());i++){
        c.jump(i);
        auto pos=c.eye;
        auto ref=rig.evaluate(c,opt,t+=1.f,1.78f);
        if(c.fly){
            require(!c.following()&&ref.view.eye==pos&&ref.actorOpacity==0,"flying player");
            c.perspective(w,true);
            require(!c.fly&&c.following()&&w.walkable({c.eye.x,c.eye.z}),"invalid landing");
            pos=c.eye;
        }
        ref=rig.evaluate(c,opt,t+=.02f,1.78f);
        c.inspect();
        for(float range:{portraitDefault,portraitMin,portraitMax}){
            c.inspectDistance=range;
            for(int j=0;j<360;j+=5){
                c.inspectYaw+=5;
                c.inspectPitch=12.f*cosf(glm::radians(j*2.f))-7.f;
                auto preview=rig.evaluate(c,opt,t+=1.f/60,1.78f);
                require(preview.actorOpacity==1&&preview.arm>.55f&&preview.arm<=portraitMax+.001f&&
                        preview.view.fov<=72.001f&&c.eye==pos,"obstructed inspection");
            }
        }
        c.inspect();
        auto resume=rig.evaluate(c,opt,t+=1.f/60,1.78f);
        require(resume.cut&&!resume.relocated&&near(resume.arm,ref.arm),"inspection changed follow camera");
        for(int j=0;j<360;j+=2){
            c.yaw=float(j);
            c.pitch=23*sinf(glm::radians(j*2.f));
            auto lens=rig.evaluate(c,opt,t+=1.f/60,1.78f);
            require(std::isfinite(glm::length(lens.view.eye))&&lens.arm<=c.followDistance+.001f&&lens.arm>=0,
                    "invalid boom length");
            require(c.eye==pos&&lens.view.eye.y>=.28f,"orbit modified navigation");
            if(lens.arm<c.followDistance-.11f)retracted++;
            if(lens.actorOpacity<.5f)hidden++;
            poses++;
        }
    }
    std::cout<<poses<<" angles, "<<retracted<<" with shorter arm, "<<hidden<<" with faded actor\n";
    require(retracted>30&&hidden<poses*.4f,"orbit visibility");
    c.jump(startView);c.yaw=0;
    int obscured=0;
    for(int i=0;i<360;i++){
        c.move(w,{0,0,1},.04f);
        auto lens=rig.evaluate(c,opt,t+=1.f/60,1.78f);
        if(lens.actorOpacity<.8f)obscured++;
    }
    require(obscured==0,"hidden actor on initial street");
    c.perspective(w,false);
    require(rig.evaluate(c,opt,t+.01f,1.78f).view.eye==c.eye,"return to eye");
    c.jump(0);
    for(int j=0;j<60;j++)c.move(w,{0,0,1},.035f);
    auto stopped=c.eye;
    require(near(c.bodyYaw,views[0].yaw),"nearly perpendicular fence caused a sideways turn");
    c.move(w,{0,0,1},.035f);
    require(c.eye==stopped,"sliding against bridge railing");
    c.move(w,{1,0,0},.035f);
    require(c.eye.x>stopped.x+.034f,"cannot walk along railing");
    float closest=followDefault;
    for(float aspect:{4.f/3,16.f/10,16.f/9,21.f/9}){
        for(int fps:{24,30,60,144}){
            App app;
            for(int i=0;i<fps*20;i++){
                const float t=float(i)/fps;
                require(showcase(app,w,t,1.f/fps)<.028f,"showcase navigation");
                // Keep following even through the first-person shots.
                app.camera.thirdPerson=true;
                auto lens=rig.evaluate(app.camera,app.options,t,aspect);
                require(lens.actorOpacity>.999f,"character faded during street crossing");
                closest=std::min(closest,lens.arm);
            }
        }
    }
    require(closest>2.1f,"follow camera too near on town walk");
    // The point-walk route from the fruit stall to the arch runs past
    // the overhang of a stone lantern and then the opposite parapet.
    // Sweep the same line independently of pathfinding or animation.
    float shortest=followMax,largestStep=0;
    for(float tilt:{-9.f,0.f,-13.f})for(float speed:{2.15f,1.1f,3.4f})
    for(float aspect:{4.f/3,1.5f,16.f/9,21.f/9})for(int rate:{20,30,60,120}){
        c.jump(startView);
        c.perspective(w,true);
        c.yaw=c.bodyYaw=0;c.pitch=tilt;
        vec3 before{};
        for(int i=0;i<int(7.75f*rate/speed);++i){
            float s=float(i)*speed/(rate*7.75f);
            c.eye.x=glm::mix(5.15f,6.12f,s);
            c.eye.z=glm::mix(8.37f,.11f,s);
            auto pos=c.eye;
            auto sample=rig.evaluate(c,opt,float(i)/rate,aspect);
            vec3 relative=sample.view.eye-pos;
            require(c.eye==pos&&sample.view.yaw==c.yaw,"street camera steered the player");
            require(sample.actorOpacity>.999f&&sample.arm>1.6f,"street camera clipped the lamp");
            shortest=std::min(shortest,sample.arm);
            if(i)largestStep=std::max(largestStep,glm::length(relative-before));
            before=relative;
        }
    }
    std::cout<<"Street lamp: shortest "<<shortest<<" m, largest camera step "<<largestStep<<" m\n";
    require(largestStep<.31f,"camera snapped on the way to the bridge");
    // Lowering the portrait pivot beside a sign or a railing must stop
    // smoothly at the last clear pose. Test both zoom directions.
    for(auto p:{vec2(10.564f,24.975f),vec2(11.12f,-37.74f)}){
        c.jump(startView);
        c.eye={p.x,ground(p)+eyeHeight,p.y};
        c.inspect();
        auto old=rig.evaluate(c,opt,t+=.03f,1.78f);
        for(int i=0;i<260;i++){
            c.inspectYaw+=5;
            c.inspectPitch=7.f*sinf(.067f*i);
            c.inspectDistance=i%72<36?portraitMax:portraitMin;
            auto sample=rig.evaluate(c,opt,t+=1.f/45,1.78f);
            require(sample.arm>.8f&&sample.actorOpacity==1.f,"inspection crossed the outfit");
            require(std::abs(sample.view.yaw-old.view.yaw)<5.05f,"portrait jumped around a wall");
            old=sample;
        }
    }
    for(int fps:{24,60,120}){
        App app;
        for(int i=0;i<fps*travelerSeconds;i++){
            float t=float(i)/fps;
            if(travelerReel(app,w,t,1.f/fps)>.03f)
                throw std::runtime_error("Blocked traveler study at "+std::to_string(t));
            auto lens=rig.evaluate(app.camera,app.options,t,16.f/9);
            if(lens.actorOpacity<.99f||lens.arm+.04f<app.options.detailDistance)
                throw std::runtime_error("Obstructed traveler camera at "+std::to_string(t)+
                                         " s, arm "+std::to_string(lens.arm));
        }
    }

    for(int fps:{1,24,60,120}){
        App app;
        Quality preset=fps==1?Quality::Fast:fps==60?Quality::Native:Quality::Balanced;
        app.options.quality=preset;
        for(int i=0;i<fps*movementSeconds;i++){
            float t=float(i)/fps;
            require(movementReel(app,w,t,1.f/fps)<.003f,"blocked movement study");
            require(app.options.quality==preset,"movement study changed benchmark quality");
            auto p=app.camera.feet();
            require(std::abs(w.floorAt({p.x,p.z},p.y)-p.y)<.012f,"lost stair or balcony support");
            auto lens=rig.evaluate(app.camera,app.options,t,16.f/9);
            if(lens.actorOpacity<=.999f||lens.arm+.01f<app.options.detailDistance)
                throw std::runtime_error("Obstructed movement shot at "+std::to_string(t)+
                                         " s, arm "+std::to_string(lens.arm));
            if(i==8*fps-1&&fps>=24){
                bool opened=false;
                for(const auto& door:w.doors)opened|=door.progress>.97f;
                require(opened,"wine shop door did not open");
            }
        }
    }
    std::cout<<"Shortest arm on walk, bridge and moon gate: "<<closest<<" m\n";
}
void reflections(){
    std::mt19937 rng(36);
    auto sample=[&](float a,float b){return std::uniform_real_distribution<float>(a,b)(rng);};
    int hits=0,empty=0;
    for(int i=0;i<480;i++){
        Camera c;
        c.eye={sample(-18,18),sample(.5f,25.f),sample(-48,48)};
        c.yaw=sample(-180,180);c.pitch=sample(-76,63);
        auto projection=glm::perspective(glm::radians(sample(47,82)),sample(.8f,2.5f),.075f,244.f);
        projection[2][1]=sample(-.4f,.4f);
        auto vp=projection*glm::lookAt(c.eye,c.eye+c.forward(),up(1));
        vec2 margin(.145f,.213f);
        auto r=ReflectionRegion::project(vp,vec3(0),{3.72f,51.f},margin);
        if(!r.visible())empty++;
        for(float x:{-3.72f,-2.6f,0.f,1.57f,3.72f})for(int z=-51;z<=51;z++){
            vec4 p=vp*vec4(x,0,z,1);
            if(p.w<=0||glm::any(glm::greaterThan(glm::abs(vec3(p)),vec3(p.w))))continue;
            vec2 uv=.5f+.5f*vec2(p)/p.w;
            vec2 lo=glm::max(vec2(0),uv-margin),hi=glm::min(vec2(1),uv+margin);
            require(r.visible()&&glm::all(glm::lessThanEqual(r.lo,lo+.00015f))&&
                    glm::all(glm::greaterThanEqual(r.hi,hi-.00015f)),"missing water reflection");
            auto sc=r.pixels(571,323);
            require(sc.x>=0&&sc.y>=0&&sc.z>0&&sc.w>0&&sc.x+sc.z<=571&&sc.y+sc.w<=323,
                    "invalid reflection scissor");
            hits++;
        }
    }
    require(hits>1000&&empty>30,"reflection coverage");
    std::cout<<hits<<" river samples, "<<empty<<" culled reflections\n";
}
}
int main(){
    try{lenses();blocked();inTown();reflections();std::cout<<"Camera, projection and collisions passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
