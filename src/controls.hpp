#pragma once
#include "interface.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace zh {
class Controls {
    std::array<bool,GLFW_KEY_LAST+1> taps{};
    bool focused=false,captured=false,needOrigin=true,menuCursor=false,resetZoom=false;
    int x0=0,y0=0,w0=0,h0=0;
    double prevX=0,prevY=0;
    float scroll=0,zoomLeft=0,speed=0;

    static Controls& controls(GLFWwindow* w){
        return *static_cast<Controls*>(glfwGetWindowUserPointer(w));
    }
    void reset(){
        needOrigin=true;
        speed=scroll=zoomLeft=0;
        resetZoom=false;
    }
    void fullscreen(GLFWwindow* win){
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
    static bool down(GLFWwindow* win,int k){return glfwGetKey(win,k)==GLFW_PRESS;}
    void walk(GLFWwindow* win,App& a,const World& world,float dt){
        auto& cam=a.camera;
        vec3 keys(float(down(win,GLFW_KEY_D))-down(win,GLFW_KEY_A),
                  float(down(win,GLFW_KEY_E))-down(win,GLFW_KEY_Q),
                  float(down(win,GLFW_KEY_W))-down(win,GLFW_KEY_S));
        if(!cam.fly)keys.y=0;
        bool sprint=down(win,GLFW_KEY_LEFT_SHIFT)||down(win,GLFW_KEY_RIGHT_SHIFT);
        if(cam.boat.state!=Canoe::Moored){
            bool aboard=cam.boat.active();
            paddle(cam,world,{keys.x,keys.z},dt,sprint);
            if(aboard){speed=0;return;}
        }
        if(glm::dot(keys,keys)==0){speed=0;return;}
        if(cam.tour){cam.toggleTour(world);speed=0;}
        float base=cam.fly?4.6f:a.travel.walkSpeed;
        float goal=base*(sprint?1.72f:1.f);
        if(!cam.fly){
            vec3 foot=cam.feet();
            vec2 p(foot.x,foot.z);
            float angle=glm::radians(cam.yaw);
            vec2 v=glm::normalize(vec2(keys.x*cosf(angle)+keys.z*sinf(angle),
                                      keys.x*sinf(angle)-keys.z*cosf(angle)));
            auto run=world.stepAt(p,foot.y);
            // Leave a braking distance in front of the bottom and top
            // treads. A fast approach can cover .29 m in one long frame.
            if(!run&&sprint){
                // Keep this probe fixed through the deceleration: shrinking
                // it with speed can drop the stair for one frame and reapply
                // sprint at the very first riser.
                if(auto next=world.stepAt(p+v*.40f,foot.y)){
                    auto local=next->local(p);
                    float along=glm::dot(v,next->forward);
                    if(next->count>1&&std::abs(along)>.68f&&
                       ((local.y<0&&along>0)||(local.y>next->run*next->count&&along<0)))run=next;
                }
            }
            if(run){
                float across=std::abs(glm::dot(v,run->forward));
                float grade=run->rise/run->run;
                goal*=glm::mix(1.f,glm::clamp(1.f-.64f*grade,.53f,.90f),across);
                if(run->count>1){
                    float limit=grade>.50f?(sprint?2.10f:1.24f):(sprint?2.28f:1.47f);
                    goal=std::min(goal,limit);
                }
            }
        }
        // Integrate a brief speed ramp, with no drift after the keys are released.
        float ramp=std::min(dt,std::abs(goal-speed)*.095f/base);
        float next=speed+glm::clamp(goal-speed,-dt*base/.095f,dt*base/.095f);
        float distance=(speed+next)*.5f*ramp+goal*(dt-ramp);
        speed=next;
        if(distance>0)cam.move(world,keys,distance);
    }
    void look(GLFWwindow* win,App& a,float dt){
        auto& cam=a.camera;
        double x=0,y=0;
        if(captured){
            glfwGetCursorPos(win,&x,&y);
            double dx=x-prevX,dy=y-prevY;
            prevX=x;prevY=y;
            // Some remote/absolute pointers send a desktop coordinate as a raw count.
            if(std::max(std::abs(dx),std::abs(dy))>4096){
                if(glfwRawMouseMotionSupported())glfwSetInputMode(win,GLFW_RAW_MOUSE_MOTION,GLFW_FALSE);
                dx=dy=0;
            }
            x=dx;y=dy;
        }
        if(cam.inspecting){
            float gain=.046f*a.travel.sensitivity;
            cam.inspectYaw+=float(x)*gain+dt*54.f*(int(down(win,GLFW_KEY_RIGHT))-int(down(win,GLFW_KEY_LEFT)));
            float pitch=cam.inspectPitch-float(y)*gain+dt*38.f*(int(down(win,GLFW_KEY_UP))-int(down(win,GLFW_KEY_DOWN)));
            cam.inspectPitch=glm::clamp(pitch,-33.f,12.f);
            cam.inspectDistance=resetZoom?portraitDefault:
                glm::clamp(cam.inspectDistance-.165f*scroll,portraitMin,portraitMax);
            zoomLeft=0;
            return;
        }
        if(!cam.tour){
            float gain=.060f*a.travel.sensitivity;
            cam.yaw+=float(x)*gain+dt*64.f*(int(down(win,GLFW_KEY_RIGHT))-int(down(win,GLFW_KEY_LEFT)));
            float pitch=cam.pitch-float(y)*gain+dt*50.f*(int(down(win,GLFW_KEY_UP))-int(down(win,GLFW_KEY_DOWN)));
            // Stop at the actual orbit limits. Extra mouse travel at the pole
            // must not create a dead zone on the way back.
            cam.pitch=cam.following()?glm::clamp(pitch,-64.f,43.f):glm::clamp(pitch,-pitchLimit,pitchLimit);
        }
        if(cam.following()){
            cam.followDistance=resetZoom?followDefault:
                glm::clamp(cam.followDistance-.22f*scroll,followMin,followMax);
            zoomLeft=0;
        }else{
            float target=glm::clamp(cam.fov+zoomLeft-2.f*scroll,minFov,maxFov);
            if(resetZoom)target=defaultFov;
            cam.fov=glm::mix(cam.fov,target,1.f-expf(-dt*16.f));
            if(std::abs(target-cam.fov)<.005f)cam.fov=target;
            zoomLeft=target-cam.fov;
        }
    }
public:
    // Install before ImGui. Its GLFW backend chains these callbacks.
    void attach(GLFWwindow* win){
        focused=glfwGetWindowAttrib(win,GLFW_FOCUSED)==GLFW_TRUE;
        glfwSetWindowUserPointer(win,this);
        glfwSetKeyCallback(win,[](GLFWwindow* w,int key,int,int action,int){
            if(key>=0&&key<=GLFW_KEY_LAST&&action==GLFW_PRESS)controls(w).taps[key]=true;
        });
        glfwSetScrollCallback(win,[](GLFWwindow* w,double,double y){
            controls(w).scroll+=float(y);
        });
        glfwSetMouseButtonCallback(win,[](GLFWwindow* w,int button,int action,int){
            if(action==GLFW_PRESS&&button==GLFW_MOUSE_BUTTON_MIDDLE)controls(w).resetZoom=true;
        });
        glfwSetWindowFocusCallback(win,[](GLFWwindow* w,int focus){
            auto& c=controls(w);
            c.focused=focus==GLFW_TRUE;c.reset();c.taps.fill(false);
        });
        glfwSetFramebufferSizeCallback(win,[](GLFWwindow* w,int,int){controls(w).reset();});
        if(glfwRawMouseMotionSupported())glfwSetInputMode(win,GLFW_RAW_MOUSE_MOTION,GLFW_TRUE);
    }
    void show(GLFWwindow* win,App& a){
        glfwShowWindow(win);
        focused=glfwGetWindowAttrib(win,GLFW_FOCUSED)==GLFW_TRUE;
        syncCursor(win,a);
    }
    void detach(GLFWwindow* win){
        glfwSetFramebufferSizeCallback(win,nullptr);
        glfwSetWindowFocusCallback(win,nullptr);
        glfwSetKeyCallback(win,nullptr);
        glfwSetMouseButtonCallback(win,nullptr);
        glfwSetScrollCallback(win,nullptr);
        glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
        glfwSetWindowUserPointer(win,nullptr);
    }
    void syncCursor(GLFWwindow* win,App& a){
        a.focused=focused;
        bool grab=a.focused&&!a.menu&&(!a.travel.dragLook||
                            glfwGetMouseButton(win,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS);
        if(needOrigin||captured!=grab||menuCursor!=a.menu){
            glfwSetInputMode(win,GLFW_CURSOR,grab?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);
            if(a.focused&&a.menu&&!menuCursor){
                // GLFW restores the position from before launch, possibly outside our window.
                int width,height;
                glfwGetWindowSize(win,&width,&height);
                glfwSetCursorPos(win,width-std::min(width/2,220),std::min(height/2,100));
            }
            glfwGetCursorPos(win,&prevX,&prevY);
            captured=grab;needOrigin=false;menuCursor=a.menu;
        }
    }
    void update(GLFWwindow* win,App& a,World& w,float dt){
        // Never replay a resize, lost frame or breakpoint as a large camera step.
        dt=glm::clamp(dt,0.f,.05f);
        auto& cam=a.camera;
        auto pressed=[&](int key){return taps[key];};
        if(!focused){
            reset();taps.fill(false);syncCursor(win,a);return;
        }
        if(pressed(GLFW_KEY_F11)){fullscreen(win);dt=0;}
        if(pressed(GLFW_KEY_M))a.minimap=!a.minimap;
        if(pressed(GLFW_KEY_TAB))a.menu=!a.menu;
        if(pressed(GLFW_KEY_ESCAPE)){
            if(a.menu)a.menu=false;
            else if(cam.inspecting)cam.inspect();
            else glfwSetWindowShouldClose(win,1);
        }
        if(pressed(GLFW_KEY_H))a.hud=!a.hud;
        if(pressed(GLFW_KEY_F12))a.save=true;
        if(pressed(GLFW_KEY_SPACE))a.clock.running=!a.clock.running;
        if(pressed(GLFW_KEY_C))cam.toggleTour(w);
        if(pressed(GLFW_KEY_B))a.options.air.choose(a.options.air.mode+1);
        if(pressed(GLFW_KEY_F))cam.toggleFlight(w);
        if(pressed(GLFW_KEY_J)&&!cam.fly&&!cam.tour&&!cam.boat.active()){
            cam.inspect();a.menu=false;zoomLeft=scroll=0;
        }
        if(pressed(GLFW_KEY_P)){
            cam.perspective(w,!cam.following());
            zoomLeft=scroll=0;
        }
        if(pressed(GLFW_KEY_R)){
            cam.jump(startView);cam.fov=defaultFov;cam.followDistance=followDefault;
            a.landmark=startView;a.options.debug=0;
            reset();
        }
        if(pressed(GLFW_KEY_T))a.clock.choose(int(a.clock.seasonTarget)+1);
        if(pressed(GLFW_KEY_V))cam.jump(a.landmark=(a.landmark+1)%int(views.size()));
        if(pressed(GLFW_KEY_G))a.options.debug=(a.options.debug+1)%7;
        for(int i=0;i<4;i++)if(pressed(GLFW_KEY_1+i)){a.options.style=i;a.options.debug=0;}
        int dir=int(down(win,GLFW_KEY_RIGHT_BRACKET))-int(down(win,GLFW_KEY_LEFT_BRACKET));
        if(dir)a.clock.hour=fmodf(a.clock.hour+24+dt*dir*2.2f,24.f);
        syncCursor(win,a);
        if(a.focused&&!a.menu){
            look(win,a,dt);
            if(pressed(GLFW_KEY_E)&&!cam.fly&&!cam.tour&&!cam.inspecting){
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
                    }else if(cam.boat.state==Canoe::Paddling)a.notify("沿石阶平行靠岸，再按 E");
                }else if(cam.boat.state==Canoe::Paddling)a.notify("靠近河埠石阶，再按 E 上岸");
            }
            walk(win,a,w,dt);
            if(cam.tour)cam.cruise(dt);
        }else speed=zoomLeft=0;
        w.tickDoors(dt,cam.feet());
        a.guide.visit(cam,a.time);
        scroll=0;resetZoom=false;taps.fill(false);
    }
};
}
