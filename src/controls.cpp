#include "controls.hpp"
#include "traversal.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
bool ctrl(GLFWwindow* window){
    return glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)||glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL);
}
bool holdingMouse(GLFWwindow* window){
    return glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)||glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT);
}
bool lookKeys(GLFWwindow* window){
    for(int key:{GLFW_KEY_LEFT,GLFW_KEY_RIGHT,GLFW_KEY_UP,GLFW_KEY_DOWN})
        if(glfwGetKey(window,key))return true;
    return false;
}
bool walkingKeys(GLFWwindow* window){
    for(int key:{GLFW_KEY_W,GLFW_KEY_A,GLFW_KEY_S,GLFW_KEY_D})
        if(glfwGetKey(window,key))return true;
    return false;
}
}
void Controls::reset(){
    needOrigin=true;awaitGrip=false;
    flySpeed=stalled=zoomLeft=0;
    repeating=0;repeatDelay=0;pendingPage=-1;
    stride.reset();
    clearEvents();
}
void Controls::clearEvents(){
    scroll=0;resetZoom=false;taps.fill(false);
    clicked=rightPressed=rightReleased=pointerMoved=false;
}
void Controls::fullscreen(GLFWwindow* win){
    if(glfwGetWindowMonitor(win)){
        glfwSetWindowMonitor(win,nullptr,x0,y0,w0,h0,GLFW_DONT_CARE);
    }else{
        glfwGetWindowPos(win,&x0,&y0);glfwGetWindowSize(win,&w0,&h0);
        int count=0;
        auto all=glfwGetMonitors(&count);
        auto monitor=glfwGetPrimaryMonitor();
        for(int i=0;i<count;i++){
            int x,y;glfwGetMonitorPos(all[i],&x,&y);
            auto mode=glfwGetVideoMode(all[i]);
            if(mode&&x0+w0/2>=x&&x0+w0/2<x+mode->width&&y0+h0/2>=y&&y0+h0/2<y+mode->height)
                monitor=all[i];
        }
        auto mode=glfwGetVideoMode(monitor);
        if(mode)glfwSetWindowMonitor(win,monitor,0,0,mode->width,mode->height,mode->refreshRate);
    }
    glfwSwapInterval(1);reset();
}

void Controls::attach(GLFWwindow* win){
    focused=glfwGetWindowAttrib(win,GLFW_FOCUSED)==GLFW_TRUE;
    glfwSetWindowUserPointer(win,this);
    glfwSetKeyCallback(win,[](GLFWwindow* w,int key,int,int action,int){
        if(key>=0&&key<=GLFW_KEY_LAST&&action==GLFW_PRESS)controls(w).taps[key]=true;
    });
    glfwSetScrollCallback(win,[](GLFWwindow* w,double,double y){
        controls(w).scroll+=float(y);
    });
    glfwGetCursorPos(win,&cursorX,&cursorY);
    // Preserve the location at the click event even when the OS has
    // already buffered further motion before the next frame.
    glfwSetCursorPosCallback(win,[](GLFWwindow* w,double x,double y){
        auto& c=controls(w);
        if(!c.captured){
            if(std::abs(c.cursorX-x)+std::abs(c.cursorY-y)>=2)c.pointerMoved=true;
            c.cursorX=x;c.cursorY=y;
        }
    });
    glfwSetMouseButtonCallback(win,[](GLFWwindow* w,int button,int action,int){
        auto& c=controls(w);
        if(button==GLFW_MOUSE_BUTTON_MIDDLE&&action==GLFW_PRESS)c.resetZoom=true;
        if(button==GLFW_MOUSE_BUTTON_LEFT&&action==GLFW_PRESS){
            c.clicked=true;
            c.clickX=c.cursorX;c.clickY=c.cursorY;
        }
        if(button==GLFW_MOUSE_BUTTON_RIGHT){
            if(action==GLFW_PRESS){c.rightPressed=true;c.rightMoved=false;c.dragDistance=0;}
            else if(action==GLFW_RELEASE)c.rightReleased=true;
        }
    });
    glfwSetWindowFocusCallback(win,[](GLFWwindow* w,int focus){
        auto& c=controls(w);
        c.focused=focus==GLFW_TRUE;c.reset();c.pad.reset();
        c.blockLook=c.blockLift=c.blockKeys=c.blockStick=c.blockMouse=true;
    });
    glfwSetFramebufferSizeCallback(win,[](GLFWwindow* w,int,int){controls(w).reset();});
    if(glfwRawMouseMotionSupported())glfwSetInputMode(win,GLFW_RAW_MOUSE_MOTION,GLFW_TRUE);
}
void Controls::show(GLFWwindow* win,App& a){
    glfwShowWindow(win);
    focused=glfwGetWindowAttrib(win,GLFW_FOCUSED)==GLFW_TRUE;
    syncCursor(win,a);
}
void Controls::detach(GLFWwindow* win){
    glfwSetFramebufferSizeCallback(win,nullptr);
    glfwSetWindowFocusCallback(win,nullptr);
    glfwSetKeyCallback(win,nullptr);
    glfwSetMouseButtonCallback(win,nullptr);
    glfwSetCursorPosCallback(win,nullptr);
    glfwSetScrollCallback(win,nullptr);
    glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
    glfwSetWindowUserPointer(win,nullptr);
}
void Controls::syncCursor(GLFWwindow* win,App& a){
    a.focused=focused;
    bool mouse=holdingMouse(win);
    if(!mouse)blockMouse=false;
    if(menuCursor!=a.menu){
        a.camera.traverse.autoUp=false;
        awaitGrip=false;
        if(mouse)blockMouse=true;
        blockKeys=walkingKeys(win);
        blockLook=lookKeys(win);
        blockLift=down(win,GLFW_KEY_Q)||down(win,GLFW_KEY_E);
        blockStick=pad.move!=vec2{}||pad.look!=vec2{}||pad.held(GLFW_GAMEPAD_BUTTON_A)||
            pad.held(GLFW_GAMEPAD_BUTTON_B)||pad.held(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER)||
            pad.held(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
        // Disabling the pad from its own menu still leaves a way back.
        menuPad=a.menu&&a.travel.padEnabled;
        stride.reset();flySpeed=stalled=zoomLeft=0;
        a.stopWalking();
        if(a.menu){
            a.panel.ensureVisible=true;
            a.panel.navigating=a.padActive;
        }
    }
    bool drag=a.travel.dragLook||a.pointing();
    bool grab=a.focused&&!a.menu&&(!drag||
        (!blockMouse&&glfwGetMouseButton(win,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS));
    if(needOrigin||captured!=grab||menuCursor!=a.menu){
        bool releasePointer=a.pointing()&&!a.menu&&captured&&!rightReleased;
        glfwSetInputMode(win,GLFW_CURSOR,grab?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);
        if(a.focused&&a.menu&&!menuCursor&&!a.padActive){
            int w,h;glfwGetWindowSize(win,&w,&h);
            MenuLayout box(float(w),float(h),a.panel.zoom);
            // Anchor to the header, away from live options and the close box.
            glfwSetCursorPos(win,box.corner.x+box.size.x*.54,box.corner.y+38*box.unit);
        }else if(a.focused&&!a.menu&&a.pointing()&&(menuCursor||releasePointer)){
            int w,h;glfwGetWindowSize(win,&w,&h);
            glfwSetCursorPos(win,w*.5,h*.62);
        }
        glfwGetCursorPos(win,&prevX,&prevY);
        cursorX=prevX;cursorY=prevY;
        captured=grab;needOrigin=false;menuCursor=a.menu;
    }
    a.shortcuts.pointer=(!a.focused||grab||a.menu)?vec2(-1):vec2(cursorX,cursorY);
}
void Controls::walk(GLFWwindow* win,App& a,const World& world,float dt){
    Camera& cam=a.camera;
    bool controller=a.travel.padEnabled&&pad.ready&&!blockStick;
    vec2 stick=controller?pad.move:vec2{};
    auto axis=[&](int plus,int minus){return float(down(win,plus))-down(win,minus);};
    vec2 keys=blockKeys?vec2{}:vec2(axis(GLFW_KEY_D,GLFW_KEY_A),axis(GLFW_KEY_W,GLFW_KEY_S));
    bool manual=keys!=vec2{}||stick!=vec2{};
    bool left=!blockMouse&&glfwGetMouseButton(win,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
    bool mouseWalk=left&&!manual&&!a.pointing()&&!a.travel.dragLook&&!cam.fly&&!cam.tour&&!cam.inspecting&&!cam.boat.active();
    if(manual||mouseWalk||(!blockKeys&&walkingKeys(win))){a.stopWalking();stalled=0;}
    if(keys==vec2{})keys=stick;
    bool sprint=down(win,GLFW_KEY_LEFT_SHIFT)||down(win,GLFW_KEY_RIGHT_SHIFT)||
        (controller&&pad.rightTrigger>.26f);
    bool precise=ctrl(win)||(controller&&pad.leftTrigger>.26f);
    if(cam.fly||cam.tour||cam.inspecting||cam.boat.active())awaitGrip=false;
    if(cam.boat.state!=Canoe::Moored){
        bool aboard=cam.boat.active();
        paddle(cam,world,precise?.45f*keys:keys,dt,sprint&&!precise);
        if(aboard){stride.reset();a.stopWalking();return;}
    }
    if(cam.tour&&manual){cam.toggleTour(world);stride.reset();}
    if(cam.fly){
        stride.reset();a.stopWalking();
        float lift=blockLift?0.f:axis(GLFW_KEY_E,GLFW_KEY_Q);
        if(controller)lift+=float(pad.held(GLFW_GAMEPAD_BUTTON_A))-pad.held(GLFW_GAMEPAD_BUTTON_B);
        vec3 input(keys.x,lift,keys.y);
        if(input==vec3{}||cam.tour){flySpeed=0;return;}
        float speed=4.6f*(precise?.45f:sprint?1.72f:1.f);
        float blend=std::min(dt,std::abs(speed-flySpeed)*.095f/4.6f);
        float next=flySpeed+std::clamp(speed-flySpeed,-dt*4.6f/.095f,dt*4.6f/.095f);
        cam.move(world,input,(next+flySpeed)*.5f*blend+speed*(dt-blend));
        flySpeed=next;
        return;
    }
    flySpeed=0.f;
    bool gliding=cam.traverse.phase==Traverse::Glide;
    if((mouseWalk&&!gliding)||a.cruiseWalk)keys={0,1};
    // In pointer mode a press in the world becomes a floating stick.
    // Its centre is where the press began. A HUD click, manual axis or
    // right-drag cancels it, so neither a route nor a second action leaks.
    bool dragging=!captured&&!manual&&left&&!blockKeys&&
                  (a.pointing()||a.travel.dragLook)&&cam.traverse.controlling();
    if(!dragging)a.drag={};
    else{
        if(clicked){
            int width=0,height=0;
            glfwGetWindowSize(win,&width,&height);
            a.drag.origin={float(clickX),float(clickY)};
            a.drag.radius=glm::clamp(float(std::min(width,height))*.093f,48.f,160.f);
        }
        if(a.drag.radius>0){
            vec2 d=vec2(cursorX,cursorY)-a.drag.origin;
            float radius=glm::length(d)/a.drag.radius;
            float strength=glm::clamp((radius-.105f)/.895f,0.f,1.f);
            a.drag.input=strength>0?glm::normalize(d)*strength:vec2(0);
            keys=a.drag.input*vec2(1,-1);
        }
    }
    TraverseInput action;
    action.axis=keys;
    action.leap=taps[GLFW_KEY_SPACE];
    action.grip=taps[GLFW_KEY_Z]||(controller&&pad.pressed(GLFW_GAMEPAD_BUTTON_LEFT_THUMB));
    // One hand can prepare the grip before running or jumping at a wall.
    // The request is consumed once, so holding Z never drops a new grip
    // or immediately reattaches after an intentional release.
    bool held=down(win,GLFW_KEY_Z)||(controller&&pad.held(GLFW_GAMEPAD_BUTTON_LEFT_THUMB));
    if(action.grip)awaitGrip=held&&!cam.traverse.climbing();
    if(!held||cam.traverse.climbing())awaitGrip=false;
    if(awaitGrip&&cam.traverse.nearby&&!action.leap)action.grip=true;
    action.cruise=taps[GLFW_KEY_X]||(controller&&pad.pressed(GLFW_GAMEPAD_BUTTON_X));
    action.sprint=sprint&&!precise;
    action.precise=precise;
    action.steerToView=mouseWalk;
    if(action.grip||action.leap){a.stopWalking();stride.reset();}
    TravelEvent event;
    bool used=traverse(cam,world,a.options.air,action,dt,event);
    if(cam.traverse.climbing()||event==TravelEvent::Tired)awaitGrip=false;
    switch(event){
        case TravelEvent::Miss:
            if(!awaitGrip)a.notify("再靠近一些，面向墙壁或栏杆");
            break;
        case TravelEvent::Tired:
            a.notify(cam.traverse.inWater()?"慢游或踩水恢复耐力":"耐力不足，在平地休息后再试");break;
        case TravelEvent::Water:
            if(a.travel.hints)a.notify(cam.traverse.swimming()?"进入深水，松开方向键踩水恢复耐力":"浅水可步行，靠近石岸可以攀上去");
            break;
        case TravelEvent::NoRoom:a.notify("空间不足，换个位置再试");break;
        default:break;
    }
    if(used){
        if(!cam.traverse.controlling())a.drag={};
        a.stopWalking();stride.reset();return;
    }
    bool route=a.route.active();
    if(route){
        vec2 step=a.route.direction(world,cam,dt);
        float angle=glm::radians(cam.yaw);
        vec2 right(cosf(angle),sinf(angle));
        keys={glm::dot(step,right),glm::dot(step,vec2(right.y,-right.x))};
        if(a.route.blocked()){
            a.notify("前方无法通行，请换个落点");
            a.route.cancel();
        }
    }
    vec3 before=cam.eye;
    stride.move(world,cam,keys,a.travel.walkSpeed,sprint,precise,dt,!route&&a.travel.assist,!route);
    trackFoot(cam,world,before,dt);
    if(cam.traverse.controlling()){a.stopWalking();stride.reset();}
    if(a.cruiseWalk){
        if(glm::distance(cam.eye,before)<dt*.055f)stalled+=dt;
        else stalled=0;
        if(stalled>.18f){a.cruiseWalk=false;stalled=0;}
    }
}
void Controls::look(GLFWwindow* win,App& a,float dt){
    auto& cam=a.camera;
    vec2 mouse{};
    if(captured){
        double x=0,y=0;
        glfwGetCursorPos(win,&x,&y);
        double dx=x-prevX,dy=y-prevY;
        prevX=x;prevY=y;
        // Some absolute pointers send desktop coordinates as raw counts.
        if(std::max(std::abs(dx),std::abs(dy))>4096){
            if(glfwRawMouseMotionSupported())glfwSetInputMode(win,GLFW_RAW_MOUSE_MOTION,GLFW_FALSE);
        }else{
            mouse=vec2(float(dx),-float(dy));
            float amount=glm::length(mouse);
            if(amount>1.5f)a.padActive=false;
            if(glfwGetMouseButton(win,GLFW_MOUSE_BUTTON_RIGHT)){
                dragDistance+=amount;
                if(dragDistance>=3.f)rightMoved=true;
            }
        }
    }
    auto arrows=[&](int plus,int minus){return float(down(win,plus))-down(win,minus);};
    vec2 keys=blockLook?vec2{}:vec2(arrows(GLFW_KEY_RIGHT,GLFW_KEY_LEFT),arrows(GLFW_KEY_UP,GLFW_KEY_DOWN));
    bool controller=a.travel.padEnabled&&pad.ready&&!blockStick;
    vec2 analog=controller?pad.look:vec2{};
    float flip=a.travel.invertY?-1.f:1.f;
    vec2 delta=mouse*((cam.inspecting?.046f:.060f)*a.travel.sensitivity);
    delta+=dt*analog*(cam.inspecting?vec2(96,66):vec2(136,93))*a.travel.padSensitivity;
    delta.y*=flip;
    delta+=dt*keys*(cam.inspecting?vec2(54,38):vec2(64,50));
    if(controller){
        scroll+=dt*6.f*(int(pad.held(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER))-
                        int(pad.held(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER)));
        resetZoom|=pad.pressed(GLFW_GAMEPAD_BUTTON_RIGHT_THUMB);
    }
    if(cam.inspecting){
        cam.inspectYaw+=delta.x;
        cam.inspectPitch=glm::clamp(cam.inspectPitch+delta.y,-33.f,12.f);
        cam.inspectDistance=resetZoom?portraitDefault:
            glm::clamp(cam.inspectDistance-.165f*scroll,portraitMin,portraitMax);
        zoomLeft=0;
        return;
    }
    if(!cam.tour){
        cam.yaw+=delta.x;
        cam.pitch=cam.following()?glm::clamp(cam.pitch+delta.y,-64.f,43.f):
                                   glm::clamp(cam.pitch+delta.y,-pitchLimit,pitchLimit);
    }
    if(cam.following()){
        cam.followDistance=resetZoom?followDefault:glm::clamp(cam.followDistance-.22f*scroll,followMin,followMax);
        zoomLeft=0;
    }else{
        float target=glm::clamp(cam.fov+zoomLeft-2.f*scroll,minFov,maxFov);
        if(resetZoom)target=defaultFov;
        cam.fov=glm::mix(cam.fov,target,1.f-expf(-dt*16.f));
        if(std::abs(target-cam.fov)<.005f)cam.fov=target;
        zoomLeft=target-cam.fov;
    }
}
void Controls::pick(GLFWwindow* win,App& a,const World& w,Renderer* renderer){
    if(!a.pointing()||blockMouse||a.camera.traverse.controlling())return;
    if(rightReleased&&!rightMoved){a.stopWalking();stride.reset();}
    if(!clicked||captured||rightPressed||!renderer)return;
    a.stopWalking();stride.reset();
    int width=0,height=0;
    glfwGetWindowSize(win,&width,&height);
    if(width<=0||height<=0)return;
    vec3 hit;
    if(a.options.debug||!renderer->groundHit(vec2(clickX/width,clickY/height),hit)||
       !a.route.start(w,a.camera,hit)){
        a.notify(a.options.debug?"按 G 回到最终画面后再选点":"请点附近可走的路面或台阶");
    }
}
void Controls::interact(App& a,World& w){
    auto& cam=a.camera;
    if(cam.fly||cam.tour||cam.inspecting||cam.traverse.controlling())return;
    a.stopWalking();stride.reset();
    if(!cam.boat.active()&&w.nearbyDoor(cam.feet())>=0){
        if(!w.toggleDoor(cam.feet()))a.notify("请先离开门槛，再关门");
    }else if(nearBell(cam)){
        if(a.time-a.options.bellStrike>1.82f){
            a.options.bellStrike=a.time;
            strikeBell();
        }
    }else if(nearbyPier(cam)>=0){
        if(usePier(cam,w)){
            if(cam.boat.state==Canoe::Calling)a.notify("小舟正在驶来，可先在岸上走走");
        }else if(cam.boat.state==Canoe::Paddling)a.notify("沿石阶平行靠岸，再试一次");
    }else if(cam.boat.state==Canoe::Paddling)a.notify("靠近河埠石阶后再上岸");
}
void Controls::shortcuts(GLFWwindow* win,App& a){
    // Wait for release before showing a panel. Its first row must not
    // inherit the same press or close again on an outside click.
    if(a.menu||captured||!a.hud||taps[GLFW_KEY_TAB]||taps[GLFW_KEY_ESCAPE]){
        pendingPage=-1;
        return;
    }
    if(pendingPage>=0){
        if(!holdingMouse(win)){
            a.page=pendingPage;pendingPage=-1;
            a.menu=true;
        }
        return;
    }
    if(!clicked||blockMouse)return;
    switch(a.shortcuts.at({clickX,clickY})){
        case HudButtons::Panel: pendingPage=a.page;break;
        case HudButtons::Plan: pendingPage=4;break;
        case HudButtons::View: taps[GLFW_KEY_P]=true;break;
        case HudButtons::WalkMode: taps[GLFW_KEY_Q]=true;break;
        case HudButtons::Cruise: taps[GLFW_KEY_X]=true;break;
        case HudButtons::Leap: taps[GLFW_KEY_SPACE]=true;break;
        case HudButtons::Grip: taps[GLFW_KEY_Z]=true;break;
        case HudButtons::Stop: a.stopWalking();stride.reset();break;
        default:return;
    }
    if(pendingPage>=0)a.stopWalking();
    clicked=false;blockMouse=true;
}
void Controls::menuInput(GLFWwindow* win,App& a,float dt){
    auto& panel=a.panel;
    bool controller=(a.travel.padEnabled||menuPad)&&pad.ready;
    auto held=[&](int button){return controller&&pad.held(button);};
    auto press=[&](int button){return controller&&pad.pressed(button);};
    int turn=(taps[GLFW_KEY_E]||press(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER))-
             (taps[GLFW_KEY_Q]||press(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER));
    if(turn)a.page=(a.page+turn+menuPages)%menuPages;
    if(taps[GLFW_KEY_M])a.page=4;
    if(taps[GLFW_KEY_EQUAL]||taps[GLFW_KEY_KP_ADD])a.zoomUI(panel.zoom+1);
    if(taps[GLFW_KEY_MINUS]||taps[GLFW_KEY_KP_SUBTRACT])a.zoomUI(panel.zoom-1);
    if(taps[GLFW_KEY_0])a.zoomUI(1);
    auto key=[&](int k){return taps[k]||down(win,k);};
    auto direction=[&](int k,int button){return key(k)||held(button);};
    vec2 stick=controller&&!blockStick?pad.move:vec2{};
    int dx=(direction(GLFW_KEY_RIGHT,GLFW_GAMEPAD_BUTTON_DPAD_RIGHT)||stick.x>.46f)-
           (direction(GLFW_KEY_LEFT,GLFW_GAMEPAD_BUTTON_DPAD_LEFT)||stick.x<-.46f);
    int dy=(direction(GLFW_KEY_DOWN,GLFW_GAMEPAD_BUTTON_DPAD_DOWN)||stick.y<-.46f)-
           (direction(GLFW_KEY_UP,GLFW_GAMEPAD_BUTTON_DPAD_UP)||stick.y>.46f);
    if(dy&&dx){
        if(std::abs(stick.x)>std::abs(stick.y))dy=0;
        else dx=0;
    }
    int command=dx+dy*2;
    bool pulse=taps[GLFW_KEY_LEFT]||taps[GLFW_KEY_RIGHT]||taps[GLFW_KEY_UP]||taps[GLFW_KEY_DOWN]||
        press(GLFW_GAMEPAD_BUTTON_DPAD_UP)||press(GLFW_GAMEPAD_BUTTON_DPAD_DOWN)||
        press(GLFW_GAMEPAD_BUTTON_DPAD_LEFT)||press(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT);
    if(command!=repeating||pulse){
        repeating=command;repeatDelay=.33f;
    }else if(command){
        repeatDelay-=dt;
        if(repeatDelay>0.f)dx=dy=0;
        else repeatDelay+=dx?.071f:.118f;
    }
    if(taps[GLFW_KEY_HOME])dy=-999;
    if(taps[GLFW_KEY_END])dy=999;
    if(turn)panel.navigating=panel.ensureVisible=true;
    panel.step(dx,dy,taps[GLFW_KEY_ENTER]||taps[GLFW_KEY_KP_ENTER]||taps[GLFW_KEY_SPACE]||
               press(GLFW_GAMEPAD_BUTTON_A));
    if(clicked||scroll!=0||rightPressed||(pointerMoved&&!a.padActive&&!dx&&!dy&&!turn))panel.navigating=false;
}
void Controls::update(GLFWwindow* win,App& a,World& w,float dt,Renderer* renderer){
    dt=glm::clamp(dt,0.f,.05f);
    pad.poll(focused,dt,readPad);
    if(a.padConnected&&!pad.connected){a.cruiseWalk=false;a.camera.traverse.autoUp=false;stride.reset();}
    a.padConnected=pad.connected;
    bool controller=pad.ready&&(a.travel.padEnabled||(a.menu&&menuPad));
    if(!pad.ready||!controller)a.padActive=false;
    if(pad.move==vec2{}&&pad.look==vec2{}&&!pad.held(GLFW_GAMEPAD_BUTTON_A)&&
       !pad.held(GLFW_GAMEPAD_BUTTON_B)&&!pad.held(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER)&&
       !pad.held(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER))blockStick=false;
    if(!lookKeys(win))blockLook=false;
    if(!down(win,GLFW_KEY_Q)&&!down(win,GLFW_KEY_E))blockLift=false;
    if(!walkingKeys(win))blockKeys=false;
    if(!holdingMouse(win))blockMouse=false;
    if(needOrigin||!focused||a.menu||!a.camera.traverse.controlling())a.drag={};
    if(needOrigin){a.stopWalking();a.camera.traverse.autoUp=false;stride.reset();}
    a.panel.clear();
    if(!focused){
        reset();a.stopWalking();syncCursor(win,a);return;
    }
    if(controller){
        bool active=pad.move!=vec2{}||pad.look!=vec2{}||pad.rightTrigger>.1f||pad.leftTrigger>.1f;
        for(int k=0;k<=GLFW_GAMEPAD_BUTTON_LAST;k++)active|=pad.pressed(k);
        if(active)a.padActive=true;
    }
    if(clicked||rightPressed||pointerMoved||scroll!=0||std::any_of(taps.begin(),taps.end(),[](bool v){return v;}))
        a.padActive=false;
    auto press=[&](int button){return controller&&pad.pressed(button);};
    auto& cam=a.camera;
    bool wasMenu=a.menu;
    shortcuts(win,a);
    if(taps[GLFW_KEY_F11]||a.toggleFullscreen){
        a.toggleFullscreen=false;
        fullscreen(win);a.stopWalking();dt=0;
        a.panel.ensureVisible=true;
    }
    a.fullscreen=glfwGetWindowMonitor(win)!=nullptr;
    if(taps[GLFW_KEY_F12])a.save=true;
    if(taps[GLFW_KEY_TAB]||press(GLFW_GAMEPAD_BUTTON_START))a.menu=!a.menu;
    if(taps[GLFW_KEY_ESCAPE]||(!cam.fly&&press(GLFW_GAMEPAD_BUTTON_B))||(a.menu&&press(GLFW_GAMEPAD_BUTTON_B))){
        if(wasMenu||a.menu)a.menu=false;
        else if(cam.inspecting)cam.inspect();
        else if(cam.traverse.controlling()){
            if(press(GLFW_GAMEPAD_BUTTON_B)){
                if(cam.traverse.inWater())cam.traverse.autoUp=false;
                if(cam.traverse.phase==Traverse::Glide)taps[GLFW_KEY_SPACE]=true;
                if(cam.traverse.phase==Traverse::Climb)taps[GLFW_KEY_Z]=true;
            }else a.menu=true;
        }
        else if(a.route.active()||a.cruiseWalk){a.stopWalking();stride.reset();}
        else if(taps[GLFW_KEY_ESCAPE])glfwSetWindowShouldClose(win,1);
    }
    if(a.menu||wasMenu){
        a.drag={};
        // Don't leak a change of page, slider adjustment or close gesture
        // into the live camera, a door, the ship's rudder or the next frame.
        syncCursor(win,a);
        if(a.menu&&wasMenu)menuInput(win,a,dt);
        else repeating=0;
        a.stopWalking();stride.reset();flySpeed=zoomLeft=0;
        clearEvents();return;
    }
    if(taps[GLFW_KEY_M]||press(GLFW_GAMEPAD_BUTTON_BACK))a.minimap=!a.minimap;
    if(taps[GLFW_KEY_H])a.hud=!a.hud;
    if(taps[GLFW_KEY_K]||(taps[GLFW_KEY_SPACE]&&(cam.fly||cam.boat.active()||cam.inspecting)))
        a.clock.running=!a.clock.running;
    if(taps[GLFW_KEY_C]){a.stopWalking();cam.toggleTour(w);}
    if(taps[GLFW_KEY_B]||press(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT))a.options.air.choose(a.options.air.mode+1);
    if(taps[GLFW_KEY_F]||press(GLFW_GAMEPAD_BUTTON_DPAD_UP)){a.stopWalking();cam.toggleFlight(w);}
    if((taps[GLFW_KEY_J]||press(GLFW_GAMEPAD_BUTTON_DPAD_DOWN))&&!cam.fly&&!cam.tour&&!cam.boat.active()){
        a.stopWalking();cam.inspect();zoomLeft=scroll=0;
    }
    if(taps[GLFW_KEY_P]||press(GLFW_GAMEPAD_BUTTON_Y)){
        cam.perspective(w,!cam.following());
        zoomLeft=scroll=0;
    }
    if(taps[GLFW_KEY_R]){
        a.stopWalking();cam.jump(startView);cam.fov=defaultFov;cam.followDistance=followDefault;
        a.landmark=startView;a.options.debug=0;
        reset();
    }
    if(taps[GLFW_KEY_T]||press(GLFW_GAMEPAD_BUTTON_DPAD_LEFT))a.clock.choose(int(a.clock.seasonTarget)+1);
    if(taps[GLFW_KEY_V]){a.stopWalking();cam.jump(a.landmark=(a.landmark+1)%int(views.size()));}
    if(taps[GLFW_KEY_G])a.options.debug=(a.options.debug+1)%7;
    for(int i=0;i<4;i++)if(taps[GLFW_KEY_1+i]){a.options.style=i;a.options.debug=0;}
    int dir=int(down(win,GLFW_KEY_RIGHT_BRACKET))-int(down(win,GLFW_KEY_LEFT_BRACKET));
    if(dir)a.clock.hour=fmodf(a.clock.hour+24+dt*dir*2.2f,24.f);
    if(!cam.fly&&!cam.tour&&!cam.inspecting&&!cam.boat.active()){
        if(taps[GLFW_KEY_Q]){
            a.travel.clickWalk=!a.travel.clickWalk;
            a.stopWalking();stride.reset();
            a.notify(a.travel.clickWalk?"左键点地行走，右键拖动环视":"键鼠行走");
        }
        if(!cam.traverse.controlling()&&!taps[GLFW_KEY_Z]&&!press(GLFW_GAMEPAD_BUTTON_LEFT_THUMB)&&
           (taps[GLFW_KEY_X]||press(GLFW_GAMEPAD_BUTTON_X))){
            a.route.cancel();a.cruiseWalk=!a.cruiseWalk;stalled=0;
            if(!a.cruiseWalk)stride.reset();
        }
    }
    syncCursor(win,a);
    look(win,a,dt);
    const auto& rect=a.actionRect;
    bool action=clicked&&!blockMouse&&!captured&&a.hud&&HudButtons::contains(rect,{clickX,clickY});
    bool contextual=cam.boat.active()||(!cam.traverse.controlling()&&
        (w.nearbyDoor(cam.feet())>=0||nearBell(cam)||nearbyPier(cam)>=0));
    bool accept=press(GLFW_GAMEPAD_BUTTON_A)&&!blockStick;
    if(accept&&!contextual&&!cam.fly&&!cam.tour&&!cam.inspecting)taps[GLFW_KEY_SPACE]=true;
    if(taps[GLFW_KEY_E]||(accept&&contextual)||action)interact(a,w);
    else pick(win,a,w,renderer);
    walk(win,a,w,dt);
    if(cam.tour)cam.cruise(dt);
    w.tickDoors(dt,cam.feet());
    a.guide.visit(cam,a.time);
    clearEvents();
}
} // namespace zh
