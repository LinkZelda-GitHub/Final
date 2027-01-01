#pragma once
#include "render.hpp"
#include "bindings.hpp"
#include "guide.hpp"
#include "pointer_walk.hpp"
#include <algorithm>

struct GLFWwindow;
namespace zh {
struct Travel {
    float sensitivity=1.f,walkSpeed=2.15f,padSensitivity=1.f;
    bool dragLook=false,centerDot=true,clickWalk=false,assist=true;
    bool invertY=false,hints=true,padEnabled=true;
};
constexpr int menuPages=6;
constexpr std::array<float,4> menuZoom{.9f,1.f,1.15f,1.30f};
struct MenuLayout {
    float unit;
    vec2 corner,size;
    MenuLayout(float width,float height,int zoom){
        // Design in a 960-high space. At 4K the entire sheet, from the
        // hitboxes to the decorative ink, scales with the display.
        float automatic=std::clamp(std::min(height/960.f,width/1480.f),.8f,3.5f);
        unit=std::min({automatic*menuZoom[zoom],width/678.f,height/425.f});
        float edge=std::round(20.f*unit);
        size=glm::floor(vec2(std::min(width-2*edge,804*unit),std::min(height-2*edge,1036*unit)));
        corner=glm::floor(vec2(width-edge-size.x,(height-size.y)*.5f));
    }
};
struct MenuState {
    struct Cursor {int row=0,column=-1,count=0;float scale=0,height=0;};
    std::array<Cursor,menuPages> cursors{};
    int zoom=1,last=-1,bindings=0;
    int horizontal=0,vertical=0;
    bool confirm=false,navigating=false,ensureVisible=false;
    // Optional layout audit hook. The input test clicks the actual widget
    // rectangles, at each display size, through the real GLFW callbacks.
    void (*inspect)(const char*,vec2,vec2)=nullptr;
    void clear(){horizontal=vertical=0;confirm=false;}
    void step(int dx,int dy,bool action){
        horizontal=dx;vertical=dy;confirm=action;
        if(dx||dy||action)navigating=ensureVisible=true;
    }
};
// HUD bounds are in window coordinates, just like GLFW cursor events.
// Reserve the displayed shortcuts so a click never targets scenery below them.
struct HudButtons {
    enum Button {Panel,Plan,View,WalkMode,Cruise,Stop,Leap,Grip,Count};
    std::array<vec4,Count> rects{};
    vec2 pointer{-1};
    static bool contains(vec4 box,vec2 p){
        return p.x>=box.x&&p.x<box.z&&p.y>=box.y&&p.y<box.w;
    }
    bool add(Button button,vec4 rect){
        if(button==Count)return false;
        rects[button]=rect;
        return contains(rect,pointer);
    }
    Button at(vec2 p)const{
        for(int i=0;i<Count;i++)if(contains(rects[i],p))return Button(i);
        return Count;
    }
};
struct App {
    Camera camera;
    Travel travel;
    Bindings keys;
    BindingEditor editor;
    bool clearMapPin=false;
    FieldGuide guide;
    Clock clock;
    Options options;
    MenuState panel;
    PointerWalk route;
    bool menu=false,hud=true,save=false,minimap=false,focused=true,recording=false;
    bool padConnected=false,padActive=false,cruiseWalk=false;
    bool fullscreen=false,toggleFullscreen=false;
    float time=0,noticeLife=0,fps=0;
    float exertedAt=-10.f,lastGlideAt=-10.f; // Short holds for recovery and wing folding.
    unsigned meterRelocation=0;
    bool onMountain=false;
    int landmark=startView,page=2;
    HudButtons shortcuts;
    // Cursor-mode drag control in the air and on walls. The handle and
    // origin use GLFW window pixels, including on high-DPI displays.
    struct DragStick {
        vec2 origin{},input{};
        float radius=0;
    } drag;
    vec4 actionRect{}; // Clickable interaction hint, in window coordinates.
    std::string notice;
    void notify(const std::string& text){notice=text;noticeLife=2.6f;}
    bool pointing() const {
        return travel.clickWalk&&!camera.fly&&!camera.tour&&!camera.inspecting&&!camera.boat.active();
    }
    void stopWalking(){route.cancel();cruiseWalk=false;}
    void zoomUI(int index){
        panel.zoom=std::clamp(index,0,int(menuZoom.size())-1);
        panel.ensureVisible=true;
    }
};
void setupUI(GLFWwindow* window);
void shutdownUI();
// An explicit size is used for offscreen layout tests above desktop resolution.
void drawUI(App& app,const World& w,size_t triangles,vec2 canvas={},bool paint=true);
}
