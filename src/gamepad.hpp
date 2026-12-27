#pragma once
#include "world.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace zh {
// Both local sticks use +X right, +Y up. Buttons are GLFW's standard
// gamepad indices. This sampler owns no GLFW callback and emits no events.
class Gamepad {
    std::array<bool,GLFW_GAMEPAD_BUTTON_LAST+1> down{},rising{};
    int device=-1;
    float retry=0;
    bool leftArmed=false,rightArmed=false;

    static vec2 stick(float x,float y,float deadZone,float curve){
        vec2 v{x,-y};
        float r=glm::length(v);
        if(!(r>deadZone)||!std::isfinite(r))return {};
        float u=std::min(1.f,(r-deadZone)/(.97f-deadZone));
        // Radial dead zone preserves direction, including along diagonals.
        // The linear component allows small first movements near the centre.
        return v*(u*(1.f-curve+curve*u)/r);
    }
    static float trigger(float value,bool& armed){
        // Unmapped GLFW axes read 0 instead of -1. Arm each trigger on
        // its first release so a missing axis cannot produce half pressure.
        if(!std::isfinite(value))return 0;
        if(value<-.88f)armed=true;
        return armed?std::clamp((value+.88f)/1.88f,0.f,1.f):0.f;
    }
public:
    using Reader=int (*)(int,GLFWgamepadstate*);
    bool connected=false,ready=false;
    vec2 move{},look{};
    float leftTrigger=0,rightTrigger=0;

    bool held(int key)const{return key>=0&&key<=GLFW_GAMEPAD_BUTTON_LAST&&down[key];}
    bool pressed(int key)const{return key>=0&&key<=GLFW_GAMEPAD_BUTTON_LAST&&rising[key];}
    void reset(){
        ready=false;
        leftArmed=rightArmed=false;
        down.fill(false);rising.fill(false);
        move=look={};leftTrigger=rightTrigger=0;
    }
    void accept(const GLFWgamepadstate* state,bool focused=true){
        connected=state!=nullptr;
        if(!connected||!focused){reset();return;}
        auto& axes=state->axes;
        vec2 left=stick(axes[GLFW_GAMEPAD_AXIS_LEFT_X],axes[GLFW_GAMEPAD_AXIS_LEFT_Y],.18f,.34f);
        vec2 right=stick(axes[GLFW_GAMEPAD_AXIS_RIGHT_X],axes[GLFW_GAMEPAD_AXIS_RIGHT_Y],.16f,.65f);
        if(!ready){
            if(left!=vec2{}||right!=vec2{})return;
            for(auto a:state->buttons)if(a==GLFW_PRESS)return;
            ready=true;
        }
        move=left;look=right;
        leftTrigger=trigger(axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER],leftArmed);
        rightTrigger=trigger(axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER],rightArmed);
        for(int i=0;i<=GLFW_GAMEPAD_BUTTON_LAST;i++){
            bool on=state->buttons[i]==GLFW_PRESS;
            rising[i]=on&&!down[i];
            down[i]=on;
        }
    }
    void poll(bool focused,float dt,Reader read=glfwGetGamepadState){
        if(!focused){reset();return;}
        GLFWgamepadstate frame{};
        if(device>=0){
            if(read(device,&frame)){accept(&frame);return;}
            device=-1;
            accept(nullptr);
            retry=0;
            return;
        }
        // Scan empty slots infrequently. Once paired, read just one device.
        retry-=std::max(0.f,dt);
        if(retry>0)return;
        retry=.33f;
        for(int id=GLFW_JOYSTICK_1;id<=GLFW_JOYSTICK_LAST;id++)
            if(read(id,&frame)){
                device=id;
                accept(&frame);
                return;
            }
        accept(nullptr);
    }
};
} // namespace zh
