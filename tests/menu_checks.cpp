#include "preferences.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace zh;
namespace {
struct Rect {
    vec2 p,size;
    float bottom() const{return p.y+size.y;}
    float right() const{return p.x+size.x;}
    bool inside(const Rect& parent)const{
        return p.x>=parent.p.x-1&&p.y>=parent.p.y-1&&
               right()<=parent.right()+1&&bottom()<=parent.bottom()+1;
    }
};
Rect body,focus;
std::array<Rect,menuPages> tabs;
std::vector<Rect> options;
int frames=0,selections=0,draws=0;
void observe(const char* name,vec2 point,vec2 size){
    Rect r{point,size};
    std::string id(name);
    const char* pages[]={"时令","天气","漫游","渲染","地图","操控"};
    for(int i=0;i<menuPages;i++)if(id==pages[i]){tabs[i]=r;return;}
    if(id=="##body")body=r;
    else if(id=="##focus")focus=r;
    else if(id!="返回")options.push_back(r);
}
void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
void preferences(){
    App a;
    a.zoomUI(3);
    auto& t=a.travel;
    t.sensitivity=.75f;t.padSensitivity=2.15f;t.walkSpeed=1.7f;
    t.dragLook=t.clickWalk=t.invertY=true;
    t.assist=t.centerDot=t.hints=t.padEnabled=false;
    auto saved=controlSettings(a);
    std::istringstream input(saved);
    App b;
    loadControls(input,b);
    check(controlSettings(b)==saved&&b.panel.zoom==3&&b.travel.clickWalk,"saved control preferences");
    std::istringstream broken("uiPercent=999\nmouseSensitivity=nan\nwalkSpeed=-60\n"
                              "hints=1junk\npointAndWalk=3\nstickSensitivity=inf\n");
    loadControls(broken,b);
    check(controlSettings(b)==saved,"invalid configuration");
}
void test(){
    preferences();
    App a;
    World w;
    w.build();
    a.camera.jump(startView);
    a.menu=true;
    a.panel.inspect=observe;
    a.panel.navigating=true;
    GLuint fbo=0,texture=0;
    glGenFramebuffers(1,&fbo);glGenTextures(1,&texture);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    // Exercise true 4K even on a desktop where Win32 clamps window sizes.
    for(vec2 size:{vec2(1920,1080),vec2(2560,1440),vec2(3840,2160),vec2(3440,1440),
                   vec2(2884,1868),vec2(1280,720),vec2(960,540),vec2(760,480)}){
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,int(size.x),int(size.y),0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        check(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE,"UI framebuffer");
        glViewport(0,0,int(size.x),int(size.y));
        for(int zoom:{1,3,0,2}){
            a.zoomUI(zoom);
            MenuLayout layout(size.x,size.y,zoom);
            Rect panel{layout.corner,layout.size};
            check(panel.inside({{},size})&&panel.p.x>0&&panel.p.y>0,"menu out of bounds");
            if(zoom==1&&size.x>=1920)check(panel.size.x>=900,"small fullscreen panel");
            if(zoom==1&&size.x==3840)check(panel.size.x>=1800,"4K scale");
            for(int index=0;index<menuPages+2;index++){
                int page=std::min(menuPages-1,index);
                a.page=page;
                a.panel.bindings=index-page;
                a.options.style=zoom;
                a.travel.clickWalk=zoom==2;
                a.camera.thirdPerson=zoom==0;
                a.padActive=zoom==3;
                auto& cursor=a.panel.cursors[page];
                cursor={};a.panel.ensureVisible=true;
                auto frame=[&](bool paint=false){
                    tabs={};focus=body={};options.clear();
                    drawUI(a,w,1300000,size,paint);
                    frames++;
                    if(paint){
                        draws++;
                        check(ImGui::GetDrawData()->TotalVtxCount>700,"empty menu");
                        check(glGetError()==GL_NO_ERROR,"GL drawing menu");
                    }
                };
                auto visible=[&]{
                    if(focus.size.x<1||!focus.inside(body)){
                        std::cerr<<size.x<<"x"<<size.y<<" zoom "<<zoom<<" page "<<a.page<<" row "<<cursor.row
                                 <<" focus ["<<focus.p.y<<", "<<focus.bottom()<<"] body ["
                                 <<body.p.y<<", "<<body.bottom()<<"]\n";
                        throw std::runtime_error("navigation hid the focused item");
                    }
                    ++selections;
                };
                frame();frame(true);
                check(body.inside(panel)&&body.size.y>135,"body vanished or overflowed");
                for(int i=0;i<menuPages;i++){
                    auto& tab=tabs[i];
                    check(tab.inside(panel)&&tab.size.y>=42&&tab.size.x>=66,"tab reachability");
                    check(tab.bottom()<body.p.y,"tab covered by scrolling options");
                    if(i)check(tabs[i-1].right()<=tab.p.x+.25f,"tab overlap");
                }
                check(options.size()>=3&&cursor.count>4,"missing options");
                for(auto& r:options){
                    check(r.p.x>=body.p.x-.5f&&r.right()<=body.right()+.5f,"horizontal overflow");
                    check(r.size.y>=30&&r.size.x>70,"small target");
                }
                visible();
                for(int dir:{1,-1}){
                    for(int i=1;i<cursor.count;i++){
                        int previous=cursor.row;
                        a.panel.step(0,dir,false);frame();frame();
                        check(cursor.row==previous+dir,"skipped row");
                        visible();
                    }
                    if(page==4&&dir<0){
                        for(int k=0;k<int(highlights.size());k++){
                            a.panel.step(1,0,false);frame();frame();visible();
                        }
                        a.panel.step(0,0,true);frame();
                        check(a.guide.pin.title,"missing map selection");
                        a.guide.clear();
                    }
                }
            }
        }
        std::cout<<int(size.x)<<"x"<<int(size.y)<<" OK\n";
    }
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glDeleteFramebuffers(1,&fbo);glDeleteTextures(1,&texture);
    std::cout<<frames<<" UI frames, "<<draws<<" GPU draws and "<<selections<<" focused options OK\n";
}
}
int main(){
    try{
        check(glfwInit(),"GLFW init");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        auto* win=glfwCreateWindow(760,480,"Zhenhe - menus",nullptr,nullptr);
        check(win,"GL window");
        glfwMakeContextCurrent(win);
        check(gladLoadGL((GLADloadfunc)glfwGetProcAddress),"GLAD");
        setupUI(win);
        test();
        shutdownUI();
        glfwDestroyWindow(win);
        glfwTerminate();
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<"\n";
        glfwTerminate();return 1;
    }
}
