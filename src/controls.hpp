#pragma once
#include "interface.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include "gamepad.hpp"
#include "walk_input.hpp"
#include <GLFW/glfw3.h>

namespace zh {
class Controls {
    struct Signal {
        float keyboard=0,analog=0,wheel=0;
        bool hit=false,padHit=false,released=false,held=false;
        bool fired()const{return hit||padHit;}
    };
    std::array<Signal,actionCount> signals{};
    std::array<float,key::end> pressure{};
    std::array<bool,key::end> pressed{},released{},blocked{},digital{};
    std::array<vec2,key::end> atPress{};
    int latest=0;
    unsigned context=Foot;
    bool hudClick=false;
    vec2 hudPosition{};
    Signal& input(Action a){return signals[index(a)];}
    bool tap(Action a){return input(a).fired();}
    bool held(Action a){return input(a).held;}
    void event(int key,bool down);
    void pollInputs(App&,float dt);
    bool capture(App&,float dt);
    void quarantine();
    vec2 axes(Action first,bool analog);
    bool sharedHit(const App&,Action,Action);
    Action jump()const;
    Action cruise()const;
    Action directions()const;
    WalkInput stride;
    Gamepad pad;
    Gamepad::Reader readPad;
    bool focused=false,captured=false,needOrigin=true,menuCursor=false,resetZoom=false;
    bool blockMouse=false;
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
