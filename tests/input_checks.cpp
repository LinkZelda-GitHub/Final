#include "controls.hpp"
#include <glad/gl.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

// Deliver events to the project's statically linked GLFW 3.3.8 event handlers.
// No system-wide input is generated. The default hidden test simulates focus.
extern "C" {
void _glfwInputWindowFocus(GLFWwindow*,int);
void _glfwInputKey(GLFWwindow*,int,int,int,int);
void _glfwInputCursorPos(GLFWwindow*,double,double);
void _glfwInputMouseClick(GLFWwindow*,int,int,int);
void _glfwInputScroll(GLFWwindow*,double,double);
}
using namespace zh;
namespace {
void require(bool ok,const char* text){
    if(!ok)throw std::runtime_error(text);
}
bool near(float a,float b){return std::abs(a-b)<.002f;}
void exercise(GLFWwindow* win,bool visible){
    World world;world.build();
    App app;
    Camera& cam=app.camera;
    cam.jump(startView);
    Renderer renderer(world);
    Controls controls;controls.attach(win);
    setupUI(win);
    auto draw=[&]{
        int width,height;glfwGetFramebufferSize(win,&width,&height);
        renderer.draw(cam,app.clock,app.options,app.time,width,height);
        drawUI(app,world,renderer.triangles());
        require(glGetError()==GL_NO_ERROR,"OpenGL state after HUD");
    };
    auto step=[&](float dt=1.f/60){
        controls.update(win,app,world,dt);
        app.time+=dt;app.clock.tick(dt);app.options.air.tick(dt);
        // Consume ImGui's event queue every frame, just as the live loop does.
        drawUI(app,world,renderer.triangles());
        controls.syncCursor(win,app);
    };
    auto key=[&](int k,int state){_glfwInputKey(win,k,glfwGetKeyScancode(k),state,0);};
    auto tap=[&](int k){key(k,GLFW_PRESS);key(k,GLFW_RELEASE);step();};
    auto mouse=[&](float dx,float dy){
        double x,y;glfwGetCursorPos(win,&x,&y);
        _glfwInputCursorPos(win,x+dx,y+dy);
    };
    auto grab=[&]{return glfwGetInputMode(win,GLFW_CURSOR)==GLFW_CURSOR_DISABLED;};
    draw();glFinish();
    if(visible){
        controls.show(win,app);
        glfwSwapBuffers(win);
        glfwPollEvents();
        require(glfwGetWindowAttrib(win,GLFW_FOCUSED),"OS did not focus the new window");
    }else{
        _glfwInputWindowFocus(win,GLFW_TRUE);
        controls.syncCursor(win,app);
    }
    require(app.focused&&grab(),"cursor not ready on first frame");
    float yaw=cam.yaw,pitch=cam.pitch;
    mouse(100,-50);step();
    require(near(cam.yaw,yaw+6)&&near(cam.pitch,pitch+3),"first mouse delta");
    draw();
    std::cout<<"Initial focus, capture, first mouse delta OK (raw "
             <<glfwGetInputMode(win,GLFW_RAW_MOUSE_MOTION)<<")\n";
    if(!visible){
        yaw=cam.yaw;
        tap(GLFW_KEY_TAB);draw();
        require(app.menu&&!grab(),"Tab must release the cursor");
        // A real ImGui tab receives the press and release through its GLFW backend.
        _glfwInputCursorPos(win,790,106);draw();
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);draw();
        require(app.menu,"tab press closed the entire panel");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);draw();
        require(app.menu&&app.page==2,"mouse cannot select the travel panel");
        auto perspectiveButton=[&](double x){
            _glfwInputCursorPos(win,x,192);draw();
            _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);draw();
            _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);draw();
        };
        perspectiveButton(822);
        require(cam.following()&&!grab(),"third person button");
        perspectiveButton(650);
        require(!cam.thirdPerson&&!cam.fly&&!grab(),"first person button");
        for(bool state:{false,true}){
            _glfwInputCursorPos(win,612,389);draw();
            _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);draw();
            _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);draw();
            require(app.options.firstBody==state&&!grab(),"first person body checkbox");
        }
        _glfwInputCursorPos(win,825,270);draw();
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);draw();
        _glfwInputCursorPos(win,700,270);draw();
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);draw();
        require(app.menu&&app.travel.sensitivity<.95f,"mouse cannot drag the sensitivity slider");
        app.travel.sensitivity=1.f;
        vec3 start=cam.eye;
        // Bring the plan into the small test viewport. Real ImGui mouse
        // events should mark it without moving the hero or grabbing look.
        _glfwInputCursorPos(win,707,284);step();
        _glfwInputScroll(win,0,-3);step();step();
        _glfwInputCursorPos(win,707,325);step();
        auto clickPlan=[&](int button){
            _glfwInputMouseClick(win,button,GLFW_PRESS,0);step();
            _glfwInputMouseClick(win,button,GLFW_RELEASE,0);step();
        };
        clickPlan(GLFW_MOUSE_BUTTON_LEFT);
        require(app.guide.pin.title&&cam.eye==start&&app.menu&&!grab(),"map did not accept a pin");
        clickPlan(GLFW_MOUSE_BUTTON_RIGHT);
        require(!app.guide.pin.title&&cam.eye==start&&app.menu&&!grab(),"right click did not clear pin");
        _glfwInputCursorPos(win,721,130);_glfwInputScroll(win,0,-8);
        key(GLFW_KEY_W,GLFW_PRESS);step();key(GLFW_KEY_W,GLFW_RELEASE);
        require(glm::distance(start,cam.eye)<1.e-6f&&near(yaw,cam.yaw)&&near(cam.fov,defaultFov),
                "menu changed view");
        tap(GLFW_KEY_TAB);draw();
        require(!app.menu&&grab()&&near(yaw,cam.yaw),"menu closed with a camera jump");
        mouse(50,0);step();
        require(near(cam.yaw,yaw+3),"failed to look after Tab");
        yaw=cam.yaw;
        key(GLFW_KEY_W,GLFW_PRESS);
        _glfwInputWindowFocus(win,GLFW_FALSE);step();
        require(!grab()&&!app.focused,"cursor held while unfocused");
        _glfwInputCursorPos(win,-520,1880);
        _glfwInputWindowFocus(win,GLFW_TRUE);step();
        require(grab()&&near(cam.yaw,yaw)&&glm::distance(start,cam.eye)<1.e-6f,"focus jump or stuck W");
        _glfwInputWindowFocus(win,GLFW_FALSE);
        _glfwInputCursorPos(win,1700,-900);
        _glfwInputWindowFocus(win,GLFW_TRUE);step();
        require(near(cam.yaw,yaw),"same-frame focus jump");
        glfwSetWindowSize(win,880,510);glfwPollEvents();
        step();
        require(near(cam.yaw,yaw),"resize moved camera");
        app.travel.dragLook=true;step();mouse(60,8);step();
        require(!grab()&&near(cam.yaw,yaw),"free pointer moved camera");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS,0);step();
        mouse(-20,0);step();
        require(grab()&&near(cam.yaw,yaw-1.2f),"right drag not received");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_RIGHT,GLFW_RELEASE,0);step();
        require(!grab(),"right drag held after release");
        app.travel.dragLook=false;step();
        tap(GLFW_KEY_TAB);draw();
        _glfwInputCursorPos(win,80,250);draw();
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);draw();
        require(!app.menu,"outside press did not close the panel");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
        controls.syncCursor(win,app);step();draw();
        require(!app.menu&&grab(),"clicking the scene did not resume mouse look");
        _glfwInputScroll(win,0,50);step();
        require(cam.fov<defaultFov&&cam.fov>minFov,"zoom changed in a single frame");
        for(int i=0;i<48;i++)step();
        require(near(cam.fov,minFov),"zoom range");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_PRESS,0);
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_RELEASE,0);
        for(int i=0;i<48;i++)step();
        require(near(cam.fov,defaultFov),"middle button did not restore FOV");
        start=cam.eye;yaw=cam.yaw;
        tap(GLFW_KEY_P);draw();
        require(cam.following()&&near(cam.yaw,yaw)&&cam.eye==start,"third person moved the player");
        mouse(-80,0);step();draw();
        require(near(cam.yaw,yaw-4.8f)&&near(cam.bodyYaw,yaw),"orbit rotated the character");
        _glfwInputScroll(win,0,-20);step();
        require(near(cam.followDistance,followMax)&&near(cam.fov,defaultFov),"follow zoom or lens changed");
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_PRESS,0);
        _glfwInputMouseClick(win,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_RELEASE,0);step();
        require(near(cam.followDistance,followDefault),"follow distance reset");
        float look=cam.yaw,tilt=cam.pitch,heading=cam.bodyYaw;
        tap(GLFW_KEY_J);draw();
        require(cam.inspecting&&cam.following()&&cam.eye==start,"inspection moved player");
        float portrait=cam.inspectYaw;
        mouse(81,-20);_glfwInputScroll(win,0,3);step();draw();
        require(cam.inspectDistance<portraitDefault&&!near(cam.inspectYaw,portrait),
                "inspection orbit or zoom is frozen");
        require(near(cam.yaw,look)&&near(cam.pitch,tilt)&&near(cam.bodyYaw,heading)&&cam.eye==start,
                "inspection changed next travel direction");
        tap(GLFW_KEY_J);draw();
        require(cam.following()&&!cam.inspecting&&near(cam.followDistance,followDefault),
                "follow not restored after inspection");
        tap(GLFW_KEY_J);
        key(GLFW_KEY_D,GLFW_PRESS);
        for(int j=0;j<8;j++){step();draw();}
        key(GLFW_KEY_D,GLFW_RELEASE);step();
        require(!cam.inspecting,"walking did not leave inspection");
        require(near(cam.bodyYaw,cam.yaw+90.f),"character does not track travel direction");
        tap(GLFW_KEY_F);draw();
        require(cam.fly&&!cam.following(),"flying character");
        tap(GLFW_KEY_F);draw();
        require(!cam.fly&&cam.following(),"follow not restored after landing");
        start=cam.eye;yaw=cam.yaw;
        tap(GLFW_KEY_P);draw();
        require(!cam.following()&&cam.eye==start&&near(cam.yaw,yaw)&&grab(),"return to walking eye");
        tap(GLFW_KEY_J);draw();tap(GLFW_KEY_ESCAPE);draw();
        require(!cam.following()&&!cam.inspecting&&near(cam.yaw,yaw)&&cam.eye==start&&
                !glfwWindowShouldClose(win),"inspection failed to preserve first person");
        std::cout<<"Perspective buttons, P, J, orbit, follow distance, animation and flight OK\n";
        tap(GLFW_KEY_3);app.options.art[app.options.style].edges=1.35f;
        for(int k:{1,3,0,2}){
            tap(GLFW_KEY_1+k);draw();
            require(app.options.style==k,"wrong style key");
            require(near(app.options.art[k].edges,k==2?1.35f:.56f),"style controls not independent");
        }
        tap(GLFW_KEY_1);
        for(int fps:{24,30,60,144}){
            tap(GLFW_KEY_R);cam.yaw=0;
            start=cam.eye;
            key(GLFW_KEY_W,GLFW_PRESS);
            for(int i=0;i<fps*2;i++)step(1.f/fps);
            float z=cam.eye.z;
            require(near(start.z-z,app.travel.walkSpeed*(2.f-.095f*.5f))&&near(cam.eye.y,start.y),
                    "different walking speed or height across frame rates");
            key(GLFW_KEY_W,GLFW_RELEASE);step();
            require(near(cam.eye.z,z),"camera continued moving after release");
        }
        key(GLFW_KEY_S,GLFW_PRESS);
        start=cam.eye;step(.7f);
        require(cam.eye.z>start.z&&cam.eye.z-start.z<.12f,"large step after pause");
        key(GLFW_KEY_S,GLFW_RELEASE);step();
        start=cam.eye;
        for(int k:{GLFW_KEY_A,GLFW_KEY_D}){
            key(k,GLFW_PRESS);
            for(int i=0;i<10;i++)step();
            key(k,GLFW_RELEASE);step();
            if(k==GLFW_KEY_A)require(cam.eye.x<start.x-.22f,"strafe left");
        }
        require(glm::distance(start,cam.eye)<.002f,"strafe right");
        tap(GLFW_KEY_M);tap(GLFW_KEY_SPACE);tap(GLFW_KEY_B);tap(GLFW_KEY_B);tap(GLFW_KEY_B);
        float hour=app.clock.hour;
        for(int i=0;i<180;i++)step();
        require(app.minimap&&near(app.options.air.rain,1.f)&&near(hour,app.clock.hour),"quick taps dropped");
        tap(GLFW_KEY_B);
        require(app.options.air.mode==4&&app.options.air.mistTarget==1.f,"fog shortcut");
        for(int i=0;i<125;i++)step();
        require(app.options.air.mist>.5f,"fog did not fade in");
        draw();tap(GLFW_KEY_B);
        require(app.options.air.mode==5&&app.options.air.mistTarget>0.f,"drizzle shortcut");
        tap(GLFW_KEY_B);
        require(app.options.air.mode==0&&!app.options.air.mistTarget,"weather wrap");
        const auto& door=world.doors.back();
        vec3 outside(-door.axis.y,0,door.axis.x);
        cam.eye=door.sill+outside*1.18f+up(lane+eyeHeight-door.sill.y);
        cam.yaw=glm::degrees(atan2f(-outside.x,outside.z));
        ++cam.relocation;
        draw();tap(GLFW_KEY_TAB);tap(GLFW_KEY_E);tap(GLFW_KEY_TAB);
        require(!door.opening,"menu key leaked into world interaction");
        tap(GLFW_KEY_E);require(door.opening&&door.progress>0,"open from street");
        draw();
        for(int i=0;i<40;i++)step();
        require(near(door.progress,1),"door stalled");
        key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<45;i++)step();
        key(GLFW_KEY_W,GLFW_RELEASE);step();
        float position=glm::dot(cam.feet()-door.sill,outside);
        require(position<.43f&&position>-.43f,"missed threshold");
        tap(GLFW_KEY_E);require(door.opening,"door closed on player");
        key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<26;i++)step();
        key(GLFW_KEY_W,GLFW_RELEASE);step();
        require(glm::dot(cam.feet()-door.sill,outside)<-.43f,"did not enter shop");
        tap(GLFW_KEY_E);require(!door.opening,"cannot close from inside");
        draw();tap(GLFW_KEY_R);
        tap(GLFW_KEY_C);require(cam.tour,"start tour");
        key(GLFW_KEY_W,GLFW_PRESS);step();key(GLFW_KEY_W,GLFW_RELEASE);
        require(!cam.fly&&!cam.tour,"resume walking");
        tap(GLFW_KEY_F);start=cam.eye;
        key(GLFW_KEY_E,GLFW_PRESS);step();key(GLFW_KEY_E,GLFW_RELEASE);
        require(cam.fly&&cam.eye.y>start.y,"flight");
        tap(GLFW_KEY_R);
        require(!cam.fly&&near(cam.fov,defaultFov)&&glm::distance(views[startView].eye,cam.eye)<.001f,
                "reset failed");
        // Board from the actual steps through the GLFW event loop. The
        // mouse and perspective switch should not steer the boat.
        cam.eye=vec3(4.12f,lane+eyeHeight,32);
        cam.yaw=cam.bodyYaw=-90;
        ++cam.relocation;
        tap(GLFW_KEY_TAB);tap(GLFW_KEY_E);tap(GLFW_KEY_TAB);
        require(!cam.boat.active(),"boarding through a menu");
        tap(GLFW_KEY_E);
        require(cam.boat.state==Canoe::Boarding,"E at market dock");
        for(int i=0;i<140;i++)step();
        require(cam.boat.state==Canoe::Paddling&&nearbyPier(cam)==6,"missed seat");
        draw();float course=cam.boat.yaw;
        tap(GLFW_KEY_J);mouse(80,0);step();
        require(!cam.inspecting&&near(cam.boat.yaw,course)&&!near(cam.yaw,course),"mouse steered the boat");
        bool third=cam.following();
        tap(GLFW_KEY_P);draw();
        require(near(cam.boat.yaw,course)&&cam.following()!=third,"perspective changed course");
        tap(GLFW_KEY_P);
        tap(GLFW_KEY_E);
        require(cam.boat.state==Canoe::Landing,"E at berth");
        for(int i=0;i<164;i++)step();
        require(!cam.boat.active()&&near(cam.eye.x,piers[6].shore().x)&&
                world.canStand({cam.eye.x,cam.eye.z},cam.feet().y),"lost walking support when disembarking");
        tap(GLFW_KEY_E);
        for(int i=0;i<80;i++)step();
        key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<72;i++)step();
        require(cam.eye.x<.64f&&cam.boat.pushOff==1.f,"first stroke did not clear the quay");
        for(int i=0;i<48;i++)step();
        key(GLFW_KEY_W,GLFW_RELEASE);
        require(cam.eye.z<30&&cam.boat.speed>2.f,"W did not advance the boat");
        key(GLFW_KEY_A,GLFW_PRESS);
        for(int i=0;i<20;i++)step();
        key(GLFW_KEY_A,GLFW_RELEASE);
        require(cam.boat.yaw<course-4.f,"A did not turn the boat");
        tap(GLFW_KEY_R);
        require(!cam.boat.active()&&cam.eye==views[startView].eye,"R stranded the player");
        for(auto q:{Quality::Fast,Quality::Native,Quality::Balanced}){
            app.options.quality=q;draw();
        }
        std::cout<<"Focus changes, Tab, RMB, zoom, walk, release, flight, rain, mist, doors, boat controls and presets OK\n";
    }
    shutdownUI();controls.detach(win);
}
}
int main(int argc,char** argv){
    try{
        require(glfwInit(),"GLFW init failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW,GLFW_TRUE);
        auto win=glfwCreateWindow(960,540,"Zhenhe - input check",nullptr,nullptr);
        require(win,"GL window");
        glfwMakeContextCurrent(win);
        require(gladLoadGL((GLADloadfunc)glfwGetProcAddress),"GLAD loader");
        glfwSwapInterval(0);
        exercise(win,argc==2&&std::string(argv[1])=="--visible");
        glfwDestroyWindow(win);glfwTerminate();
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";glfwTerminate();return 1;
    }
}
