#include "gamepad.hpp"
#include "walk_input.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace zh;
namespace {
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
vec2 flat(vec3 p){return {p.x,p.z};}
Camera start(float yaw=0.f){
    Camera c;c.eye={10.f,lane+eyeHeight,12.f};c.yaw=c.bodyYaw=yaw;return c;
}

int id=-1,queries=0;
GLFWgamepadstate sample{};
int readPad(int slot,GLFWgamepadstate* output){
    ++queries;
    if(id!=slot)return GLFW_FALSE;
    *output=sample;
    return GLFW_TRUE;
}
void gamepad(){
    Gamepad pad;
    auto frame=[&]{pad.poll(true,1.f/60,readPad);};
    auto released=[&]{
        return !pad.ready&&pad.move==vec2{}&&pad.look==vec2{}&&
               !pad.pressed(GLFW_GAMEPAD_BUTTON_START)&&!pad.held(GLFW_GAMEPAD_BUTTON_START)&&
               !pad.leftTrigger&&!pad.rightTrigger;
    };
    for(int i=0;i<60;i++)frame();
    require(released()&&!pad.connected&&queries<=4*(GLFW_JOYSTICK_LAST+1),"rescan every frame");
    id=GLFW_JOYSTICK_5;
    auto& a=sample.axes;
    auto& menu=sample.buttons[GLFW_GAMEPAD_BUTTON_START];
    menu=GLFW_PRESS;
    a[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=-1;
    a[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]=-1;
    for(int i=0;i<35;i++)frame();
    require(pad.connected&&released(),"held button on connection");
    menu=GLFW_RELEASE;
    a[GLFW_GAMEPAD_AXIS_LEFT_Y]=-.94f;frame();
    require(released(),"held stick on connection");
    a[GLFW_GAMEPAD_AXIS_LEFT_Y]=-.09f;
    a[GLFW_GAMEPAD_AXIS_LEFT_X]=.08f;
    a[GLFW_GAMEPAD_AXIS_RIGHT_Y]=.14f;frame();
    require(pad.ready&&pad.move==vec2{}&&pad.look==vec2{},"centre drift");
    float previous=0;
    for(int i=0;i<=100;i++){
        a[GLFW_GAMEPAD_AXIS_LEFT_X]=.006f*i;
        a[GLFW_GAMEPAD_AXIS_LEFT_Y]=-.008f*i;frame();
        float len=glm::length(pad.move);
        require(len>=previous-.000001f&&len<=1.00001f,"non-monotonic radial response");
        require(std::abs(4*pad.move.x-3*pad.move.y)<.0001f,"stick angle changed");
        previous=len;
    }
    a[GLFW_GAMEPAD_AXIS_RIGHT_X]=1;
    a[GLFW_GAMEPAD_AXIS_RIGHT_Y]=-1;
    a[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]=1;
    int before=queries;
    menu=GLFW_PRESS;frame();
    require(queries==before+1&&pad.pressed(GLFW_GAMEPAD_BUTTON_START)&&pad.held(GLFW_GAMEPAD_BUTTON_START),
            "missed gamepad press");
    require(pad.look.x>.70f&&pad.look.y>.70f&&glm::length(pad.look)<=1.00001f&&
            pad.rightTrigger>.99f&&!pad.leftTrigger,"look stick or trigger");
    frame();
    require(!pad.pressed(GLFW_GAMEPAD_BUTTON_START)&&pad.held(GLFW_GAMEPAD_BUTTON_START),
            "repeated gamepad press");
    pad.poll(false,1.f/60,readPad);require(released(),"retained input on focus loss");
    frame();require(released(),"pressed on focus return");
    sample={};frame();
    require(pad.ready&&!pad.rightTrigger&&!pad.leftTrigger,"unmapped trigger became a half press");
    menu=GLFW_PRESS;frame();
    id=-1;frame();
    require(!pad.connected&&released(),"disconnected pad retained movement");
    id=GLFW_JOYSTICK_1;frame();
    require(pad.connected&&released(),"held buttons on replacement device");
    menu=GLFW_RELEASE;
    auto& left=a[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER];
    auto& right=a[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER];
    left=1;right=-1;frame();
    require(pad.ready&&!pad.leftTrigger&&!pad.rightTrigger,"held trigger on replacement device");
    right=1;frame();
    require(!pad.leftTrigger&&pad.rightTrigger>.99f,"unreleased trigger disabled the other one");
    right=left=-1;frame();
    left=1;frame();
    require(pad.leftTrigger>.99f&&!pad.rightTrigger,"released trigger still disabled");
    pad.accept(nullptr);
    require(!pad.connected&&released(),"trigger survived unplugging");
}

constexpr float pace=2.15f;
void trajectories(){
    World room;
    for(int rate:{20,24,30,60,120,144,240})for(bool third:{false,true}){
        float dt=1.f/rate;
        for(bool smooth:{false,true})for(float amount:{.35f,1.f}){
            Camera c=start(28);c.thirdPerson=third;
            c.pitch=third?-48.f:80.f;
            WalkInput input;
            vec2 axis=amount<1?vec2{0,amount}:vec2{1,1};
            auto origin=c.eye;
            for(int i=0;i<rate*2;i++)input.move(room,c,axis,pace,false,false,dt,smooth);
            float expected=amount*pace*(2.f-.0475f*amount);
            require(std::abs(glm::distance(origin,c.eye)-expected)<.0015f,"axis length applied twice or sprint on diagonal");
            auto stop=c.eye;
            input.move(room,c,{},pace,false,false,dt,smooth);
            require(stop==c.eye&&c.yaw==28&&c.pitch==(third?-48.f:80.f),"view moved or coasting after release");
            // Reuse the same controller after a stop. A new camera heading
            // must take effect immediately with no leftover lateral velocity.
            c.yaw=90;
            for(int i=0;i<rate;i++)input.move(room,c,{0,1},pace,false,false,dt,smooth);
            require(std::abs(c.eye.x-stop.x-pace*.9525f)<.001f&&std::abs(c.eye.z-stop.z)<.0001f,
                    "heading or acceleration retained after release");
            c.yaw=180;
            auto beforeTurn=c.eye;
            input.move(room,c,{0,1},pace,false,false,dt,smooth);
            require(std::abs(c.eye.z-beforeTurn.z-pace*dt)<.0001f&&c.eye.x==beforeTurn.x&&c.yaw==180,
                    "steering fought a camera turn");
        }
        for(auto turn:{vec2{1,0},vec2{0,-1}}){
            Camera c=start();c.thirdPerson=third;
            WalkInput input;
            auto go=[&](vec2 axis){input.move(room,c,axis,pace,false,false,dt,true);};
            for(int i=0;i<rate;i++)go({0,1});
            vec3 entry=c.eye;
            float overrun=0;
            for(int i=0;i<rate;i++){
                auto prev=c.eye;
                go(turn);
                overrun=std::max(overrun,entry.z-c.eye.z);
                require(glm::distance(prev,c.eye)*rate<pace+.002f,"speed spike on turn");
                if(!i)require(c.eye.z<entry.z,"instant direction snap");
            }
            if(turn.x){
                require(std::abs(overrun-.0613f)<.002f&&std::abs(c.eye.x-entry.x-2.0479f)<.002f,
                        "corner too wide or slow");
            }else{
                require(overrun<.026f&&std::abs(c.eye.z-entry.z-1.9737f)<.002f,"turnaround did not brake");
            }
        }
        // A deep turn can integrate to less than one position ULP at
        // 240 Hz. Compare against the same turn at 20 Hz, including the
        // braking frame where the forward component changes sign.
        auto reverse=[&](int hz){
            Camera c=start();c.eye.z=20;
            WalkInput input;
            for(int i=0;i<hz;i++)input.move(room,c,{0,1},1.2f,false,false,1.f/hz,true);
            vec2 turn=radial(glm::radians(-75.f));
            for(int i=0;i<hz;i++)input.move(room,c,turn,1.2f,false,false,1.f/hz,true);
            return c.eye;
        };
        require(glm::distance(reverse(rate),reverse(20))<.001f,"low-speed turn depends on frame rate");
        Camera c=start();
        WalkInput input;
        for(int i=0;i<rate;i++)input.move(room,c,{0,1},pace,true,true,dt,true);
        require(std::abs(12.f-c.eye.z-.45f*pace*(1.f-.0475f*.45f))<.0015f,"fine movement");
        c.jump(startView);auto from=c.eye;
        input.move(room,c,{1,0},pace,true,false,dt,true);
        float first=.5f*(pace/.095f)*dt*dt;
        require(std::abs(glm::distance(c.eye,from)-first)<.0001f,"momentum retained across relocation");
    }
    Camera c=start();
    WalkInput input;
    for(int i=0;i<10;i++)input.move(room,c,{0,1},pace,false,false,.05f,false);
    vec3 turn=c.eye;
    input.move(room,c,{.12f,0},pace,false,false,.05f,false);
    require(c.eye.z==turn.z&&std::abs(c.eye.x-turn.x-.006f*pace)<.0001f,"rounding pointer destination");
}

void contact(){
    World room;
    room.barrier({11,1.95f,9},{11,2,.10f});
    for(int hz:{20,24,60,144})for(float sideways:{0.f,1.f}){
        Camera c=start();
        WalkInput input;
        float dt=1.f/hz,stop=9.05f+shoulderRadius;
        float sliding=0,lastSpeed=0;
        for(int i=0;i<2*hz;i++){
            auto prev=c.eye;
            input.move(room,c,{sideways,1},pace,true,false,dt,true);
            if(c.eye.z>stop+.0001f)lastSpeed=glm::distance(c.eye,prev)*hz;
            else if(!sideways)require((prev.z-c.eye.z)*hz<.5f*pace*1.72f,"rushed into wall");
            require(c.eye.z>=stop-.0001f,"tunneled through a wall");
            if(i>=hz)sliding+=c.eye.x-prev.x;
        }
        require(c.eye.z<stop+.0001f,"stopped short of contact");
        if(sideways){
            require(std::abs(sliding-pace*1.72f/std::sqrt(2.f))<.002f,"braking while sliding along a wall");
        }else{
            require(lastSpeed<.75f*pace*1.72f,"failed to brake on approach");
            vec3 stopPosition=c.eye;
            input.move(room,c,{1,0},pace,true,false,dt,true);
            require(std::abs(c.eye.x-stopPosition.x-.5f*(pace/.095f)*dt*dt)<.0001f,
                    "banked speed at a wall");
        }
    }
}

void glance(){
    // Sprint diagonally into a run of stone posts and out the far side.
    // Hold a straight tangent over the small recesses, then release it
    // as soon as there is room at the end of the rail.
    for(int rate:{20,30,60,144}){
        World w;
        w.barrier({12,1.85f,10.f},{5.f,1.7f,.115f});
        for(int i=0;i<9;++i)w.barrier({10.1f+.52f*i,1.78f,10.046f},{.125f,1.56f,.12f});
        Camera c=start(45);
        WalkInput input;
        float dt=1.f/rate,maxTurn=0,largest=0;
        int slides=0,steady=0;
        for(int i=0;i<rate*2;++i){
            float prior=c.bodyYaw;
            vec3 before=c.eye;
            input.move(w,c,{0,1},pace,true,false,dt,true);
            if(before.x>12.f&&before.x<14.f){
                float speed=(c.eye.x-before.x)*rate;
                require(std::abs(speed-pace*1.72f/std::sqrt(2.f))<.005f,
                        "post stole speed from the tangent");
                require(std::abs(c.eye.z-before.z)*rate<.012f,"weaving between posts");
                ++steady;
            }
            maxTurn=std::max(maxTurn,std::abs(std::remainder(c.bodyYaw-prior,360.f))*rate);
            largest=std::max(largest,c.bodyYaw);
            require(w.canStand(flat(c.eye),lane),"post collision missed");
            if(c.bodyYaw>74.f)++slides;
        }
        require(steady>rate/2&&slides>rate/5&&largest>80.f,"no stable tangential sprint");
        require(c.eye.z<9.98f,"did not clear the end post");
        require(maxTurn<340.f,"snapped into a different gait at a post");
        auto p=c.eye;
        input.move(w,c,{},pace,false,false,dt,true);
        require(c.eye==p,"could not stop after contact");
        input.move(w,c,{1,0},pace,false,false,dt,true);
        require(std::abs(c.bodyYaw-135.f)<.35f,"contact carried across a user turn");
    }
}

void alleySprints(const World& w){
    // Run toward both banks, brushing real rail returns, shop entrances
    // and tightly spaced lamp posts at both shallow and steep angles.
    // Do not release forward when blocked. This previously turned even
    // a sub-millimetre movement in a corner into a full body reversal.
    int cases=0;
    float peak=0;
    for(int hz:{20,60,144})for(int side:{-1,1})
        for(float off:{4.21f,4.93f,5.67f,6.43f,7.71f})for(int z=-43;z<45;z+=4){
            vec2 p{side*off,float(z)};
            float y=w.floorAt(p,lane);
            if(!w.canStand(p,y)||std::abs(y-lane)>.4f)continue;
            for(float yaw:{-65.f,-32.f,-9.f,9.f,32.f,65.f}){
                Camera c=start(yaw);
                c.eye={p.x,y+eyeHeight,p.y};
                c.thirdPerson=true;c.pitch=-8.f;
                WalkInput input;
                int idle=0;
                float distance=0;
                for(int frame=0;frame<2*hz;++frame){
                    vec3 previous=c.eye;
                    float heading=c.bodyYaw;
                    input.move(w,c,{0,1},2.15f,true,false,1.f/hz,true);
                    require(w.canStand(flat(c.eye),c.feet().y),"sprint penetrated a wall");
                    float step=glm::length(c.eye-previous);
                    float rate=std::abs(std::remainder(c.bodyYaw-heading,360.f))*hz;
                    peak=std::max(peak,rate);
                    require(rate<330.f,"uncommanded turn while running past a post");
                    distance+=step;
                    idle=step<.00001f?idle+1:0;
                    if(idle>8)break;
                }
                if(distance>=.1f)++cases;
            }
        }
    require(cases>2900,"missing bank approaches");
    std::cout<<cases<<" street sprints, peak contact turn "<<peak<<" deg/s\n";
}
void stairApproaches(const World& w){
    // The tea path turns off another flight's last tread. The approach
    // to the quay starts outside the width of the stairs.
    struct Entry {vec3 start,lower;float yaw,sign;};
    const Entry entries[]={
        {{-30.574f,7.96f,.15f},{-31.61f,7.96f,-1.31f},-15,1},
        {{-5.f,1.f,-36.58235f},{-2.33f,.23f,-39.f},45,-1}
    };
    for(int hz:{20,60,144})for(bool assist:{false,true}){
        for(auto entry:entries){
            auto run=w.stepAt(flat(entry.lower),entry.lower.y);
            require(run&&run->count>1,"missing corner staircase");
            Camera c=start(entry.yaw);
            c.eye=entry.start+up(eyeHeight);
            WalkInput input;
            float inside=-1;
            for(int i=0;i<2*hz&&inside<.43f;i++){
                vec3 before=c.eye;
                input.move(w,c,{0,1},3.4f,true,false,1.f/hz,assist,true);
                float s=run->local(flat(c.eye)).y;
                inside=entry.sign>0?s:run->count*run->run-s;
                require(std::abs(c.eye.y-before.y)*hz<3.5f*run->rise,"rushed the first rise");
                if(inside>0)
                    require(std::abs(glm::dot(flat(c.eye-before),run->forward))*hz<3.5f*run->run,
                            "skipped a tread on a diagonal entry");
            }
            require(inside>=.43f&&entry.sign*(c.feet().y-entry.start.y)>.14f,"missed the stair opening");
        }
        // A lateral pass across the pavilion entrance stays at street pace.
        auto run=w.stepAt({-7.773f,-11.573f},lane);
        require(run,"missing pavilion steps");
        vec2 side(-run->forward.y,run->forward.x);
        vec2 origin=flat(run->lower)-.44f*run->forward-1.65f*side;
        Camera c=start(glm::degrees(atan2f(side.x,-side.y)));
        c.eye={origin.x,lane+eyeHeight,origin.y};
        WalkInput input;
        for(int i=0;i<hz;i++)input.move(w,c,{0,1},pace,false,false,1.f/hz,assist,true);
        require(glm::distance(flat(c.eye),origin+side*(pace*.9525f))<.001f,"braked passing a staircase");
    }
}
void stairways(){
    World w;w.build();
    alleySprints(w);
    stairApproaches(w);
    int trials=0,samples=0;
    for(int hz:{20,24,60,144})for(bool sprint:{false,true})
        for(const auto& s:w.steps)if(s.count>1)for(float sign:{1.f,-1.f}){
            float top=s.run*s.count;
            // At the quay, start and finish on the dry boarding tread.
            float foot=s.lower.y<lane-.03f?.35f:-.23f;
            float from=sign>0?foot:top+.23f;
            vec2 startXZ=flat(s.lower)+from*s.forward;
            float y=w.floorAt(startXZ,s.height(from,true));
            require(w.canStand(startXZ,y),"invalid stair test start");
            Camera c=start();
            c.eye={startXZ.x,y+eyeHeight,startXZ.y};
            vec2 d=s.forward*sign;
            c.yaw=glm::degrees(atan2f(d.x,-d.y));
            WalkInput input;
            float along=from;
            float limit=s.rise/s.run>.50f?(sprint?2.10f:1.24f):(sprint?2.28f:1.47f);
            int n=0;
            while(sign>0?along<top:along>foot){
                auto prev=c.eye;
                input.move(w,c,{0,1},3.4f,sprint,false,1.f/hz,true);
                require(w.canStand(flat(c.eye),c.feet().y),"unsupported stair walk");
                float distance=glm::length(flat(c.eye-prev));
                if(along>0&&along<top){
                    require(distance*hz<limit+.003f,"stair speed spike");
                    // Even with the speed slider at maximum, a short
                    // quay stair must not turn into a series of skips.
                    require(distance*hz/s.run<(sprint?3.46f:2.58f),"skipped short treads");
                }
                require(std::abs(prev.y-c.eye.y)<.76f*distance+.002f,"sudden step up");
                along=s.local(flat(c.eye)).y;
                require(++n<hz*10,"stuck on a staircase");
            }
            ++trials;samples+=n;
        }
    require(trials>600,"missing staircases");
    std::cout<<trials<<" ascents and descents, "<<samples<<" movement samples\n";
}
}
int main(){
    try{
        gamepad();trajectories();contact();glance();stairways();
        std::cout<<"Keyboard, stick dead zones, reconnect, corners and collision response OK\n";
    }catch(const std::exception& ex){
        std::cerr<<ex.what()<<"\n";return 1;
    }
}
