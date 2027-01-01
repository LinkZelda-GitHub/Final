#include "camera_rig.hpp"
#include "canoe.hpp"
#include "showcase.hpp"
#include "movement.hpp"
#include "reflection_bounds.hpp"
#include "river_trip.hpp"
#include "terrain.hpp"
#include "walk_input.hpp"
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
        auto repeated=rig.evaluate(c,opt,t,16.f/9);
        require(glm::distance(next.view.eye,repeated.view.eye)<.00002f&&near(next.arm,repeated.arm),
                "two samples at one timestamp advanced the boom");
        old=next.arm;
    }
    require(near(old,c.followDistance),"camera remains against wall");
    c.yaw=0;
    require(near(sample().arm,held.arm),"rotated through wall");
    float opacity=held.actorOpacity;
    for(int i=0;i<15;i++){
        c.eye.z+=.095f;
        auto frame=sample();
        require(std::abs(opacity-frame.actorOpacity)<.53f,"actor popped out at the wall");
        if(frame.arm<.42f)
            require(frame.actorOpacity<.8f,"backing into a wall did not anticipate the shoulder");
        opacity=frame.actorOpacity;
    }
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
// The centre boom catches the projections below the window and the
// moon gate. A swept shoulder has room to stay outside the face there.
// At the narrowest sills a real fade must still be continuous in time.
void shoulderOrbit(const World& world,CameraRig& rig){
    struct Spot {vec3 foot;float pitch;bool clear;};
    constexpr Spot spots[]={
        {{6,1,4.26f},-9,true},{{-4.884f,1.412f,-1.045f},-10,true},
        {{12.332f,1,-25.727f},-10,false},{{-6,1,25.56f},-9,false},
        {{12.0442f,1,-37.7862f},16.9878f,false},{{-11.548f,2.76f,-20.438f},-10,false}};
    Options opt;
    int transitions=0;
    float jump=0;
    for(auto& s:spots)for(int hz:{20,60,144})for(float aspect:{4.f/3,16.f/9,2.38f}){
        Camera c;c.jump(startView);c.perspective(world,true);
        c.eye=s.foot+up(eyeHeight);c.yaw=0;c.pitch=s.pitch;c.bodyYaw=30;
        auto prev=rig.evaluate(c,opt,0,aspect);
        for(int i=1;i<=5*hz;i++){
            c.yaw=72.f*i/hz;
            float time=float(i)/hz;
            auto lens=rig.evaluate(c,opt,time,aspect);
            if(s.clear)require(lens.actorOpacity>.999f,"lost actor under an open window");
            if(lens.actorOpacity>.5f)
                require(glm::distance(lens.view.eye,c.eye-up(.07f))>.286f,"camera clipping the head");
            if(lens.actorOpacity>.01f&&lens.actorOpacity<.99f)++transitions;
            float delta=std::abs(lens.actorOpacity-prev.actorOpacity);
            require(delta*hz<12.2f,"abrupt fade on a slow orbit");
            if(hz==60)jump=std::max(jump,delta);
            require(glm::distance(lens.view.eye,prev.view.eye)*hz<8.4f,"shoulder jumped at a sill");
            require(lens.view.yaw==c.yaw&&c.bodyYaw==30,"boom changed the player's heading");
            if(i%7==1){
                auto again=rig.evaluate(c,opt,time,aspect);
                require(glm::distance(lens.view.eye,again.view.eye)<.00002f&&
                        near(lens.actorOpacity,again.actorOpacity),"extra draw advanced shoulder fade");
            }
            prev=lens;
        }
    }
    require(transitions>100&&jump<.18f,"lost the fade transition");
    std::cout<<transitions<<" partial orbit samples, peak opacity change at 60 Hz "<<jump<<"\n";
}
// Run diagonally through an open doorway, swing the view around a
// post and then reverse. The head passes the jamb before the boom can.
void cornerTravel(World& world,CameraRig& rig){
    struct Route {vec3 foot;float yaw,turn;bool sprint;};
    constexpr Route routes[]={
        {{5.778111f,1,-18.611174f},101.57608f,1.22f,true},
        {{10.1461325f,1.158f,-22.548851f},-31.306686f,-.86f,true},
        {{-4.474744f,1,-19.126535f},-100.794197f,-1.22f,true},
        {{-12.0608749f,1,29.3382263f},-164.702957f,-0.86f,true},
        {{6.300385f,1,30.8731537f},-41.215378f,1.22f,false},
        {{-6.6582479f,1.057876f,13.7502594f},-37.991287f,-.86f,true},
        {{9.4011316f,1.920827f,-4.171751f},-143.926071f,-0.5f,true},
        {{4.8278542f,1,-40.4791222f},79.665222f,-1.22f,true},
        {{-8.1768312f,1.152927f,-16.0428219f},-75.530235f,-1.22f,true},
        {{10.2178154f,1.158f,20.9141846f},-148.097565f,0.86f,true},
        {{-11.5323296f,1.158f,-43.7907906f},-176.946899f,-0.5f,true},
        {{8.4929352f,1.158f,-14.2409363f},-35.373108f,-0.86f,true},
        {{11.993294f,1.158f,-5.872387f},-106.809486f,-.50f,true},
        {{11.970819f,1.158f,-41.492855f},-112.023384f,-1.22f,true},
        {{4.0816412f,1,17.8289604f},4.169098f,-1.22f,true},
        {{-5.1796122f,1,30.2839813f},-126.835121f,-0.86f,true},
        {{-5.9286718f,1.717185f,43.6791611f},175.105621f,-1.22f,true},
        {{-11.7384491f,1.158f,-43.7644196f},-151.331345f,-0.86f,false},
        {{5.2656741f,1,-3.548527f},17.350388f,1.22f,true},
        {{-7.8646221f,1.040791f,-11.40024f},57.014114f,-.86f,true},
        {{4.872986f,1,3.6829951f},-28.299408f,-.86f,false},
        {{7.428833f,1.158f,-14.2904148f},-17.291687f,-0.86f,true}};
    const auto saved=world.doors;
    for(auto& d:world.doors){d.opening=true;d.progress=1;}
    Options opt;
    float peak=0,fade=0,flash=0,repeat=0,rest=0;
    for(const auto& r:routes)for(int hz:{20,30,60,90,144}){
        float dt=1.f/hz,aspect=hz==30?2.38f:hz==90?4.f/3:16.f/9;
        Camera c;
        c.thirdPerson=true;c.eye=r.foot+up(eyeHeight);c.pitch=-10;
        c.followDistance=3.1f;c.yaw=c.bodyYaw=r.yaw;
        WalkInput input;
        Lens last=rig.evaluate(c,opt,0,aspect);
        float before=last.actorOpacity;
        for(int i=1;i<=5*hz;i++){
            float t=i*dt;
            c.yaw=r.yaw+87.f*r.turn*glm::smoothstep(.17f,2.17f,t);
            c.pitch=-10.f+7.f*sinf(2.8f*std::min(t,2.3f));
            vec2 cmd=i<.78f*hz?vec2(0,1):i<1.4f*hz?vec2(.75f,.6f):i<2.05f*hz?vec2(.24f,-1.f):vec2(0);
            input.move(world,c,cmd,2.15f,r.sprint,false,dt,false);
            Lens lens=rig.evaluate(c,opt,t,aspect);
            float d=glm::distance(lens.view.eye,last.view.eye)*hz;
            require(!lens.cut&&lens.view.yaw==c.yaw,"corner redirected the player");
            require(std::isfinite(d)&&lens.actorOpacity>=0&&lens.actorOpacity<=1,"invalid lens");
            require(std::abs(lens.actorOpacity-last.actorOpacity)*hz<12.6f,
                    "fast reverse skipped the fade");
            peak=std::max(peak,d);
            if(i>4*hz){
                rest=std::max(rest,d);
                if(lens.arm<.10f){
                    vec3 right=glm::normalize(glm::cross(lens.view.forward(),up(1)));
                    require(std::abs(glm::dot(lens.view.eye-c.eye,right))<.119f,
                            "collapsed arm pinned to the side of a pillar");
                }
                require(std::abs(lens.actorOpacity-last.actorOpacity)<.003f,"flicker after release");
            }
            if(hz==60){
                fade=std::max(fade,std::abs(lens.actorOpacity-last.actorOpacity));
                flash=std::max(flash,std::min(before,lens.actorOpacity)-last.actorOpacity);
            }
            if(i%11==1){
                auto again=rig.evaluate(c,opt,t,aspect);
                repeat=std::max({repeat,glm::distance(lens.view.eye,again.view.eye),
                                 std::abs(lens.actorOpacity-again.actorOpacity)});
            }
            before=last.actorOpacity;
            last=lens;
        }
    }
    world.doors=saved;
    std::cout<<"moving eye "<<peak<<" m/s, peak fade at 60 Hz "<<fade
             <<", flash "<<flash<<", repeat "<<repeat<<", resting eye "<<rest<<" m/s\n";
    require(rest<.003f,"camera still moving after release");
    require(peak<12.4f,"camera skipped through a door frame");
    require(fade<.25f&&flash<.07f,"actor flashed at a pillar");
    require(repeat<.00002f,"extra draw advanced the camera at a corner");
}
// Real obstructions which used to feed the clipped shoulder lift back
// into the next frame: a deep window sill, a stair beam and a lintel.
void still(const World& w,CameraRig& rig){
    struct Spot{vec3 foot;float yaw,pitch;};
    constexpr Spot spots[]={
        {{12.0442f,1,-37.7862f},123.873f,16.9878f},
        {{-10.361f,2.22049f,23.2184f},31.287f,-18.2901f},
        {{11.8074f,1,9.68809f},102.34f,-20.476f}};
    float worst=0;
    int count=0;
    for(auto& p:spots)for(int rate:{20,60,144})for(float aspect:{4.f/3,16.f/9,2.388f}){
        Camera c;
        Options opt;
        c.eye=p.foot+up(eyeHeight);
        c.yaw=p.yaw;c.pitch=p.pitch;
        rig.evaluate(c,opt,0,aspect);
        c.perspective(w,true);
        auto prev=rig.evaluate(c,opt,1.f/rate,aspect);
        require(prev.cut&&!prev.relocated,"unexpected cut type at sill");
        for(int i=2;i<=rate*3;i++){
            auto frame=rig.evaluate(c,opt,float(i)/rate,aspect);
            if(i>2*rate){
                worst=std::max(worst,glm::distance(prev.view.eye,frame.view.eye));
                require(near(prev.actorOpacity,frame.actorOpacity)&&near(prev.view.fov,frame.view.fov),
                        "stationary shoulder changed opacity or field of view");
                ++count;
            }
            prev=frame;
        }
        c.perspective(w,false);
        auto eye=rig.evaluate(c,opt,3.f+1.f/rate,aspect);
        require(eye.cut&&eye.view.eye==c.eye,"sill moved first-person camera");
    }
    std::cout<<count<<" frames at rest, maximum jitter "<<worst<<" m\n";
    require(worst<.00002f,"camera oscillated at a fixed angle");
    // Alternate between adjacent sub-degree look samples, as a stick can
    // do at rest. Keep the view responsive without pumping the camera arm.
    for(auto& p:std::array<Spot,3>{{
        {{11.4188f,1,28.1392f},31.5036f,.130791f},
        {{-10.0917f,1.158f,-34.0799f},154.584f,17.7433f},
        {{-8.03577f,1.158f,-33.1446f},76.5635f,-5.84957f}}}){
        Camera c;
        c.thirdPerson=true;
        c.eye=p.foot+up(eyeHeight);
        Options opt;
        opt.style=2;
        Lens prev;
        for(int i=0;i<180;i++){
            float s=i&1?1.f:-1.f;
            c.yaw=p.yaw+s*.045f;c.pitch=p.pitch+s*.021f;
            auto frame=rig.evaluate(c,opt,i/60.f,1.78f);
            auto repeated=rig.evaluate(c,opt,i/60.f,1.78f);
            require(near(frame.view.yaw,c.yaw),"orbit filtered the look control");
            require(glm::distance(frame.view.eye,repeated.view.eye)<.00002f,
                    "repeated orbit sample shifted the eye");
            if(i>90)require(glm::distance(frame.view.eye,prev.view.eye)<.005f,
                            "small look reversal pumped the boom");
            prev=frame;
        }
    }
    // At shallow approaches to narrow door frames, the protective
    // margin can touch the trim before the near plane itself does.
    for(auto& p:std::array<Spot,4>{{
        {{7.98283f,1,-18.0114f},76.28f,3.50136f},
        {{12.9548f,1.158f,-21.6399f},331.302f,-11.4867f},
        {{-12.9838f,1.11853f,-41.3784f},126.06f,-14.6385f},
        {{-8.04653f,1,37.2024f},-44.216f,20.24f}}}){
        Camera c;
        c.thirdPerson=true;
        c.eye=p.foot+up(eyeHeight);
        c.yaw=c.bodyYaw=p.yaw;c.pitch=p.pitch;
        Options opt;
        auto prev=rig.evaluate(c,opt,0,16.f/9).view.eye;
        for(int i=1;i<=125;i++){
            c.move(w,{0,0,1},.044f);
            auto eye=rig.evaluate(c,opt,i/60.f,16.f/9).view.eye;
            require(glm::distance(eye,prev)<.2f,"lens jumped at a door frame");
            prev=eye;
        }
    }
}

void watchRiver(const World& w,CameraRig& rig){
    Options opt;
    float maxArm=0,maxRelative=0,lowest=10;
    int count=0;
    for(float aspect:{4.f/3,16.f/9,2.388f}){
        Camera c;
        RiverReel reel;
        vec3 last{};
        Lens prev;
        int eyes=0,swim=0,ford=0;
        for(int i=0;i<riverSeconds*60;i++){
            float t=float(i)/60;
            reel.seek(c,w,opt.air,t);
            auto shot=rig.evaluate(c,opt,t,aspect);
            require(shot.arm>=0&&std::isfinite(glm::length(shot.view.eye)),"invalid lens at waterline");
            if(c.traverse.swimming()){
                if(!c.following()){
                    ++eyes;
                    require(shot.view.eye==c.eye,"first-person swimming changed the navigation eye");
                }else{
                    ++swim;
                    require(shot.arm>.74f,"water entry collapsed the boom");
                }
            }
            if(c.traverse.wading())++ford;
            lowest=std::min(lowest,shot.view.eye.y);
            if(!shot.cut){
                float step=glm::distance(shot.view.eye-c.eye,prev.view.eye-last);
                maxRelative=std::max(maxRelative,step);
                maxArm=std::max(maxArm,std::abs(shot.arm-prev.arm));
                require(std::abs(shot.view.pitch-prev.view.pitch)<2.7f,"pitch popped at waterline");
                ++count;
            }
            prev=shot;last=c.eye;
        }
        require(eyes>100&&swim>600&&ford>12,"river take missed a locomotion phase");
    }
    std::cout<<count<<" continuous river frames, max boom step "<<maxArm
             <<" m, relative motion "<<maxRelative<<" m, minimum eye height "<<lowest<<" m\n";
    require(lowest>.265f&&maxArm<.16f&&maxRelative<.19f,"camera snapped or submerged on river take");

    // Follow both directions under all three bridges, looking up and
    // down. Test the real rendered lens position against each soffit.
    for(float side:{-1.f,1.f})for(float pitch:{-32.f,28.f})for(int rate:{30,120}){
        Camera c;
        c.thirdPerson=true;c.pitch=pitch;c.yaw=side>0?180.f:0.f;
        c.traverse.phase=Traverse::Swim;
        c.traverse.immersion=floatDepth;
        vec3 prev{};
        for(int i=0;i<=rate*26;i++){
            float t=float(i)/rate;
            c.eye={0,eyeHeight-floatDepth,side*(t-13.f)*2.8f};
            auto shot=rig.evaluate(c,opt,t,16.f/9);
            auto p=shot.view.eye;
            require(p.y>.28f&&p.y+.068f<underpass({p.x,p.z}),"swimming camera crossed bridge or water");
            require(shot.arm>2.3f,"boom pulled through swimmer at a low bridge");
            if(i)require(glm::distance(p,prev)*rate<7.4f,"boom snapped under a bridge");
            prev=p;
        }
    }
    // Skim alongside the hull with a low camera at all seven landings.
    // Follow the exposed shelf even where it rises above swimming depth.
    int skim=0;
    for(auto pier:piers)for(float sign:{-1.f,1.f}){
        Camera c;
        c.thirdPerson=true;c.pitch=28;c.yaw=(sign>0?180.f:0)+pier.side*sign*19.f;
        c.boat.center=pier.berth();
        c.traverse.phase=Traverse::Swim;
        c.traverse.immersion=floatDepth;
        vec3 prev{};
        for(int i=0;i<=240;i++){
            vec2 pos{pier.side*1.11f,pier.z+sign*(i-120)*.047f};
            if(!waterClear(w,c.boat,pos,.185f)){++c.relocation;continue;}
            float d=std::min(floatDepth,-waterBed(pos));
            c.eye={pos.x,eyeHeight-d,pos.y};
            c.traverse.immersion=d;c.traverse.phase=d>=swimStart?Traverse::Swim:Traverse::Walk;
            auto shot=rig.evaluate(c,opt,i/60.f,16.f/9);
            auto p=shot.view.eye;
            require(p.y>canoeTop(c.boat,{p.x,p.z},.074f)+.074f,"swimmer lens entered a moored hull");
            if(!shot.cut){
                ++skim;
                require(glm::distance(p,prev)<.14f,"lens snapped on a shallow shelf by a skiff");
            }
            prev=p;
        }
    }
    require(skim>3000,"insufficient camera coverage beside the moored skiff");
}
void stepHeight(){
    World w;
    CameraRig rig(w);
    Options opt;
    int moving=0;
    float peak=0;
    for(bool third:{false,true})for(float rise:{.22f,-.22f})for(int hz:{20,60,144}){
        Camera c;
        c.thirdPerson=third;
        c.eye={0,lane+eyeHeight,0};
        float dt=1.f/hz;
        auto prev=rig.evaluate(c,opt,0,16.f/9);
        float y=prev.view.eye.y;
        c.eye.y+=rise;
        float anchor=c.eye.y;
        for(int k=1;k<=hz/2;k++){
            c.eye.z-=2.15f*dt;
            auto frame=rig.evaluate(c,opt,dt*k,16.f/9);
            float d=frame.view.eye.y-prev.view.eye.y;
            require(d*rise>=-.00001f&&std::abs(d)<3.67f*dt,"step snapped the lens");
            require(c.eye.y==anchor&&frame.view.eye.x==prev.view.eye.x,"step changed navigation");
            peak=std::max(peak,std::abs(d));
            prev=frame;
            ++moving;
        }
        require(near(prev.view.eye.y,y+rise),"step delay did not settle");
        c.eye.y-=rise;
        auto reverse=rig.evaluate(c,opt,.5f+dt,16.f/9);
        require(std::abs(reverse.view.eye.y-y)>.03f,"missed opposite step");
        c.perspective(w,!third);
        auto cut=rig.evaluate(c,opt,.5f+dt*2,16.f/9);
        require(cut.cut&&(!third||cut.view.eye==c.eye),"step leaked through a cut");
    }
    // The landing can pass under a beam. Do not carry the previous eye
    // height through the timber, even when the entire drop is one frame.
    World door;
    door.box({0,lane+eyeHeight+.162f,0},{2,.11f,.18f},vec3(1),Wood);
    CameraRig low(door);
    Camera c;
    c.eye={0,lane+eyeHeight+.2f,.32f};
    low.evaluate(c,opt,0,1.78f);
    c.eye={0,lane+eyeHeight,0};
    auto frame=low.evaluate(c,opt,1.f/60,1.78f);
    require(frame.view.eye.y<=c.eye.y+.04f,"step delay hit a beam");
    std::cout<<moving<<" tread frames, largest vertical step "<<peak<<" m\n";
}

void passages(const World& w,CameraRig& rig){
    // Walk past a lintel, cross the bridge facing its post, turn through
    // an alley, then let go of the quay while looking down the river.
    enum Exit { Street, Release, ClimbDown, ClimbOver };
    struct Route {vec3 start;float yaw,direction,turn;Exit exit=Street;};
    Options opt;
    int count=0;
    float peak=0;
    auto advance=[&](Camera& c,WalkInput& stride,TraverseInput in,float dt){
        if(in.grip)stride.reset();
        vec3 before=c.eye;
        TravelEvent event{};
        if(traverse(c,w,opt.air,in,dt,event))stride.reset();
        else{
            stride.move(w,c,in.axis,2.15f,in.sprint,false,dt,true,true);
            trackFoot(c,w,before,dt);
            if(c.traverse.controlling())stride.reset();
        }
    };
    for(int hz:{20,24,30,60,120,144})for(auto r:std::array<Route,6>{{
        {{-4.024080f,3.36f,47.476223f},-90.f,0.f,-1.f},
        {{3.128333f,1.392359f,-27.025524f},0.f,-90.f,1.f},
        {{-13.334750f,1,18.595547f},90.f,180.f,-1.f},
        {{-1.987450f,-floatDepth,-32.008286f},-53.2711f,-90.f,1.f,Release},
        {{-1.987450f,-floatDepth,-32.008286f},-53.2711f,-90.f,1.f,ClimbDown},
        {{-1.987450f,-floatDepth,-32.008286f},-53.2711f,-90.f,1.f,ClimbOver}}}){
        Camera c;
        WalkInput stride;
        c.eye=r.start+up(eyeHeight);
        c.yaw=r.yaw;c.bodyYaw=r.direction;c.pitch=-4.f;
        c.thirdPerson=true;
        bool wet=r.start.y<0;
        if(wet){
            c.traverse.phase=Traverse::Swim;
            c.traverse.immersion=floatDepth;
            c.traverse.waterDepth=-waterBed({r.start.x,r.start.z});
        }
        float dt=1.f/hz;
        Lens last=rig.evaluate(c,opt,0,16.f/9);
        bool grip=false,held=false,released=false,above=false;
        for(int k=0;k<7*hz;k++){
            float t=k*dt;
            c.yaw=r.yaw+r.turn*(82.f*glm::smoothstep(1.13f,2.24f,t)-125.f*glm::smoothstep(3.13f,4.85f,t));
            TraverseInput in;
            float angle=glm::radians(r.direction-c.yaw+(t>(wet?4.2f:3.29f)?180.f:0.f));
            if(t<=6)in.axis={sinf(angle),cosf(angle)};
            in.sprint=true;
            if(wet&&!grip&&c.traverse.inWater()&&c.traverse.nearby)in.grip=grip=true;
            // A climber can brace against the lower quay and go all
            // the way up the post. Exercise letting go early, climbing
            // down and crossing the cap to drop into the street.
            if(c.traverse.climbing()&&t<=4.2f){
                in.axis={0,1};
                if(r.exit==Release&&t>.93f){in.grip=true;in.axis={};}
                if(r.exit==ClimbDown&&t>1.13f)in.axis={0,-1};
            }
            held|=c.traverse.climbing();
            advance(c,stride,in,dt);
            released|=held&&c.traverse.inWater();
            above|=held&&c.feet().y>5.7f;
            auto frame=rig.evaluate(c,opt,(k+1)*dt,16.f/9);
            float speed=glm::distance(frame.view.eye,last.view.eye)*hz;
            peak=std::max(peak,speed);
            require(!frame.cut&&speed<12.f,"continuous camera jumped at a post or quay");
            for(float blend:{.5f,1.f}){
                vec3 p=glm::mix(last.view.eye,frame.view.eye,blend);
                require(std::abs(p.x-2.64f)>.106f||std::abs(p.z+26.28f)>.106f||
                        p.y<1.33f||p.y>4.94f,"lens passed through bridge post");
            }
            ++count;
            last=frame;
        }
        if(r.exit==Release||r.exit==ClimbDown)require(released,"missed the drop from the quay");
        if(r.exit==ClimbOver)require(above&&c.feet().y<1.3f,"missed the climb from the quay");
    }
    // The boom can pass through the vertical sheet of a waterfall,
    // but looking back upstream should never put it inside a pool.
    for(int hz:{20,60,144})for(float yaw:{90.f,-90.f,45.f}){
        vec2 start{-33.18f,-17.97f};
        Camera c;
        c.eye={start.x,w.terrainAt(start)+eyeHeight,start.y};
        c.yaw=yaw;c.pitch=-11;c.bodyYaw=90;c.thirdPerson=true;
        WalkInput stride;
        auto last=rig.evaluate(c,opt,0,16.f/9);
        float dt=1.f/hz;
        for(int i=0;i<12*hz;++i){
            float angle=glm::radians(90.f-yaw+(i>5*hz?180.f:0.f));
            TraverseInput in;in.axis={sinf(angle),cosf(angle)};
            advance(c,stride,in,dt);
            auto frame=rig.evaluate(c,opt,(i+1)*dt,16.f/9);
            vec3 q=frame.view.eye;
            float pool=w.springAt({q.x,q.z});
            require(pool<0||q.y>=pool-.01f||q.y<=pool-swimStop,"lens inside upstream pool");
            require(!frame.cut&&glm::distance(q,last.view.eye)*hz<10.5f,"lens jumped under timber bridge");
            last=frame;
            if(i==5*hz)require(c.eye.x> -27.2f,"did not reach lower pool");
        }
        require(c.eye.x< -33.17f,"did not return upstream");
    }
    // Climb behind two projecting flights of the pagoda stairs. The
    // reverse side of each tread passes close to the shoulder.
    Camera c;
    c.eye={-5.017314f,14.128972f+eyeHeight,-58.859730f};
    c.thirdPerson=true;c.pitch=-4;c.yaw=c.bodyYaw=197.54686f;
    WalkInput stride;
    constexpr float dt=1.f/60;
    auto prev=rig.evaluate(c,opt,0,16.f/9);
    bool gripping=false;
    float maxMove=0;
    int ticks=0;
    for(int k=0;k<300;k++){
        TraverseInput in;
        in.axis={0,1};
        if(!gripping&&c.traverse.nearby&&k>5)gripping=in.grip=true;
        advance(c,stride,in,dt);
        if(c.traverse.climbing())++ticks;
        auto frame=rig.evaluate(c,opt,(k+1)*dt,16.f/9);
        maxMove=std::max(maxMove,glm::distance(frame.view.eye,prev.view.eye));
        prev=frame;
    }
    std::cout<<count<<" passage frames, peak "<<peak<<" m/s, "<<ticks<<" tower climbing frames, max step "
             <<maxMove<<" m\n";
    require(ticks>200&&maxMove<.155f,"lens snapped under a pagoda stair");
}

void facets(){
    // The unused corner of a slanted gable's bounding rectangle extends
    // into a lane. Only the triangle itself should block the camera.
    World gable;
    gable.panel({-5,1.1f,1.8f},{1,1.1f,1.8f},{-5,4,1.8f},{-5,4,1.8f},vec3(1),BlueBrick);
    CameraRig wall(gable);
    Camera c;
    c.thirdPerson=true;c.eye=up(lane+eyeHeight);c.pitch=9;
    Options opt;
    require(near(wall.evaluate(c,opt,0,1.78f).arm,followDefault),"empty gable corner blocked sightline");
    c.eye.x=-3;
    require(wall.evaluate(c,opt,.02f,1.78f).arm<1.7f,"missed solid gable face");

    // At the mountain spring the actor may jump across the falling
    // water. Keep the rock behind it and the pool below it solid.
    World falls;
    falls.panel({-2,1,1},{2,1,1},{2,4,1},{-2,4,1},vec3(1),Spring);
    falls.box({0,2,2.65f},{4,4,.2f},vec3(1),Rock);
    CameraRig curtain(falls);
    c.eye.x=0;
    auto wet=curtain.evaluate(c,opt,0,1.78f);
    require(wet.arm>2.25f&&wet.arm<2.5f,"waterfall pinned the lens or hid the cliff");
    World pool;
    pool.panel({-3,1.8f,-3},{-3,1.8f,3},{3,1.8f,3},{3,1.8f,-3},vec3(1),Spring);
    CameraRig basin(pool);
    c.pitch=39.f;
    require(basin.evaluate(c,opt,0,1.78f).view.eye.y>1.88f,"camera entered the spring pool");

    World slope;
    land::quad(slope,{12,-1,0},{18,-1,0},{18,4,4},{12,4,4});
    CameraRig bank(slope);
    c.eye.x=15;
    c.pitch=9.f;
    auto shot=bank.evaluate(c,opt,0,1.78f);
    auto p=shot.view.eye;
    require(shot.arm>2&&shot.arm<2.62f&&p.y>slope.terrainAt({p.x,p.z})+.095f,
            "camera entered a grassy bank");
    // At a steep cut the shoulder starts inside the radius needed by
    // the lens. It may retreat from the bank but must not pass through.
    World cut;
    land::quad(cut,{15,0,-.03f},{19,0,-.03f},{19,5,.37f},{15,5,.37f});
    CameraRig bluff(cut);
    c.eye={17,eyeHeight+.375f,0};
    auto into=bluff.evaluate(c,opt,0,1.78f);
    auto lens=into.view.eye;
    require(lens.z<.07f&&lens.y>cut.terrainAt({lens.x,lens.z})+.064f,
            "near-vertical bank swallowed the camera");
    c.yaw=180;++c.relocation;
    require(bluff.evaluate(c,opt,.02f,1.78f).arm>3.f,"bank trapped an outward camera");

    // Approach and clear a square post from both sides of the orbit.
    World post;
    post.box({1.14f,2.5f,1.45f},{.28f,4,.28f},vec3(1),Wood);
    CameraRig orbit(post);
    for(int hz:{20,60,144}){
        c.eye=up(lane+eyeHeight);++c.relocation;
        vec3 prev{};
        float low=c.followDistance;
        for(int i=0;i<hz*3;i++){
            c.yaw=-42.f+48.f*cosf(2.35f*i/hz);
            auto frame=orbit.evaluate(c,opt,float(i)/hz,16.f/9);
            auto q=frame.view.eye;
            if(i)require(glm::distance(q,prev)*hz<8.1f,"camera jumped while turning past a post");
            require(std::abs(q.x-1.14f)>.208f||std::abs(q.z-1.45f)>.208f,"lens cut into a post");
            low=std::min(low,frame.arm);
            prev=q;
        }
        require(low<1.88f,"orbit missed the post");
    }
}

void ridges(const World& w,CameraRig& rig){
    // Start at playable ground heights and look uphill in all directions,
    // including across the seams between the lane, terraces and grass.
    Options opt;
    int count=0;
    for(float x=-57.75f;x<30.f;x+=3.625f)for(float z=-64.75f;z<65.f;z+=3.625f){
        float y=w.terrainAt({x,z});
        if(y<.1f||!w.canStand({x,z},y))continue;
        Camera c;
        c.thirdPerson=true;
        c.eye={x,y+eyeHeight,z};
        c.pitch=39.f;
        for(int i=0;i<24;i++){
            c.yaw=i*15.f;
            auto p=rig.evaluate(c,opt,i/30.f,16.f/9).view.eye;
            require(p.y>w.terrainAt({p.x,p.z})+.075f,"look uphill clipped through terrain");
            ++count;
        }
    }
    require(count>6200,"insufficient hill camera coverage");
    // Cross the slope below the raised tea walk in both directions.
    // At the blind side of the rail the boom is less than one metre
    // long. Track the projected top and soles, including the lens shift.
    for(int hz:{20,24,30,48,60,120,144})for(bool reverse:{false,true})for(float fov:{61.f,74.f}){
        Camera c;c.jump(startView);c.perspective(w,true);
        c.pitch=-12;c.yaw=.0375f;c.bodyYaw=reverse?90:-90;
        c.followDistance=2.94f;c.fov=fov;
        float previous=0;
        for(int i=0;i<=3*hz;++i){
            float t=float(i)/hz;
            float x=glm::mix(-26.574f,-31.f,reverse?1.f-t/3.f:t/3.f);
            c.eye={x,w.terrainAt({x,-29.68f})+eyeHeight,-29.68f};
            Lens frame=rig.evaluate(c,opt,t,16.f/9);
            auto& view=frame.view;
            mat4 vp=frame.projection(16.f/9,.075f,220.f)*glm::lookAt(view.eye,view.eye+view.forward(),up(1));
            vec4 sole=vp*vec4(c.feet(),1),crown=vp*vec4(c.feet()+up(1.86f*travelerScale),1);
            require(sole.w>0&&crown.w>0&&sole.y>=-sole.w&&crown.y<=crown.w,"hill framing lost head or feet");
            require(view.yaw==c.yaw&&frame.actorOpacity>.99f,"hill camera changed heading or opacity");
            if(i)require(hz*std::abs(view.pitch-previous)<62,"hill framing snapped");
            previous=view.pitch;
        }
    }
}
void inTown(){
    World w;w.build();
    CameraRig rig(w);
    stepHeight();
    passages(w,rig);
    facets();
    still(w,rig);
    shoulderOrbit(w,rig);
    cornerTravel(w,rig);
    watchRiver(w,rig);
    ridges(w,rig);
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
            require(!c.fly&&c.following()&&c.eye.x==pos.x&&c.eye.z==pos.z,"changed flight coordinates");
            TravelEvent event{};
            for(int k=0;k<360&&c.traverse.flying();k++)traverse(c,w,opt.air,{},1.f/60,event);
            require(!c.traverse.flying()&&
                    (c.traverse.inWater()||c.traverse.perched||w.canStand({c.eye.x,c.eye.z},c.feet().y)),
                    "no landing under the flight camera");
            pos=c.eye;
        }
        if(!c.traverse.inWater()){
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
        }else{
            c.inspect();
            require(!c.inspecting&&c.eye==pos,"inspection displaced swimmer");
        }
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
    // Sprint toward the shelves. A future eye ray inside the books
    // should not pull the camera forward when the body stops outside.
    for(int hz:{20,60,120}){
        Camera visitor;visitor.jump(startView);
        visitor.eye={5.08f,lane+eyeHeight,18.8f};
        visitor.perspective(w,true);visitor.yaw=45;visitor.bodyYaw=90;
        visitor.pitch=-12;visitor.followDistance=2.94f;
        WalkInput input;
        for(int i=0;i<hz*2;++i){
            float t=float(i)/hz;
            input.move(w,visitor,t<.32f?vec2{}:vec2(1,1),2.15f,true,false,1.f/hz,true,true);
            Lens frame=rig.evaluate(visitor,Options{},t,16.f/9);
            if(t>.72f)require(frame.arm>2.31f&&frame.actorOpacity>.99f,"false camera pull at the shelves");
        }
        require(visitor.eye.x>7&&visitor.eye.x<7.16f,"bookcase approach changed");
    }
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
