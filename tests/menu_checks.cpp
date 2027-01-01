#include "preferences.hpp"
#include "canoe.hpp"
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
int frames=0,selections=0,draws=0,hudFrames=0,hudDraws=0;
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
void trailheadShortcuts(World& w){
    for(int stop=0;stop<2;stop++){
        App a;
        a.camera.jump(startView);
        a.camera.traverse.phase=Traverse::Glide;
        a.camera.traverse.stamina=.24f;
        a.camera.traverse.glideMeters=53.2f;
        a.guide.visit(a.camera);
        check(a.guide.bestGlide==0,"flight counted before landing");
        a.camera.traverse.phase=Traverse::Walk;
        a.guide.visit(a.camera);
        a.camera.traverse.glideMeters=26.4f;
        a.guide.visit(a.camera);
        check(a.guide.bestGlide==53.2f&&a.guide.lastGlide==26.4f,"glide distances mixed");
        a.camera.traverse.phase=Traverse::Glide;
        a.cruiseWalk=true;
        a.menu=true;
        a.page=2;
        a.panel.navigating=true;
        auto frame=[&]{drawUI(a,w,1000000,{960,540},false);};
        frame();
        a.panel.step(0,1,false);frame();frame();
        a.panel.step(stop,0,true);frame();
        check(!a.menu&&!a.cruiseWalk&&!a.camera.traverse.active(),"trip retained menu or motion");
        check(glm::distance(a.camera.feet(),peakMarks[stop].point)<.001f,"trailhead destination");
        check(a.camera.traverse.stamina>.999f&&!a.camera.fly&&a.camera.following(),"trailhead reset");
    }
}
void traversalHud(World& w,vec2 size,int zoom){
    App a;
    a.zoomUI(zoom);
    a.camera.jump(startView);
    a.camera.thirdPerson=true;
    a.minimap=a.travel.clickWalk=true;
    a.guide.set(peakMarks[1]);
    auto& t=a.camera.traverse;
    auto frame=[&](bool paint=false){
        drawUI(a,w,1000000,size,paint);
        hudFrames++;
        if(paint){
            hudDraws++;
            check(ImGui::GetDrawData()->TotalVtxCount>700,"empty flight HUD");
            check(glGetError()==GL_NO_ERROR,"GL drawing flight HUD");
            // A system without a CJK font uses ImGui's Latin-only fallback.
            auto font=ImGui::GetIO().FontDefault;
            if(font->FindGlyphNoFallback(u'一')){
                for(auto c:u"栖云峰麓听松崖石泉台望江攀爬跳跃开伞滑翔耐力翻越驻足落水顶部受阻横移下攀收伞下落上次最远漫游起点桃花埠出发涉水浅水鱼池游泳踩水划水水深慢游快游攀上岸松开方向键恢复"){
                    if(c)check(font->FindGlyphNoFallback(c)!=nullptr,"missing climbing glyph");
                }
                for(auto c:u"船头受阻，倒划船尾前划转向收桨制动按住继续")
                    if(c)check(font->FindGlyphNoFallback(c)!=nullptr,"missing boat cue glyph");
            }
        }
    };
    auto button=[&](HudButtons::Button id){
        auto r=a.shortcuts.rects[id];
        vec2 center=.5f*vec2(r.x+r.z,r.y+r.w);
        check(r.x>=0&&r.y>=0&&r.z<=size.x&&r.w<=size.y,"HUD shortcut out of bounds");
        check(r.z-r.x>40&&r.w-r.y>37,"small HUD target");
        check(a.shortcuts.at(center)==id,"HUD click reached another control");
        return center;
    };
    for(bool pad:{false,true}){
        a.padActive=pad;
        t.phase=Traverse::Walk;t.nearby=true;
        frame();
        vec2 key=button(HudButtons::Leap);
        button(HudButtons::Grip);
        button(HudButtons::Panel);
        button(HudButtons::Plan);
        for(auto phase:{Traverse::Climb,Traverse::Mantle,Traverse::Air,Traverse::Glide}){
            t.phase=phase;t.nearby=phase==Traverse::Air;
            t.ledge=18;t.altitude=12;t.autoUp=pad;t.stamina=pad?.15f:.82f;
            a.time+=.1f;
            frame(phase==Traverse::Glide);
            button(HudButtons::Panel);
            if(phase==Traverse::Mantle){
                check(a.shortcuts.rects[HudButtons::Leap]==vec4{},"jump during a mantle");
                continue;
            }
            check(glm::distance(key,button(HudButtons::Leap))<.5f,"jump and wing do not share a target");
            if(phase==Traverse::Climb){
                button(HudButtons::Cruise);
                button(HudButtons::Grip);
                t.reroute=1.f;a.time+=.1f;frame();
                button(HudButtons::Leap);
                button(HudButtons::Grip);
                t.reroute=0;
            }else if(phase==Traverse::Glide){
                t.phase=Traverse::Air;
                a.time+=.1f;frame();
                check(a.time-a.lastGlideAt<.48f,"folding not distinguished from jumping");
                button(HudButtons::Leap);
            }
            if(t.nearby)button(HudButtons::Grip);
            check(a.exertedAt==a.time,"missing stamina display");
        }
        for(bool deep:{false,true}){
            t.phase=deep?Traverse::Swim:Traverse::Walk;
            t.immersion=deep?1.32f:.41f;t.waterDepth=deep?2.35f:.41f;
            t.nearby=!deep;t.autoUp=deep;
            a.time+=.1f;
            frame(true);
            check(glm::distance(key,button(HudButtons::Leap))<.5f,"stroke button moved on entry");
            button(HudButtons::Grip);
            button(HudButtons::Cruise);
            button(HudButtons::Panel);
            check(a.exertedAt==a.time,"missing water depth and meter");
        }
        t={};
    }
    t.phase=Traverse::Air;t.stamina=0;t.exhausted=true;
    frame();
    check(a.shortcuts.rects[HudButtons::Leap]==vec4{},"deployment while exhausted");
    t.phase=Traverse::Walk;t.stamina=.45f;t.exhausted=false;t.nearby=false;
    a.time+=1.f;frame();
    check(a.exertedAt==a.time,"recovery lost the meter");
    t.perched=true;t.stamina=1.f;a.time+=.1f;frame();
    int recovering=ImGui::GetDrawData()->TotalVtxCount;
    a.time+=.85f;frame();
    check(ImGui::GetDrawData()->TotalVtxCount+150<recovering,"meter pinned at full stamina on a roof");
    a.camera.eye=peak::summit+up(eyeHeight);
    a.time+=.1f;frame();
    check(a.onMountain&&a.time==a.exertedAt,"missing summit cue");
    a.time+=3.f;frame();
    check(a.time-a.exertedAt>2.62f,"permanent cue on summit");
    a.camera.jump(startView);a.time+=.1f;frame();
    check(a.time-a.exertedAt>.55f,"stale recovery after teleport");
    a.padActive=true;
    const auto shore=piers[0].shore();
    a.camera.eye={shore.x,lane+eyeHeight,shore.y};
    frame();
    check(a.actionRect.z>0&&a.shortcuts.rects[HudButtons::Leap]==vec4{},"A double-bound beside a pier");
    a.camera.boat.state=Canoe::Calling;
    frame();
    check(a.actionRect==vec4{}&&a.shortcuts.rects[HudButtons::Leap]==vec4{},"A offered while calling a boat");
    a.camera.boat.state=Canoe::Paddling;
    for(float side:{-1.f,1.f}){
        a.padActive=side>0;
        a.camera.boat.blade.heldAtStop=side;
        frame();
        check(a.shortcuts.rects[HudButtons::Leap]==vec4{},"jump offered while pinned at a gate");
    }
    a.camera.boat.state=Canoe::Calling;
    a.padActive=false;frame();
    button(HudButtons::Leap);
    a.hud=false;frame();
    for(auto r:a.shortcuts.rects)check(r==vec4{},"hidden HUD retained a shortcut");
}
void test(){
    preferences();
    App a;
    World w;
    w.build();
    trailheadShortcuts(w);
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
            traversalHud(w,size,zoom);
            a.zoomUI(zoom);
            MenuLayout layout(size.x,size.y,zoom);
            Rect panel{layout.corner,layout.size};
            check(panel.inside({{},size})&&panel.p.x>0&&panel.p.y>0,"menu out of bounds");
            if(zoom==1&&size.x>=1920)check(panel.size.x>=900,"small fullscreen panel");
            if(zoom==1&&size.x==3840)check(panel.size.x>=1800,"4K scale");
            for(int index=0;index<menuPages+4;index++){
                int page=std::min(menuPages-1,index);
                a.page=page;
                a.panel.bindings=std::min(3,index-page);
                a.editor.pad=index-page==4;
                a.editor.group=(zoom+index)%int(std::size(bindingGroups));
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
                        int peaks=0;
                        auto position=a.camera.eye;
                        for(int k=0;k<int(highlights.size()+peakMarks.size());k++){
                            a.panel.step(k?1:-999,0,false);frame();frame();visible();
                            a.panel.step(0,0,true);frame();
                            check(a.guide.pin.title&&a.camera.eye==position,"invalid map selection");
                            for(auto& mark:peakMarks)if(a.guide.pin.title==mark.title)++peaks;
                            a.guide.clear();
                        }
                        check(peaks==2,"peak markers not reachable from keyboard");
                    }
                }
            }
        }
        std::cout<<int(size.x)<<"x"<<int(size.y)<<" OK\n";
    }
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glDeleteFramebuffers(1,&fbo);glDeleteTextures(1,&texture);
    std::cout<<hudFrames<<" traversal HUD frames, "<<hudDraws<<" GPU draws OK\n";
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
