#pragma once
#include "interface.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include "gamepad.hpp"
#include "walk_input.hpp"
#include <GLFW/glfw3.h>

namespace zh {
class Controls {
    std::array<bool,GLFW_KEY_LAST+1> taps{};
    WalkInput stride;
    Gamepad pad;
    Gamepad::Reader readPad;
    bool focused=false,captured=false,needOrigin=true,menuCursor=false,resetZoom=false;
    bool blockMouse=false,blockKeys=false,blockStick=false,blockLook=false,blockLift=false;
    bool menuPad=false,pointerMoved=false,awaitGrip=false;
    bool clicked=false,rightPressed=false,rightReleased=false,rightMoved=false;
    int x0=0,y0=0,w0=0,h0=0;
    double prevX=0,prevY=0,clickX=0,clickY=0,cursorX=0,cursorY=0;
    float dragDistance=0;
    float scroll=0,zoomLeft=0,flySpeed=0,stalled=0,repeatDelay=0;
    int repeating=0,pendingPage=-1;

    static Controls& controls(GLFWwindow* w){
        return *static_cast<Controls*>(glfwGetWindowUserPointer(w));
    }
    static bool down(GLFWwindow* win,int key){return glfwGetKey(win,key)==GLFW_PRESS;}
    void reset();
    void clearEvents();
    void fullscreen(GLFWwindow*);
    void walk(GLFWwindow*,App&,const World&,float dt);
    void look(GLFWwindow*,App&,float dt);
    void shortcuts(GLFWwindow*,App&);
    void menuInput(GLFWwindow*,App&,float dt);
    void interact(App&,World&);
    void pick(GLFWwindow*,App&,const World&,Renderer*);
public:
    explicit Controls(Gamepad::Reader read=glfwGetGamepadState):readPad(read){}
    void attach(GLFWwindow*);
    void show(GLFWwindow*,App&);
    void detach(GLFWwindow*);
    void syncCursor(GLFWwindow*,App&);
    void update(GLFWwindow*,App&,World&,float dt,Renderer* renderer=nullptr);
};
}
