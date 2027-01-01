#include "controls.hpp"
#include "traversal.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
using Act=Action;
unsigned activeContext(const App& a){
    auto& c=a.camera;
    if(a.menu)return Panel;
    if(c.boat.active())return Row;
    if(c.tour)return Route;
    if(c.fly)return Fly;
    if(c.inspecting)return Portrait;
    if(c.traverse.climbing())return Cliff;
    if(c.traverse.phase==Traverse::Glide)return Wing;
    if(c.traverse.flying())return Fall;
    return c.traverse.inWater()?Wet:Foot;
}
bool inside(const std::array<float,4>& b,vec2 p){
    return p.x>=b[0]&&p.y>=b[1]&&p.x<b[2]&&p.y<b[3];
}
}
Action Controls::jump()const{
    switch(context){
        case Wet:return Act::Stroke;
        case Cliff:return Act::Kick;
        case Fall:return Act::Deploy;
        case Wing:return Act::Fold;
        default:return Act::Jump;
    }
}
Action Controls::cruise()const{
    return context==Cliff?Act::ClimbAuto:context==Wet?Act::SwimAuto:Act::Auto;
}
Action Controls::directions()const{
    switch(context){
        case Wet:return Act::SwimUp;
        case Cliff:return Act::ClimbUp;
        case Row:return Act::Paddle;
        case Wing:return Act::Dive;
        default:return Act::Forward;
    }
}
vec2 Controls::axes(Action first,bool analog){
    auto amount=[&](int d){
        auto& s=input(Act(index(first)+d));
        return analog?s.analog:s.keyboard;
    };
    return {amount(3)-amount(2),amount(0)-amount(1)};
}
bool Controls::sharedHit(const App& a,Action x,Action y){
    if(!input(x).padHit||!input(y).padHit)return false;
    for(int i=keysPerAction;i<slotsPerAction;i++){
        int k=a.keys.get(x,i);
        if(!k||!pressed[k]||blocked[k])continue;
        for(int j=keysPerAction;j<slotsPerAction;j++)if(a.keys.get(y,j)==k)return true;
    }
    return false;
}
void Controls::event(int k,bool on){
    if(k<=0||k>=key::end)return;
    if(on){
        latest=k;pressed[k]=true;
        atPress[k]={float(cursorX),float(cursorY)};
    }else released[k]=true;
    pressure[k]=on?1.f:0.f;
    digital[k]=on;
}
void Controls::quarantine(){
    // Consume every key held across a context boundary, including a
    // trigger or the key just assigned to the next action.
    for(int k=1;k<key::end;++k)blocked[k]=pressure[k]>0;
    signals.fill({});
}
void Controls::pollInputs(App& a,float dt){
    auto& e=a.editor;
    e.feedbackTime=std::max(0.f,e.feedbackTime-dt);
    e.shield=false;e.pointer={float(cursorX),float(cursorY)};
    a.clearMapPin=false;
    context=activeContext(a);
    pad.poll(focused,dt,readPad);
    if(a.padConnected&&!pad.connected){
        a.cruiseWalk=false;a.camera.traverse.autoUp=false;stride.reset();
        if(e.active()&&e.pad){e.cancel();e.message("手柄已断开");}
    }
    a.padConnected=pad.connected;
    bool controller=pad.ready&&(a.travel.padEnabled||(a.menu&&menuPad));
    if(!controller)a.padActive=false;
    bool desktop=latest!=0||pointerMoved||scroll!=0;
    auto sample=[&](int k,float value){
        value=std::max(0.f,value);
        bool on=value>(key::stick(k)?(digital[k]?.33f:.46f):(digital[k]?.17f:.26f));
        if(on!=digital[k])event(k,on);
        pressure[k]=value;
        if(controller&&value>.1f)a.padActive=true;
    };
    for(int i=0;i<=GLFW_GAMEPAD_BUTTON_LAST;++i)sample(key::pad+i,pad.held(i)?1.f:0.f);
    sample(key::lt,pad.leftTrigger);sample(key::rt,pad.rightTrigger);
    auto stick=[&](int k,vec2 v){
        sample(k,v.y);sample(k+1,-v.y);sample(k+2,-v.x);sample(k+3,v.x);
    };
    stick(key::lsUp,pad.move);stick(key::rsUp,pad.look);
    if(desktop)a.padActive=false;
    if(scroll!=0){
        int k=scroll>0?key::wheelUp:key::wheelDown;
        pressed[k]=true;
        latest=k;
    }
    // Unblock on release, not on the next context change. Ignore the
    // release itself (notably a right-button stop or a new HUD click).
    for(int k=1;k<key::end;++k)if(blocked[k]&&pressure[k]==0){
        blocked[k]=pressed[k]=released[k]=false;
        if(latest==k)latest=0;
    }
    signals.fill({});
    if(e.active())return;
    for(int i=0;i<actionCount;++i){
        if(!(spec(Act(i)).contexts&context))continue;
        auto& s=signals[i];
        for(int j=0;j<slotsPerAction;++j){
            int k=a.keys.get(Act(i),j);
            if(!k||blocked[k])continue;
            if(key::controller(k)){
                if(!controller)continue;
                s.analog=std::max(s.analog,pressure[k]);
                s.padHit|=pressed[k];
            }else{
                s.keyboard=std::max(s.keyboard,pressure[k]);
                s.hit|=pressed[k];
                if(key::wheel(k)&&pressed[k])s.wheel+=std::abs(scroll);
            }
            s.held|=digital[k];s.released|=released[k];
            if(Act(i)==Act::Lead&&pressed[k]){clickX=atPress[k].x;clickY=atPress[k].y;}
        }
    }
    clicked=tap(Act::Lead);
    rightPressed=tap(Act::Orbit);
    rightReleased=input(Act::Orbit).released&&!held(Act::Orbit);
    if(rightPressed){rightMoved=false;dragDistance=0;}
    resetZoom=tap(Act::Center);
    hudClick=pressed[key::mouse]&&!blocked[key::mouse];
    hudPosition=atPress[key::mouse];
}
bool Controls::capture(App& a,float dt){
    auto& e=a.editor;
    if(!e.active())return false;
    if(!a.menu||!focused){e.cancel();return true;}
    e.shield=true;
    auto button=[&](int i){return pressed[key::mouse]&&inside(e.buttons[i],atPress[key::mouse]);};
    auto command=[&](Action action){
        for(int i=0;i<slotsPerAction;++i){
            int k=a.keys.get(action,i);
            if(k&&!blocked[k]&&pressed[k])return true;
        }
        return false;
    };
    if(e.phase!=BindingEditor::Listen){
        if(button(2))e.cancel();
        else if(button(0))e.commit(a.keys);
        else if(command(Act::Back))e.cancel();
        else if(command(Act::Confirm))e.commit(a.keys);
    }else if(button(2))e.cancel();
    else if(button(0))e.submit(a.keys,0);
    else if(button(1))e.submit(a.keys,spec(e.slot.action).defaults[e.slot.column]);
    else{
        // A short press edits the captured slot without a mouse.
        // Deliberate holds make the same keys available for assignment.
        int k=e.heldSpecial?e.heldSpecial:latest;
        if(!k||blocked[k])return true;
        bool isPad=key::controller(k);
        bool quit=k==GLFW_KEY_ESCAPE||(e.pad&&k==key::pad+GLFW_GAMEPAD_BUTTON_B);
        bool erase=k==GLFW_KEY_BACKSPACE||(e.pad&&k==key::pad+GLFW_GAMEPAD_BUTTON_X);
        bool restore=k==GLFW_KEY_DELETE||(e.pad&&k==key::pad+GLFW_GAMEPAD_BUTTON_Y);
        if(quit||erase||restore){
            e.heldSpecial=k;
            e.heldTime+=dt;
            if(e.heldTime>=.55f&&e.pad==isPad)e.submit(a.keys,k);
            else if(released[k]||!digital[k]){
                if(quit)e.cancel();
                else e.submit(a.keys,restore?spec(e.slot.action).defaults[e.slot.column]:0);
            }
        }else if(pressed[k])e.submit(a.keys,k);
    }
    return true;
}
void Controls::reset(){
    needOrigin=true;awaitGrip=false;
    flySpeed=stalled=zoomLeft=0;
    repeating=0;repeatDelay=0;pendingPage=-1;
    signals.fill({});
    stride.reset();
    clearEvents();
}
void Controls::clearEvents(){
    scroll=0;resetZoom=false;latest=0;
    pressed.fill(false);released.fill(false);hudClick=false;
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
        if(key>=0&&key<=GLFW_KEY_LAST&&action!=GLFW_REPEAT)controls(w).event(key,action==GLFW_PRESS);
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
        if(button>=0&&button<=GLFW_MOUSE_BUTTON_LAST)c.event(key::mouse+button,action==GLFW_PRESS);
    });
    glfwSetWindowFocusCallback(win,[](GLFWwindow* w,int focus){
        auto& c=controls(w);
        c.focused=focus==GLFW_TRUE;c.reset();c.pad.reset();
        c.blockMouse=true;c.quarantine();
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
    bool mouse=digital[key::mouse]||digital[key::mouse+1]||held(Act::Orbit)||held(Act::Lead);
    if(!mouse)blockMouse=false;
    if(menuCursor!=a.menu){
        a.camera.traverse.autoUp=false;
        awaitGrip=false;
        if(mouse)blockMouse=true;
        quarantine();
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
        (!blockMouse&&held(Act::Orbit)));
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
    auto move=directions();
    vec2 stick=axes(move,true);
    vec2 keys=axes(move,false);
    bool manual=keys!=vec2{}||stick!=vec2{};
    bool left=!blockMouse&&held(Act::Lead);
    bool mouseWalk=left&&!manual&&!a.pointing()&&!a.travel.dragLook&&!cam.fly&&!cam.tour&&!cam.inspecting&&!cam.boat.active();
    if(manual||mouseWalk){a.stopWalking();stalled=0;}
    if(keys==vec2{})keys=stick;
    bool sprint=held(Act::Fast);
    bool precise=held(Act::Slow);
    if(cam.fly||cam.tour||cam.inspecting||cam.boat.active())awaitGrip=false;
    if(cam.boat.state!=Canoe::Moored){
        bool aboard=cam.boat.active();
        paddle(cam,world,precise?.45f*keys:keys,dt,sprint&&!precise);
        if(aboard){stride.reset();a.stopWalking();return;}
    }
    if(cam.tour&&manual){cam.toggleTour(world);stride.reset();}
    if(cam.fly){
        stride.reset();a.stopWalking();
        float lift=float(held(Act::Rise))-float(held(Act::Lower));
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
    bool dragging=!captured&&!manual&&left&&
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
    action.leap=tap(jump());
    action.grip=tap(Act::Grip);
    // Consume a held grip once, even if the approach begins in midair.
    bool wantsGrip=held(Act::Grip);
    if(action.grip)awaitGrip=wantsGrip&&!cam.traverse.climbing();
    if(!wantsGrip||cam.traverse.climbing())awaitGrip=false;
    if(awaitGrip&&cam.traverse.nearby&&!action.leap)action.grip=true;
    action.cruise=tap(cruise());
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
            if(a.travel.hints)a.notify(cam.traverse.swimming()?"进入深水，停止移动可踩水恢复耐力":"浅水可步行，靠近石岸可以攀上去");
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
            if(held(Act::Orbit)){
                dragDistance+=amount;
                if(dragDistance>=3.f)rightMoved=true;
            }
        }
    }
    vec2 keys=axes(Act::LookUp,false);
    vec2 analog=axes(Act::LookUp,true);
    float flip=a.travel.invertY?-1.f:1.f;
    vec2 delta=mouse*((cam.inspecting?.046f:.060f)*a.travel.sensitivity);
    delta+=dt*analog*(cam.inspecting?vec2(96,66):vec2(136,93))*a.travel.padSensitivity;
    delta.y*=flip;
    delta+=dt*keys*(cam.inspecting?vec2(54,38):vec2(64,50));
    auto zoom=[&](Act action){
        auto& s=input(action);
        if(s.wheel==0&&tap(action)&&!s.held)return 1.f;
        return s.wheel+dt*6.f*std::max(s.keyboard,s.analog);
    };
    scroll=zoom(Act::Closer)-zoom(Act::Farther);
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
        a.notify(a.options.debug?"按 "+a.keys.label(Act::Debug)+" 回到最终画面后再选点":"请点附近可走的路面或台阶");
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
void Controls::shortcuts(GLFWwindow*,App& a){
    // Wait for release before showing a panel. Its first row must not
    // inherit the same press or close again on an outside click.
    if(a.menu||captured||!a.hud||tap(Act::Menu)||tap(Act::Back)){
        pendingPage=-1;
        return;
    }
    if(pendingPage>=0){
        if(!digital[key::mouse]&&!held(Act::Lead)){
            a.page=pendingPage;pendingPage=-1;
            a.menu=true;
        }
        return;
    }
    if((!clicked&&!hudClick)||blockMouse)return;
    auto hit=a.shortcuts.at(hudClick?hudPosition:vec2(clickX,clickY));
    if(hit==HudButtons::Count)return;
    signals.fill({});
    scroll=0;resetZoom=false;
    switch(hit){
        case HudButtons::Panel: pendingPage=a.page;break;
        case HudButtons::Plan: pendingPage=4;break;
        case HudButtons::View: input(Act::View).hit=true;break;
        case HudButtons::WalkMode: input(Act::WalkMode).hit=true;break;
        case HudButtons::Cruise: input(cruise()).hit=true;break;
        case HudButtons::Leap: input(jump()).hit=true;break;
        case HudButtons::Grip: input(Act::Grip).hit=true;break;
        case HudButtons::Stop: a.stopWalking();stride.reset();break;
        default:return;
    }
    if(pendingPage>=0)a.stopWalking();
    clicked=hudClick=false;blocked[key::mouse]=digital[key::mouse];blockMouse=true;
}
void Controls::menuInput(GLFWwindow*,App& a,float dt){
    auto& panel=a.panel;
    int turn=int(tap(Act::NextPage))-int(tap(Act::PrevPage));
    if(turn)a.page=(a.page+turn+menuPages)%menuPages;
    if(tap(Act::Map))a.page=4;
    if(tap(Act::Bigger))a.zoomUI(panel.zoom+1);
    if(tap(Act::Smaller))a.zoomUI(panel.zoom-1);
    if(tap(Act::ResetSize))a.zoomUI(1);
    if(a.page==4&&tap(Act::ClearPin))a.clearMapPin=true;
    auto direction=[&](Act k){return tap(k)||held(k);};
    vec2 stick=axes(Act::MenuUp,true);
    int dx=int(direction(Act::MenuRight))-int(direction(Act::MenuLeft));
    int dy=int(direction(Act::MenuDown))-int(direction(Act::MenuUp));
    if(dy&&dx){
        if(std::abs(stick.x)>std::abs(stick.y))dy=0;
        else dx=0;
    }
    int command=dx+dy*2;
    bool pulse=tap(Act::MenuUp)||tap(Act::MenuDown)||tap(Act::MenuLeft)||tap(Act::MenuRight);
    if(command!=repeating||pulse){
        repeating=command;repeatDelay=.33f;
    }else if(command){
        repeatDelay-=dt;
        if(repeatDelay>0.f)dx=dy=0;
        else repeatDelay+=dx?.071f:.118f;
    }
    if(tap(Act::First))dy=-999;
    if(tap(Act::Last))dy=999;
    if(turn)panel.navigating=panel.ensureVisible=true;
    bool confirm=tap(Act::Confirm);
    panel.step(dx,dy,confirm);
    // A remapped navigation or confirm button can itself be a mouse
    // button. Only give focus back to the pointer on an unhandled move.
    if(!dx&&!dy&&!turn&&!confirm&&
       (hudClick||scroll!=0||pressed[key::mouse+1]||(pointerMoved&&!a.padActive)))
        panel.navigating=false;
}
void Controls::update(GLFWwindow* win,App& a,World& w,float dt,Renderer* renderer){
    dt=glm::clamp(dt,0.f,.05f);
    pollInputs(a,dt);
    if(!(digital[key::mouse]||digital[key::mouse+1]||held(Act::Lead)||held(Act::Orbit)))blockMouse=false;
    if(needOrigin||!focused||a.menu||!a.camera.traverse.controlling())a.drag={};
    if(needOrigin){a.stopWalking();a.camera.traverse.autoUp=false;stride.reset();}
    a.panel.clear();
    if(!focused){
        if(a.editor.active())a.editor.cancel();
        reset();a.stopWalking();syncCursor(win,a);return;
    }
    if(capture(a,dt)){
        if(a.editor.phase!=BindingEditor::Listen)quarantine();
        repeating=0;repeatDelay=0;
        syncCursor(win,a);clearEvents();return;
    }
    auto& cam=a.camera;
    bool wasMenu=a.menu;
    shortcuts(win,a);
    bool action=(hudClick||clicked)&&!a.menu&&!blockMouse&&!captured&&a.hud&&
        HudButtons::contains(a.actionRect,hudClick?hudPosition:vec2(clickX,clickY));
    if(action){
        signals.fill({});scroll=0;resetZoom=false;
        blocked[key::mouse]=digital[key::mouse];
        clicked=false;blockMouse=true;
    }
    if(tap(Act::Fullscreen)||a.toggleFullscreen){
        a.toggleFullscreen=false;
        fullscreen(win);a.stopWalking();dt=0;
        a.panel.ensureVisible=true;
    }
    a.fullscreen=glfwGetWindowMonitor(win)!=nullptr;
    if(tap(Act::Shot))a.save=true;
    if(tap(Act::Menu))a.menu=!a.menu;
    bool padBack=input(Act::Back).padHit&&!((context==Fly||context==Route)&&sharedHit(a,Act::Back,Act::Lower));
    if(input(Act::Back).hit||padBack){
        if(wasMenu||a.menu)a.menu=false;
        else if(cam.inspecting)cam.inspect();
        else if(cam.traverse.controlling()){
            if(padBack){
                if(cam.traverse.inWater())cam.traverse.autoUp=false;
                if(cam.traverse.phase==Traverse::Glide)input(Act::Fold).hit=true;
                if(cam.traverse.phase==Traverse::Climb)input(Act::Grip).hit=true;
            }else a.menu=true;
        }
        else if(a.route.active()||a.cruiseWalk){a.stopWalking();stride.reset();}
        else if(input(Act::Back).hit)glfwSetWindowShouldClose(win,1);
    }
    if(a.menu||wasMenu){
        a.drag={};
        // Don't leak a page turn, a remapped slider or the close gesture
        // into the camera, the ship's rudder or a held movement key.
        syncCursor(win,a);
        if(a.menu&&wasMenu)menuInput(win,a,dt);
        else repeating=0;
        a.stopWalking();stride.reset();flySpeed=zoomLeft=0;
        clearEvents();return;
    }
    if(tap(Act::Map))a.minimap=!a.minimap;
    if(tap(Act::Hud))a.hud=!a.hud;
    if(tap(Act::Pause)||tap(Act::PauseAlt))a.clock.running=!a.clock.running;
    if(tap(Act::Tour)){a.stopWalking();cam.toggleTour(w);}
    if(tap(Act::Weather))a.options.air.choose(a.options.air.mode+1);
    if(tap(Act::Flight)){a.stopWalking();cam.toggleFlight(w);}
    if(tap(Act::Inspect)&&!cam.fly&&!cam.tour&&!cam.boat.active()){
        a.stopWalking();cam.inspect();zoomLeft=scroll=0;
    }
    if(tap(Act::View)){
        cam.perspective(w,!cam.following());
        zoomLeft=scroll=0;
    }
    if(tap(Act::Home)){
        a.stopWalking();cam.jump(startView);cam.fov=defaultFov;cam.followDistance=followDefault;
        a.landmark=startView;a.options.debug=0;
        reset();
    }
    if(tap(Act::Season))a.clock.choose(int(a.clock.seasonTarget)+1);
    if(tap(Act::NextView)){a.stopWalking();cam.jump(a.landmark=(a.landmark+1)%int(views.size()));}
    if(tap(Act::Debug))a.options.debug=(a.options.debug+1)%7;
    for(int i=0;i<4;i++)if(tap(Act(index(Act::Photo)+i))){a.options.style=i;a.options.debug=0;}
    int dir=int(held(Act::Later))-int(held(Act::Earlier));
    if(dir)a.clock.hour=fmodf(a.clock.hour+24+dt*dir*2.2f,24.f);
    if(!cam.fly&&!cam.tour&&!cam.inspecting&&!cam.boat.active()){
        if(tap(Act::WalkMode)){
            a.travel.clickWalk=!a.travel.clickWalk;
            a.stopWalking();stride.reset();
            a.notify(a.travel.clickWalk?a.keys.label(Act::Lead)+"点地行走，"+a.keys.label(Act::Orbit)+"拖动环视":"键鼠行走");
        }
        if(!cam.traverse.controlling()&&!tap(Act::Grip)&&tap(cruise())){
            a.route.cancel();a.cruiseWalk=!a.cruiseWalk;stalled=0;
            if(!a.cruiseWalk)stride.reset();
        }
    }
    syncCursor(win,a);
    look(win,a,dt);
    bool contextual=cam.boat.active()||(!cam.traverse.controlling()&&
        (w.nearbyDoor(cam.feet())>=0||nearBell(cam)||nearbyPier(cam)>=0));
    // The default controller layout shares A. Hand an actual interaction
    // precedence only if both bindings came from the very same button.
    bool coupled=sharedHit(a,Act::Jump,Act::Interact);
    if(coupled&&contextual)input(Act::Jump).padHit=false;
    if(action||tap(Act::Dock)||input(Act::Interact).hit||
       (input(Act::Interact).padHit&&(!coupled||contextual)))interact(a,w);
    else pick(win,a,w,renderer);
    walk(win,a,w,dt);
    if(cam.tour)cam.cruise(dt);
    w.tickDoors(dt,cam.feet());
    a.guide.visit(cam,a.time);
    clearEvents();
}
} // namespace zh
