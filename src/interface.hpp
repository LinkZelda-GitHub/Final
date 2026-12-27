#pragma once
#include "render.hpp"
#include "guide.hpp"
struct GLFWwindow;
namespace zh {
struct Travel {
    float sensitivity=1.f,walkSpeed=2.15f;
    bool dragLook=false,centerDot=true;
};
struct App {
    Camera camera;
    Travel travel;
    FieldGuide guide;
    Clock clock;
    Options options;
    bool menu=false,hud=true,save=false,minimap=false,focused=true,recording=false;
    float time=0,noticeLife=0,fps=0;
    int landmark=startView,page=0;
    std::string notice;
    void notify(const std::string& text){notice=text;noticeLife=2.6f;}
};
void setupUI(GLFWwindow* window);
void shutdownUI();
void drawUI(App& app,const World& w,size_t triangles);
}

