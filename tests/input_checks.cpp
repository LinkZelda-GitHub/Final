#include "controls.hpp"
#include "peak.hpp"
#include "traversal.hpp"
#include <glad/gl.h>
#include <cmath>
#include <iostream>
#include <map>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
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
struct Rect {
    vec2 pos,size;
    vec2 center()const{return pos+.5f*size;}
};
std::map<std::string,Rect> rects;
bool connected=false;
GLFWgamepadstate gamepad{};
int samplePad(int device,GLFWgamepadstate* state){
    if(!connected||device!=GLFW_JOYSTICK_1)return GLFW_FALSE;
    *state=gamepad;return GLFW_TRUE;
}
#include "control_reel.inl"
#include "posture_reel.inl"
using Reel=decltype(&controlReel);
void exercise(GLFWwindow* win,bool visible,int rate,Reel reel){
    World world;world.build();
    App app;
    Camera& cam=app.camera;
    cam.jump(startView);
    Renderer renderer(world);
    app.panel.inspect=[](const char* name,vec2 p,vec2 size){rects[name]={p,size};};
    Controls controls(samplePad);controls.attach(win);
    setupUI(win);
    auto draw=[&]{
        int width,height;glfwGetFramebufferSize(win,&width,&height);
        renderer.draw(cam,app.clock,app.options,app.time,width,height);
        drawUI(app,world,renderer.triangles());
        require(glGetError()==GL_NO_ERROR,"OpenGL state after HUD");
    };
    auto step=[&](float dt=1.f/60){
        controls.update(win,app,world,dt,&renderer);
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
    if(reel){
        reel(win,app,world,renderer,controls,rate);
        shutdownUI();controls.detach(win);return;
    }
    float yaw=cam.yaw,pitch=cam.pitch;
    mouse(100,-50);step();
    require(near(cam.yaw,yaw+6)&&near(cam.pitch,pitch+3),"first mouse delta");
    draw();
    std::cout<<"Initial focus, capture, first mouse delta OK (raw "
             <<glfwGetInputMode(win,GLFW_RAW_MOUSE_MOTION)<<")\n";
    if(visible){
        // This opt-in native check also exercises the OS fullscreen transition.
        // Restore the original monitor mode before reporting any failure.
        int w0,h0;glfwGetWindowSize(win,&w0,&h0);
        tap(GLFW_KEY_TAB);draw();glfwSwapBuffers(win);
        float original=rects.at("第三人称").size.y;
        tap(GLFW_KEY_F11);glfwPollEvents();step();draw();glfwSwapBuffers(win);
        int w,h;glfwGetWindowSize(win,&w,&h);
        float fullSize=rects.at("第三人称").size.y;
        bool full=app.fullscreen&&app.menu&&!grab();
        tap(GLFW_KEY_EQUAL);draw();glfwSwapBuffers(win);
        float enlarged=rects.at("第三人称").size.y;
        if(glfwGetWindowMonitor(win)){app.toggleFullscreen=true;step();glfwPollEvents();step();}
        int restoredW,restoredH;glfwGetWindowSize(win,&restoredW,&restoredH);
        require(full&&!app.fullscreen&&app.menu&&!grab(),"fullscreen menu focus");
        require(w0==restoredW&&h0==restoredH,"original window dimensions not restored");
        require(fullSize>=original&&enlarged>fullSize,"native fullscreen scaling");
        std::cout<<"Native "<<w<<"x"<<h<<" button height "<<original<<" -> "<<fullSize
                 <<" -> "<<enlarged<<", restored "<<w0<<"x"<<h0<<" OK\n";
    }else{
        yaw=cam.yaw;
        tap(GLFW_KEY_TAB);draw();
        require(app.menu&&!grab(),"Tab must release the cursor");
        // Use the actual displayed positions. A very small window requires
        // scrolling, so the test also exercises nested wheel routing.
        auto pointerAt=[&](vec2 p){_glfwInputCursorPos(win,p.x,p.y);step();};
        auto push=[&](int button,int action){_glfwInputMouseClick(win,button,action,0);step();};
        auto click=[&](vec2 p,int button=GLFW_MOUSE_BUTTON_LEFT){
            pointerAt(p);push(button,GLFW_PRESS);push(button,GLFW_RELEASE);step();
        };
        auto reveal=[&](const char* name){
            int w,h;glfwGetWindowSize(win,&w,&h);
            MenuLayout layout(float(w),float(h),app.panel.zoom);
            float top=layout.corner.y+174*layout.unit,bot=layout.corner.y+layout.size.y-65*layout.unit;
            pointerAt({layout.corner.x+layout.size.x*.5f,(top+bot)*.5f});
            for(int i=0;i<18;i++){
                auto r=rects.at(name);
                if(r.center().y>top+5&&r.center().y<bot-5)return r;
                _glfwInputScroll(win,0,r.center().y<top+5?1:-1);
                step();step();
            }
            throw std::runtime_error(std::string("cannot scroll to ")+name);
        };
        click(rects.at("天气").center());
        require(app.menu&&app.page==1,"weather tab");
        click(rects.at("漫游").center());
        require(app.menu&&app.page==2,"travel tab");
        click(reveal("第三人称").center());
        require(cam.following()&&!grab(),"third person button");
        click(reveal("第一人称").center());
        require(!cam.thirdPerson&&!cam.fly&&!grab(),"first person button");
        for(bool state:{false,true}){
            click(reveal("第一人称显示身体和影子").center());
            require(app.options.firstBody==state&&!grab(),"first person body checkbox");
        }
        auto slider=reveal("鼠标灵敏度");
        pointerAt(slider.center());
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        pointerAt(slider.center()-vec2(slider.size.x*.16f,0));
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        require(app.menu&&app.travel.sensitivity<.95f,"mouse cannot drag the sensitivity slider");
        app.travel.sensitivity=1.f;
        vec3 start=cam.eye;
        tap(GLFW_KEY_M);step();
        require(app.page==4,"open map without toggling overlay");
        auto plan=reveal("枕河镇");
        click(plan.center());
        require(app.guide.pin.title&&cam.eye==start&&app.menu&&!grab(),"map did not accept a pin");
        click(plan.center(),GLFW_MOUSE_BUTTON_RIGHT);
        require(!app.guide.pin.title&&cam.eye==start&&app.menu&&!grab(),"right click did not clear pin");
        tap(GLFW_KEY_E);step();
        require(app.page==5,"E to page right");
        tap(GLFW_KEY_DOWN);step();
        tap(GLFW_KEY_RIGHT);step();tap(GLFW_KEY_ENTER);step();
        require(app.panel.zoom==2,"arrow and enter to enlarge controls");
        tap(GLFW_KEY_EQUAL);step();
        require(app.panel.zoom==3,"enlarge shortcut");
        tap(GLFW_KEY_MINUS);step();tap(GLFW_KEY_0);step();
        require(app.panel.zoom==1,"reset menu scale");
        tap(GLFW_KEY_HOME);step();tap(GLFW_KEY_RIGHT);step();tap(GLFW_KEY_ENTER);step();
        require(app.panel.bindings==1,"keyboard diagram");
        tap(GLFW_KEY_END);step();
        auto& cursor=app.panel.cursors[5];
        require(cursor.row==cursor.count-1,"End to last row");
        tap(GLFW_KEY_HOME);step();tap(GLFW_KEY_RIGHT);step();tap(GLFW_KEY_ENTER);step();
        require(app.panel.bindings==2,"gamepad diagram");
        click(rects.at("漫游").center());
        _glfwInputScroll(win,0,-8);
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
        int page=app.page;
        glfwSetWindowSize(win,1920,1080);glfwPollEvents();step();step();
        require(app.menu&&app.page==page,"lost page on fullscreen-sized resize");
        click(rects.at("渲染").center());
        require(app.page==3&&!grab(),"scaled tab input");
        click(rects.at("漫游").center());
        tap(GLFW_KEY_HOME);step();
        key(GLFW_KEY_RIGHT,GLFW_PRESS);step();
        tap(GLFW_KEY_TAB);step();step();
        require(near(cam.yaw,yaw-1.2f),"menu direction changed the camera after closing");
        key(GLFW_KEY_RIGHT,GLFW_RELEASE);step();
        glfwSetWindowSize(win,880,510);glfwPollEvents();step();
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
        // Walk with one hand. Keyboard input can take over, releasing the
        // mouse has no glide, and cruise never survives a menu transition.
        tap(GLFW_KEY_R);cam.yaw=0;start=cam.eye;
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        for(int i=0;i<25;i++)step();
        require(cam.eye.z<start.z-.76f,"hold primary mouse to walk");
        key(GLFW_KEY_D,GLFW_PRESS);
        for(int i=0;i<15;i++)step();
        require(cam.eye.x>start.x+.31f,"manual movement takes precedence");
        key(GLFW_KEY_D,GLFW_RELEASE);
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        start=cam.eye;step();
        require(cam.eye==start,"mouse release drift");
        tap(GLFW_KEY_X);for(int i=0;i<14;i++)step();
        require(app.cruiseWalk&&cam.eye.z<start.z-.38f,"cruise");
        tap(GLFW_KEY_ESCAPE);
        require(!app.cruiseWalk&&!glfwWindowShouldClose(win),"cancel instead of quit");
        tap(GLFW_KEY_X);tap(GLFW_KEY_TAB);start=cam.eye;
        key(GLFW_KEY_W,GLFW_PRESS);tap(GLFW_KEY_TAB);step();
        require(!app.cruiseWalk&&cam.eye==start,"held input leaked through menu");
        key(GLFW_KEY_W,GLFW_RELEASE);step();
        key(GLFW_KEY_LEFT_CONTROL,GLFW_PRESS);key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<30;i++)step();
        key(GLFW_KEY_LEFT_CONTROL,GLFW_RELEASE);key(GLFW_KEY_W,GLFW_RELEASE);step();
        require(start.z-cam.eye.z>.44f&&start.z-cam.eye.z<.51f,"precision walk");
        std::cout<<"One-handed walk, cruise cancellation, key override and slow walk OK\n";

        // Read the actual depth through the active camera, then exercise the
        // same click callback and route follower used during play.
        tap(GLFW_KEY_R);tap(GLFW_KEY_Q);step();
        require(app.pointing()&&!grab(),"Q must release the pointer");
        auto hudTap=[&](HudButtons::Button index){
            auto box=app.shortcuts.rects[index];
            require(box.z>box.x&&box.w>box.y,"missing HUD button");
            click(.5f*vec2(box.x+box.z,box.y+box.w));
        };
        start=cam.eye;
        hudTap(HudButtons::Panel);
        require(app.menu&&!app.route.active()&&cam.eye==start,"HUD menu click went through");
        click(rects.at("返回").center());
        require(!app.menu&&app.pointing()&&!grab(),"return from HUD menu");
        tap(GLFW_KEY_M);step();
        hudTap(HudButtons::Plan);
        require(app.page==4&&app.menu&&!app.route.active(),"mini map shortcut");
        click(rects.at("漫游").center());
        tap(GLFW_KEY_TAB);tap(GLFW_KEY_M);
        require(!app.minimap&&!app.menu&&app.pointing()&&cam.eye==start,"exit HUD plan");
        // The two mountain entries close the sheet and restore the same
        // pointer mode. Use real HUD hit boxes so no click leaks to a route.
        tap(GLFW_KEY_TAB);step();
        click(rects.at("山脚出发").center());
        require(!app.menu&&app.pointing()&&glm::distance(cam.feet(),peak::approach)<.01f,
                "foothill shortcut");
        key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<47&&!cam.traverse.nearby;++i)step();
        key(GLFW_KEY_W,GLFW_RELEASE);step();
        require(cam.traverse.nearby,"nearby grip at cliff");
        hudTap(HudButtons::Grip);
        require(cam.traverse.phase==Traverse::Climb&&!app.route.active(),"HUD grip");
        hudTap(HudButtons::Cruise);
        float beforeClimb=cam.eye.y;
        for(int i=0;i<43;++i)step();
        draw();
        require(cam.traverse.autoUp&&cam.eye.y>beforeClimb+.6f,"HUD auto ascent");
        // A held left drag uses the same axis path as a stick and does
        // not aim a walk through the cliff. Return to centre is neutral.
        pointerAt({420,275});push(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        require(app.drag.radius>0&&app.drag.input==vec2{},"drag dead zone");
        beforeClimb=cam.eye.y;
        pointerAt({420,275+app.drag.radius});
        for(int i=0;i<14;++i)step();
        require(cam.eye.y<beforeClimb-.28f&&!cam.traverse.autoUp&&!app.route.active(),
                "drag down the cliff");
        auto lateral=cam.eye;
        pointerAt({420+app.drag.radius,275});
        for(int i=0;i<16;++i)step();
        require(glm::distance(cam.eye,lateral)>.24f&&near(cam.eye.y,lateral.y),"wall traverse by mouse");
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        require(app.drag.radius==0&&!app.route.active(),"drag survived release");
        hudTap(HudButtons::Cruise);
        tap(GLFW_KEY_ESCAPE);
        start=cam.eye;
        float stamina=cam.traverse.stamina;
        for(int i=0;i<10;++i)step();
        require(app.menu&&cam.eye==start&&cam.traverse.stamina==stamina&&!cam.traverse.autoUp,
                "pause on a wall");
        click(rects.at("山顶试飞").center());
        require(!app.menu&&!cam.traverse.active()&&glm::distance(cam.feet(),peak::summit)<.01f,
                "summit shortcut");
        bool running=app.clock.running;
        hudTap(HudButtons::Leap);
        for(int i=0;i<14;++i)step();
        hudTap(HudButtons::Leap);
        for(int i=0;i<39;++i)step();
        require(cam.traverse.phase==Traverse::Glide&&app.clock.running==running&&!app.route.active(),
                "HUD launch");
        pointerAt({371,240});push(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        float overRiver=cam.bodyYaw;
        pointerAt({371+app.drag.radius,240});
        for(int i=0;i<22;++i)step();
        require(cam.bodyYaw>overRiver+18.f&&cam.traverse.bank>.58f,"bank by pointer drag");
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        require(!app.route.active()&&app.drag.radius==0,"gliding drag hit the street");
        draw();
        tap(GLFW_KEY_P);draw();
        require(!cam.following()&&cam.traverse.flying(),"first person during flight");
        tap(GLFW_KEY_P);tap(GLFW_KEY_SPACE);
        require(cam.traverse.phase==Traverse::Air&&app.clock.running==running,"fold with space");
        for(int i=0;i<11;++i)step();
        tap(GLFW_KEY_SPACE);
        require(cam.traverse.phase==Traverse::Glide,"reopen with space");
        tap(GLFW_KEY_R);
        require(!cam.traverse.active()&&cam.traverse.stamina==1,"reset during flight");
        peakTrip(cam,false);
        key(GLFW_KEY_Z,GLFW_PRESS);step();
        key(GLFW_KEY_W,GLFW_PRESS);
        for(int i=0;i<63;++i)step();
        require(cam.traverse.phase==Traverse::Climb&&cam.feet().y>peak::approach.y+.43f,
                "held grip did not catch or released again");
        key(GLFW_KEY_W,GLFW_RELEASE);
        key(GLFW_KEY_Z,GLFW_RELEASE);step();
        tap(GLFW_KEY_Z);
        require(cam.traverse.phase==Traverse::Air,"manual drop");
        tap(GLFW_KEY_R);
        std::cout<<"Menu launch, HUD grip, climb pause, flight and folding OK\n";
        tap(GLFW_KEY_TAB);step();
        click(rects.at("桃花埠出发").center());
        require(!app.menu&&app.pointing()&&near(cam.eye.z,9.8f),"waterway menu entry");
        require(std::string(cam.location())=="桃花埠","waterway starting pier label");
        unsigned began=cam.relocation;
        key(GLFW_KEY_W,GLFW_PRESS);
        // Seven treads at walking cadence, then gravel and deep water.
        constexpr int pierToChannel=6*60;
        bool waded=false;
        for(int i=0;i<pierToChannel&&!cam.traverse.swimming();i++){
            step();
            waded|=cam.traverse.wading();
        }
        key(GLFW_KEY_W,GLFW_RELEASE);step();
        require(waded&&cam.traverse.swimming()&&!app.route.active(),"keyboard into deep water");
        draw();hudTap(HudButtons::Leap);
        require(cam.traverse.swimming()&&cam.traverse.stroke>.7f&&app.clock.running==running,
                "power stroke or clock input");
        hudTap(HudButtons::View);
        require(!cam.following()&&cam.traverse.swimming(),"waterline camera switch");
        tap(GLFW_KEY_P);
        for(int i=0;i<45;i++)step();
        cam.yaw=0;
        pointerAt({420,275});push(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        require(app.drag.radius>0,"missing swim stick");
        start=cam.eye;
        pointerAt({420,275-app.drag.radius});
        for(int i=0;i<26;i++)step();
        push(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        require(cam.eye.z<start.z-.27f&&cam.traverse.swimming()&&!app.drag.radius&&
                !app.route.active(),"swim gesture leaked into walking route");
        hudTap(HudButtons::Cruise);
        require(cam.traverse.autoUp&&!app.cruiseWalk,"water cruise");
        tap(GLFW_KEY_TAB);start=cam.eye;
        for(int i=0;i<18;i++)step();
        require(app.menu&&cam.eye==start&&!cam.traverse.autoUp,"pause while swimming");
        tap(GLFW_KEY_TAB);step();
        draw();
        require(cam.relocation==began&&cam.traverse.swimming(),"water travel teleported");
        tap(GLFW_KEY_R);
        require(!cam.traverse.controlling()&&!app.drag.radius&&app.pointing(),"water reset");
        std::cout<<"Quay shortcut, wading, paddle, swim stick, cruise and pause OK\n";
        int width,height;glfwGetWindowSize(win,&width,&height);
        for(bool third:{false,true}){
            if(cam.following()!=third)tap(GLFW_KEY_P);
            cam.jump(startView);cam.yaw=cam.bodyYaw=0;cam.pitch=-19;
            require(cam.following()==third,"view drift before pointing");
            ++cam.relocation;
            draw();
            vec3 goal(5.32f,lane,13.4f),hit{};
            vec2 uv=renderer.project(goal);
            require(renderer.groundHit(uv,hit)&&glm::distance(hit,goal)<.18f,"depth pick missed the lane");
            vec2 pixel=uv*vec2(width,height);
            click(pixel);
            require(app.route.active()&&glm::distance(app.route.goal(),hit)<.22f,"tap on paving");
            draw();renderer.destination(app.route.goal(),app.time);
            require(glGetError()==GL_NO_ERROR,"destination decal");
            push(GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS);
            mouse(-35,4);step();push(GLFW_MOUSE_BUTTON_RIGHT,GLFW_RELEASE);
            require(app.route.active()&&!grab()&&cam.yaw<-1,"orbit cancelled click walk");
            for(int i=0;i<250&&app.route.active();++i)step();
            require(!app.route.active()&&glm::distance(hit,cam.feet())<.24f,"walk to selected point");
            cam.jump(startView);cam.yaw=0;cam.pitch=-19;draw();
            click(renderer.project(goal)*vec2(width,height));
            require(app.route.active(),"second route failed");
            push(GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS);push(GLFW_MOUSE_BUTTON_RIGHT,GLFW_RELEASE);
            require(!app.route.active(),"right tap should stop walking");
        }
        tap(GLFW_KEY_P);
        for(auto& d:world.doors){d.opening=true;d.progress=1;}
        auto follow=[&](vec2 origin,float heightHint,float bearing,float tilt,vec2 target){
            cam.eye=world.landing(origin,heightHint)+up(eyeHeight);
            cam.bodyYaw=cam.yaw=bearing;cam.pitch=tilt;
            ++cam.relocation;
            draw();
            vec3 goal(target.x,world.footing(target,heightHint),target.y),hit{};
            vec2 uv=renderer.project(goal);
            bool picked=renderer.groundHit(uv,hit);
            if(!picked||glm::distance(hit,goal)>=.35f)
                std::cerr<<"expected "<<goal.x<<", "<<goal.y<<", "<<goal.z<<" saw "<<hit.x<<", "<<hit.y
                         <<", "<<hit.z<<" at "<<uv.x<<", "<<uv.y<<" from "<<cam.eye.x<<", "<<cam.eye.y
                         <<", "<<cam.eye.z<<", follow "<<cam.following()<<"\n";
            require(picked&&glm::distance(hit,goal)<.35f,"projected stair, bridge or doorway");
            click(uv*vec2(width,height));
            require(app.route.active(),"cannot start from rendered surface");
            auto pixels=[&]{
                std::vector<unsigned char> rgba(4*width*height);
                glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
                return rgba;
            };
            draw();auto before=pixels();
            renderer.destination(app.route.goal(),app.time);
            auto after=pixels();
            int changed=0;
            for(size_t i=0;i<after.size();i+=4)
                if(std::abs(int(after[i])-before[i])+std::abs(int(after[i+1])-before[i+1])>18)++changed;
            require(changed>22&&changed<width*height/18,"missing or oversized destination");
            for(int i=0;i<410&&app.route.active();++i)step();
            require(!app.route.active()&&glm::distance(cam.feet(),hit)<.25f,"arrival at wrong height");
        };
        follow({4.91f,0},lane,-90,-4,{.4f,0});
        follow({-5.41f,-56.94f},6.24f,0,-7,{-5.41f,-59.7f});
        follow({5.78f,-5.72f},lane,90,-12,{8.85f,-5.72f});
        tap(GLFW_KEY_P);
        follow({-8.7f,21.67f},4.56f,0,-16,{-8.7f,16.5f});
        for(auto& d:world.doors){d.opening=false;d.progress=0;}
        tap(GLFW_KEY_Q);tap(GLFW_KEY_P);tap(GLFW_KEY_R);
        require(!app.pointing()&&grab()&&!cam.following(),"Q and P restore walking view");
        std::cout<<"GPU ground pick, destination, route arrival, orbit and right tap OK\n";

        // A standard GLFW gamepad snapshot, kept local to this process.
        auto padTap=[&](int key){
            gamepad.buttons[key]=GLFW_PRESS;step();
            gamepad.buttons[key]=GLFW_RELEASE;step();
        };
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=-1;
        gamepad.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]=-1;
        connected=true;
        for(int i=0;i<25;i++)step();
        require(app.padConnected,"hot plug");
        start=cam.eye;yaw=cam.yaw;
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=-.85f;
        gamepad.axes[GLFW_GAMEPAD_AXIS_RIGHT_X]=.62f;
        for(int i=0;i<20;i++)step();
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=gamepad.axes[GLFW_GAMEPAD_AXIS_RIGHT_X]=0;
        step();
        require(app.padActive&&cam.eye.z<start.z-.36f&&cam.yaw>yaw+5,"two stick walk and look");
        padTap(GLFW_GAMEPAD_BUTTON_Y);
        require(cam.following(),"pad view switch");
        padTap(GLFW_GAMEPAD_BUTTON_START);start=cam.eye;
        require(app.menu&&app.panel.navigating&&!grab(),"pad menu");
        padTap(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
        require(app.page==3,"shoulder page switch");
        int oldQuality=int(app.options.quality);
        padTap(oldQuality>0?GLFW_GAMEPAD_BUTTON_DPAD_LEFT:GLFW_GAMEPAD_BUTTON_DPAD_RIGHT);
        padTap(GLFW_GAMEPAD_BUTTON_A);
        require(int(app.options.quality)!=oldQuality&&cam.eye==start,"pad menu selection");
        app.options.quality=Quality(oldQuality);
        padTap(GLFW_GAMEPAD_BUTTON_B);
        require(!app.menu&&grab(),"pad menu exit");
        peakTrip(cam,true);
        padTap(GLFW_GAMEPAD_BUTTON_A);
        for(int i=0;i<18;++i)step();
        padTap(GLFW_GAMEPAD_BUTTON_A);
        for(int i=0;i<28;++i)step();
        require(cam.traverse.phase==Traverse::Glide,"pad jump or wing");
        padTap(GLFW_GAMEPAD_BUTTON_B);
        require(cam.traverse.phase==Traverse::Air,"pad fold");
        peakTrip(cam,false);
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=-1.f;
        for(int i=0;i<54&&!cam.traverse.nearby;++i)step();
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=0;
        padTap(GLFW_GAMEPAD_BUTTON_LEFT_THUMB);
        padTap(GLFW_GAMEPAD_BUTTON_X);
        require(cam.traverse.climbing()&&cam.traverse.autoUp&&!app.cruiseWalk,"pad wall grip");
        for(int i=0;i<36;++i)step();
        padTap(GLFW_GAMEPAD_BUTTON_B);
        require(cam.traverse.phase==Traverse::Air,"pad release");
        riverTrip(cam);
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=-1.f;
        for(int i=0;i<pierToChannel&&!cam.traverse.swimming();++i)step();
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=0.f;
        padTap(GLFW_GAMEPAD_BUTTON_A);
        require(cam.traverse.swimming()&&cam.traverse.stroke>.75f,"pad power stroke");
        padTap(GLFW_GAMEPAD_BUTTON_X);
        require(cam.traverse.autoUp&&!app.cruiseWalk,"pad swim cruise");
        padTap(GLFW_GAMEPAD_BUTTON_X);
        require(!cam.traverse.autoUp,"pad stop swimming");
        padTap(GLFW_GAMEPAD_BUTTON_X);
        require(cam.traverse.autoUp,"pad resume swim");
        padTap(GLFW_GAMEPAD_BUTTON_B);
        require(!app.menu&&!cam.traverse.autoUp&&cam.traverse.swimming(),"pad cancel water cruise");
        cam.jump(startView);
        padTap(GLFW_GAMEPAD_BUTTON_X);
        require(app.cruiseWalk,"pad cruise");
        connected=false;step();start=cam.eye;step();
        require(!app.padActive&&!app.padConnected&&!app.cruiseWalk&&start==cam.eye,"pad disconnect");
        tap(GLFW_KEY_P);tap(GLFW_KEY_R);
        std::cout<<"Simulated controller, in-menu focus, analog axes and disconnect OK\n";
        tap(GLFW_KEY_M);tap(GLFW_KEY_K);tap(GLFW_KEY_B);tap(GLFW_KEY_B);tap(GLFW_KEY_B);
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
        tap(GLFW_KEY_Q);draw();
        auto r=app.actionRect;
        require(r.z>r.x&&r.w>r.y,"missing interaction target");
        click(vec2(r.x+r.z,r.y+r.w)*.5f);
        require(door.opening&&door.progress>0&&!app.route.active(),"open by clicking the door prompt");
        tap(GLFW_KEY_Q);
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
        int width=960,height=540,rate=0;
        Reel reel=nullptr;
        if(argc==5){
            std::string mode=argv[1];
            if(mode=="--reel")reel=controlReel;
            if(mode=="--rowing-reel")reel=rowingReel;
            if(mode=="--footwork-reel")reel=footworkReel;
            if(mode=="--posture-reel")reel=postureReel;
        }
        if(reel){
            width=std::stoi(argv[2]);height=std::stoi(argv[3]);rate=std::stoi(argv[4]);
            require(width>=960&&width<=7680&&height>=540&&height<=4320&&rate>=20&&rate<=120,"film dimensions");
        }
        auto win=glfwCreateWindow(width,height,"Zhenhe - input check",nullptr,nullptr);
        require(win,"GL window");
        glfwMakeContextCurrent(win);
        require(gladLoadGL((GLADloadfunc)glfwGetProcAddress),"GLAD loader");
        glfwSwapInterval(0);
        int w,h;glfwGetFramebufferSize(win,&w,&h);
        if(rate)require(w==width&&h==height,"film resolution unavailable on this display");
        exercise(win,argc==2&&std::string(argv[1])=="--visible",rate,reel);
        glfwDestroyWindow(win);glfwTerminate();
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";glfwTerminate();return 1;
    }
}
