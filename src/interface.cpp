#include "interface.hpp"
#include "menu_art.hpp"
#include "traversal.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <filesystem>
#include <string_view>
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace zh {
namespace {
using namespace ImGui;
ImFont *normal,*script,*digits;
struct Fonts {ImFont *normal,*script,*digits;};
constexpr float fontPixels[]={19,24,32,47,64};
Fonts fonts[std::size(fontPixels)];
constexpr ImU32 cream=IM_COL32(255,247,221,255), gold=IM_COL32(252,203,127,255),
    soft=IM_COL32(211,227,222,250), ink=IM_COL32(16,34,39,250), cyan=IM_COL32(134,219,195,255);
constexpr const char* seasons[]={"春 · 花朝","夏 · 风荷","秋 · 丹枫","冬 · 听雪"};
constexpr const char* styles[]={"写实","动漫","水墨","油画"};
constexpr const char* buffers[]={"最终画面","线性深度","世界法线","阴影贴图","边缘检测","平面反射","泛光提取"};
constexpr const char* quarter[]={"春","夏","秋","冬"};
constexpr const char* skies[Weather::count]={"晴天","多云","细雨","大雨","大雾","烟雨"};
void label(ImDrawList* dl,ImFont* font,float size,ImVec2 p,ImU32 col,const char* text,bool shadow=true){
    if(shadow)dl->AddText(font,size,{p.x+1,p.y+1},IM_COL32(15,20,26,200),text);
    dl->AddText(font,size,p,col,text);
}
void diamond(ImDrawList* dl,ImVec2 p,float r,ImU32 col){
    dl->AddQuadFilled({p.x-r,p.y},{p.x,p.y-r},{p.x+r,p.y},{p.x,p.y+r},col);
}
void gradient(ImDrawList* dl,ImVec2 p,float w,float h,ImU32 c){
    ImU32 faded=c&0x00ffffff;
    dl->AddRectFilledMultiColor(p,{p.x+w,p.y+h},c,faded,faded,c);
}
std::string timeText(float h){
    char text[16];int t=int(h*60.f)%1440;
    std::snprintf(text,sizeof(text),"%02d:%02d",t/60,t%60);
    return text;
}
void sunClock(ImDrawList* dl,ImVec2 p,float hour,float r){
    dl->AddCircleFilled(p,r+3,IM_COL32(19,39,42,165),52);
    dl->AddCircle(p,r,IM_COL32(246,222,162,190),52,1.25f);
    auto point=[&](float h,float s){
        float angle=(h-18)*PI/12;
        return ImVec2(p.x+cosf(angle)*s,p.y+sinf(angle)*s);};
    for(int j=0;j<24;j++)
        dl->AddLine(point(j,r-1),point(j,r-(j%6==0?5:2)),gold,1);
    diamond(dl,point(hour,r),4,gold);
    if(hour>5.75f&&hour<18.5f){
        dl->AddCircleFilled(p,r*.285f,gold,24);
        for(int j=0;j<24;j+=3)
            dl->AddLine(point(j,r*.405f),point(j,r*.58f),gold,1.65f);
    }else{
        dl->AddCircleFilled(p,r*.46f,cream,24);
        dl->AddCircleFilled({p.x+r*.18f,p.y-r*.12f},r*.42f,ink,24);
        diamond(dl,{p.x+r*.29f,p.y-r*.28f},2.5f,gold);
    }
}
#include "stamina_hud.inl"
float mapWidth(float screen){return std::clamp(screen*.246f,224.f,398.f);}
void hints(ImDrawList* dl,ImVec2 size,App& a,float margin,float scale,bool contextual){
    float y=size.y-51,x=size.x-25;
    auto hint=[&](const std::string& binding,const char* text,HudButtons::Button action=HudButtons::Count){
        if(binding.empty()||(binding=="未绑定"&&action==HudButtons::Count))return;
        const char* key=binding.c_str();
        float labelWidth=normal->CalcTextSizeA(16,1000,0,text).x;
        float width=normal->CalcTextSizeA(15,1000,0,key).x+14;
        if(x-width-labelWidth-10<margin)return;
        x-=width+labelWidth+10;
        if(a.shortcuts.add(action,vec4(x-6,y-9,x+width+labelWidth+15,y+34)*scale)){
            dl->AddRectFilled({x-6,y-8},{x+width+labelWidth+15,y+33},IM_COL32(17,58,59,229),6);
            dl->AddRect({x-6,y-8},{x+width+labelWidth+15,y+33},gold,6);
        }
        bool accent=(action==HudButtons::Grip&&(a.camera.traverse.nearby||a.camera.traverse.climbing()))||
                    (action==HudButtons::Leap&&a.camera.traverse.flying());
        dl->AddRectFilled({x,y},{x+width,y+25},accent?gold:IM_COL32(19,31,36,161),5);
        dl->AddRect({x,y},{x+width,y+25},accent?cream:IM_COL32(255,250,227,142),5);
        label(dl,normal,15,{x+7,y+4},accent?ink:cream,key,false);
        label(dl,normal,16,{x+width+8,y+3},cream,text);
        x-=18;
    };
    if(!a.travel.hints)return;
    const auto& c=a.camera;
    bool pad=a.padActive;
    const auto& map=a.keys;
    auto key=[&](Action id)->const std::string&{return map.label(id,pad);};
    auto move=[&](Action up){return map.directions(up,pad);};
    auto scroll=[&]{
        return map.first(Action::Closer,pad)==key::wheelUp&&map.first(Action::Farther,pad)==key::wheelDown?
                std::string("滚轮"):map.pair(Action::Farther,Action::Closer,pad);
    };
    auto turn=pad?move(Action::LookUp):a.travel.dragLook?key(Action::Orbit)+"拖动":"鼠标";
    hint(key(Action::Menu),"菜单",HudButtons::Panel);
    if(c.inspecting){
        hint(key(pad?Action::Back:Action::Inspect),"返回行走");
        hint(scroll(),"调距离");
        hint(turn,"环视");
    }else if(c.boat.active()){
        int hit=c.boat.blockedEnd();
        if(hit){
            hint(key(hit>0?Action::Brake:Action::Paddle),hit>0?"船头受阻，倒划":"船尾受阻，前划");
        }
        hint(key(Action::Dock),"靠岸");
        if(!hit)hint(key(Action::Fast),"加速");
        hint(key(Action::View),"视角");
        if(!hit)hint(move(Action::Paddle),"划船");
        hint(key(Action::Map),"地图");
    }else if(c.tour)hint(map.label(Action::Tour,pad&&map.first(Action::Tour,true)),"结束游览");
    else if(c.fly){
        hint(key(Action::Flight),"落地");
        hint(turn,"环视");
        hint(move(Action::Forward),"移动");
    }else{
        const auto& t=c.traverse;
        bool drag=a.pointing()||a.travel.dragLook;
        auto go=[&](Action dir){
            return pad?move(dir):drag?key(Action::Lead)+"拖动":move(dir)+" / "+key(Action::Lead);
        };
        // A swimmer can share a button with jumping, or have a separate
        // stroke binding. Rock pools still use a regular grounded jump.
        if(t.inWater()){
            hint(key(Action::Stroke),!t.spring&&(t.swimming()||t.immersion>=.9f)?"划水":"跳跃",HudButtons::Leap);
            hint(key(Action::Grip),t.nearby?"上岸":"抓住",HudButtons::Grip);
            hint(key(Action::SwimAuto),t.autoUp||a.cruiseWalk?"停止":"前行",HudButtons::Cruise);
            hint(key(Action::View),"视角",HudButtons::View);
            hint(key(Action::Fast),t.swimming()?"快游":"快走");
            hint(go(Action::SwimUp),t.swimming()?"游泳":"涉水");
            return;
        }
        if(t.phase==Traverse::Mantle){
            hint(key(Action::View),"视角",HudButtons::View);
            return;
        }
        bool shared=pad&&contextual&&map.first(Action::Jump,pad)==map.first(Action::Interact,pad);
        if(!shared&&!(t.flying()&&t.exhausted)){
            auto action=t.phase==Traverse::Climb?Action::Kick:t.phase==Traverse::Air?Action::Deploy:
                        t.phase==Traverse::Glide?Action::Fold:Action::Jump;
            hint(key(action),t.phase==Traverse::Climb?"跳离":t.phase==Traverse::Air?"开伞":
                             t.phase==Traverse::Glide?"收伞":"跳跃",HudButtons::Leap);
        }
        if(t.phase==Traverse::Climb||t.phase==Traverse::Walk||(t.nearby&&!t.exhausted))
            hint(key(Action::Grip),t.phase==Traverse::Climb?"松手":t.flying()?"抓住":"攀爬",HudButtons::Grip);
        if(t.phase==Traverse::Climb){
            hint(key(Action::ClimbAuto),t.autoUp?"停止上攀":"自动上攀",HudButtons::Cruise);
            if(pad)hint(move(Action::ClimbUp),"攀爬");
            else{
                hint(map.pair(Action::ClimbUp,Action::ClimbDown),"上下");
                hint(map.pair(Action::ClimbLeft,Action::ClimbRight),"横移");
            }
            hint(key(Action::Fast),"加速");
            if(!pad)hint(drag?key(Action::Lead)+"拖动":"按住"+key(Action::Lead),drag?"攀爬":"上攀");
            hint(key(Action::View),"视角",HudButtons::View);
            return;
        }
        if(t.flying()){
            if(t.phase==Traverse::Glide){
                hint(map.pair(Action::BankLeft,Action::BankRight,pad),"转向");
                hint(key(Action::Dive),"俯冲");
                hint(key(Action::Flare),"减速");
                if(!pad)hint(drag?key(Action::Lead)+"拖动":"按住"+key(Action::Lead),drag?"滑翔":"朝视线滑翔");
            }else hint(move(Action::Forward),"移动");
            hint(key(Action::View),"视角",HudButtons::View);
            return;
        }
        if(pad){
            hint(key(Action::View),"切换视角");hint(key(Action::Auto),a.cruiseWalk?"停步":"持续前行");
            hint(key(Action::Fast),"快走");hint(key(Action::Slow),"慢走");hint(turn,"环视");hint(move(Action::Forward),"行走");
        }else if(a.pointing()){
            hint(key(Action::WalkMode),"键鼠行走",HudButtons::WalkMode);hint(key(Action::Orbit),"停止",HudButtons::Stop);
            hint(key(Action::Orbit)+"拖动","环视");hint(key(Action::Lead),"点地行走");hint(key(Action::View),"视角",HudButtons::View);
        }else{
            hint(key(Action::WalkMode),"鼠标点地",HudButtons::WalkMode);hint(key(Action::View),"视角",HudButtons::View);
            hint(key(Action::Auto),a.cruiseWalk?"停止":"持续前行",HudButtons::Cruise);
            hint(key(Action::Fast),"快走");hint(key(Action::Slow),"慢走");
            hint(a.travel.dragLook?move(Action::Forward):go(Action::Forward),"行走");hint(key(Action::Map),"地图");
        }
    }
}
const char* street(const Camera& c,const World& w){
    if(c.boat.active())return "行舟";
    if(!c.fly&&!c.tour){
        if(c.traverse.inWater())return c.location();
        if(auto place=w.place(c.feet()))return place;
        if(c.traverse.climbing()&&c.eye.x<ridge::brow&&std::abs(c.eye.z-peak::axis)<15.f){
            for(auto& stop:peak::ledges)
                if(std::abs(c.traverse.ledge-stop.top)<.24f)return stop.name;
            return "栖云峰";
        }
    }
    return c.location();
}
bool entranceHint(ImDrawList* dl,ImVec2 size,App& a,const World& w,float scale,bool meter){
    const auto& c=a.camera;
    if(c.fly||c.tour||c.inspecting||c.traverse.controlling())return false;
    std::string title;
    bool inWay=false;
    int i=c.boat.active()?-1:w.nearbyDoor(c.feet());
    if(i>=0){
        const Door& door=w.doors[i];
        inWay=door.opening&&door.occupied(c.feet());
        title=std::string(door.label)+"    "+(inWay?"离开门槛后可关门":door.opening?"关门":"开门");
    }else if(nearBell(c)){
        title="栖霞塔    叩响铜钟";
    }else if(int j=nearbyPier(c);j>=0){
        auto& b=c.boat;
        auto& pier=piers[j];
        if(b.state==Canoe::Boarding||b.state==Canoe::Landing)return false;
        inWay=b.state==Canoe::Calling;
        const char* action=b.active()?"靠岸":inWay?"小舟在途中":
            glm::distance(b.center,pier.berth())<.01f?"登船":"唤船";
        title=std::string(pier.name)+"    "+action;
    }else return false;
    auto& binding=a.keys.label(c.boat.active()?Action::Dock:Action::Interact,a.padActive);
    float cap=std::max(27.f,normal->CalcTextSizeA(17,1000,0,binding.c_str()).x+15);
    float width=normal->CalcTextSizeA(17,1000,0,title.c_str()).x+(inWay?32:41+cap);
    float x=floorf((size.x-width)*.5f),y=size.y-128;
    if(c.following()&&size.y<820)x+=floorf(size.x*.183f);
    if(meter)x=std::min(size.x-width-20,std::max(347.f,x));
    dl->AddRectFilled({x,y},{x+width,y+40},IM_COL32(12,30,33,219),7);
    dl->AddRect({x,y},{x+width,y+40},IM_COL32(235,211,156,167),7);
    if(!inWay){
        a.actionRect=vec4(x,y,x+width,y+40)*scale;
        dl->AddRectFilled({x+9,y+7},{x+9+cap,y+33},gold,4);
        label(dl,normal,17,{x+16.5f,y+10},ink,binding.c_str(),false);
    }
    label(dl,normal,17,{x+(inWay?16:21+cap),y+10},cream,title.c_str(),false);
    // The gamepad's A button is still assigned to interaction while a
    // boat is coming in or a blocked door has no click target.
    return true;
}
void pointer(ImDrawList* dl,const App& a){
    const auto& pin=a.guide.pin;
    const auto& c=a.camera;
    if(!pin.title||c.tour||c.inspecting)return;
    vec3 d=pin.point-c.feet();
    float distance=std::sqrt(sq(d.x)+sq(d.z));
    float bearing=atan2f(d.x,-d.z)-glm::radians(c.yaw);
    char suffix[64];
    bool elevated=pin.level&&std::abs(d.y)>.93f&&
                  (distance<8.f||(pin.point.x<ridge::brow&&distance<24.f));
    if(elevated&&distance<1.8f)
        std::snprintf(suffix,sizeof(suffix),"   %s %.0f 米",d.y>0?"上方":"下方",std::abs(d.y));
    else if(elevated)
        std::snprintf(suffix,sizeof(suffix),"   %.0f 米   %s %.0f 米",distance,d.y>0?"上方":"下方",std::abs(d.y));
    else std::snprintf(suffix,sizeof(suffix),"   %.0f 米",distance);
    std::string name=std::string(pin.title)+suffix;
    float w=normal->CalcTextSizeA(16,1000,0,name.c_str()).x;
    dl->AddRectFilled({28,127},{73+w,159},IM_COL32(16,34,39,204),6);
    ImVec2 p{45,143};
    auto offset=[&](float angle,float r){
        return ImVec2(p.x+sinf(angle)*r,p.y-cosf(angle)*r);
    };
    if(distance<1.8f)diamond(dl,p,6,cyan);
    else dl->AddTriangleFilled(offset(bearing,10),offset(bearing+2.38f,7),offset(bearing-2.38f,7),cyan);
    label(dl,normal,16,{61,134},cream,name.c_str(),false);
}
void newEntry(ImDrawList* dl,const App& a){
    const auto& guide=a.guide;
    float t=a.time-guide.discoveredAt;
    if(guide.newest<0||t<0.f||t>=3.65f||a.options.debug)return;
    float enter=glm::smoothstep(0.f,.23f,t);
    float alpha=enter*(1.f-glm::smoothstep(3.01f,3.65f,t));
    auto fade=[&](ImU32 color){return (color&0xffffffu)|(ImU32((color>>24)*alpha+.5f)<<24);};
    float x=28.f-8.f*(1.f-enter),y=guide.pin.title?168.f:127.f;
    char text[124];
    std::snprintf(text,sizeof(text),"漫游手记    %s    %d / %d",highlights[guide.newest].title,
                  guide.count(),int(highlights.size()));
    float width=normal->CalcTextSizeA(16.f,999,0,text).x;
    dl->AddRectFilled({x,y},{x+width+46,y+34.f},fade(IM_COL32(18,39,42,226)),6.f);
    diamond(dl,{x+16,y+17},5.1f,fade(cyan));
    diamond(dl,{x+16,y+17},2.2f,fade(ink));
    label(dl,normal,16,{x+30,y+9},fade(cream),text,false);
}
void hud(App& a,const World& w,float u){
    ImDrawList* dl=GetBackgroundDrawList();
    ImVec2 size=GetIO().DisplaySize;
    int begin=dl->VtxBuffer.Size;
    size.x/=u;size.y/=u;
    if(a.hud){
        float y=size.y-71;
        gradient(dl,{0,18},332,73,IM_COL32(10,27,34,187));
        sunClock(dl,{49,52},a.clock.hour,21);
        label(dl,digits,27,{85,31},cream,timeText(a.clock.hour).c_str());
        int s=int(a.clock.seasonTarget);
        std::string conditions=std::string(seasons[s])+"   /   "+skies[a.options.air.mode];
        label(dl,normal,15,{86,58},cream,conditions.c_str());
        if(!a.clock.running){
            for(float x:{165.f,170.f})dl->AddRectFilled({x,39},{x+2.7f,51},gold);
        }
        {
            std::string text=a.options.debug?buffers[a.options.debug]:styles[a.options.style];
            if(a.cruiseWalk)text+="   /   持续前行";
            else if(a.route.active())text+="   /   前往落点";
            else text+=a.camera.tour?"   /   自动游览":a.camera.fly?"   /   自由飞行":
                a.camera.inspecting?"   /   查看猎装":a.camera.following()?"   /   第三人称":"   /   第一人称";
            float width=normal->CalcTextSizeA(15,400,0,text.c_str()).x;
            dl->AddRectFilled({28,94},{48+width,119},IM_COL32(14,34,37,157),5);
            label(dl,normal,15,{38,98},cream,text.c_str(),false);
        }
        if(!a.menu&&!a.recording){
            pointer(dl,a);
            newEntry(dl,a);
            if(a.drag.radius>0&&a.camera.traverse.controlling()){
                const auto& stick=a.drag;
                float radius=stick.radius/u;
                vec2 origin=stick.origin/u,handle=origin+radius*stick.input;
                ImVec2 p(origin.x,origin.y),q(handle.x,handle.y);
                dl->AddCircleFilled(p,radius,IM_COL32(9,35,36,79),48);
                dl->AddCircle(p,radius,IM_COL32(250,232,175,169),48,1.3f);
                dl->AddCircle(p,.105f*radius,IM_COL32(245,230,194,182),16,1.5f);
                for(int i=0;i<4;i++){
                    float x=cosf(.5f*PI*i),y=sinf(.5f*PI*i);
                    diamond(dl,{p.x+radius*x,p.y+radius*y},3.2f,gold);
                }
                dl->AddLine(p,q,cyan,2.3f);
                dl->AddCircleFilled(q,10,IM_COL32(16,53,55,209),24);
                dl->AddCircle(q,10,cyan,24,2);
                diamond(dl,q,4.f,cream);
            }
            if(a.travel.centerDot&&!a.pointing()&&a.focused&&!a.camera.tour&&!a.camera.following()&&!a.options.debug){
                ImVec2 center(size.x*.5f,size.y*.5f);
                float radius=std::clamp(size.y*.0021f,1.55f,3.f);
                dl->AddCircleFilled(center,radius+1.1f,IM_COL32(17,28,29,155),16);
                dl->AddCircleFilled(center,radius,IM_COL32(255,251,225,227),16);
            }
            dl->AddRectFilledMultiColor({0,size.y-121},size,0,0,IM_COL32(9,20,22,159),IM_COL32(9,20,22,159));
            dl->AddRectFilled({31,y+3},{55,y+46},IM_COL32(168,54,40,224),3);
            dl->AddRect({33,y+5},{53,y+44},IM_COL32(255,206,165,200),2);
            label(dl,script,19,{34,y+5},cream,"枕",false);
            label(dl,script,19,{34,y+24},cream,"河",false);
            const char* place=street(a.camera,w);
            float full=script->CalcTextSizeA(40,1000,0,place).x;
            float fontSize=40*std::min(1.f,std::clamp(.315f*size.x,166.f,318.f)/std::max(full,1.f));
            label(dl,script,fontSize,{65,y+(40-fontSize)*.6f},cream,place);
            float end=65+script->CalcTextSizeA(fontSize,1000,0,place).x;
            dl->AddLine({68,y+45},{end+17,y+45},gold,1);
            diamond(dl,{end+22,y+45},3,gold);
            if(a.camera.fly&&!a.camera.tour){
                auto lift="升降  "+a.keys.pair(Action::Rise,Action::Lower,a.padActive);
                label(dl,normal,15,{end+14,y+15},cream,lift.c_str());
                end+=normal->CalcTextSizeA(15,1000,0,lift.c_str()).x;
            }
            bool meter=staminaMeter(dl,size,a);
            bool contextual=a.focused&&!a.options.debug&&entranceHint(dl,size,a,w,u,meter);
            hints(dl,size,a,end+40,u,contextual);
        }
    }
    if(a.noticeLife>0||!a.focused){
        auto text=a.focused?a.notice.c_str():"单击画面继续";
        float font=17,width=normal->CalcTextSizeA(font,3000,0,text).x;
        // Reserve the clock and folding map when a climb hint or a
        // recovery message is shown on a small window.
        float left=a.hud?208.f:16.f;
        float right=size.x-(a.hud&&a.minimap?mapWidth(size.x)+44.f:16.f);
        float room=right-left;
        if(room>130.f&&width>room){
            font*=(room-2.f)/width;
            width=normal->CalcTextSizeA(font,3000,0,text).x;
        }
        ImVec2 p{(size.x-width)/2,36};
        if(room>=width)p.x=std::clamp(p.x,left,right-width);
        dl->AddRectFilled({p.x-14,p.y-8},{p.x+width+14,p.y+26},ink,7);
        label(dl,normal,font,p,cream,text,false);
    }
    for(int i=begin;i<dl->VtxBuffer.Size;++i){
        auto& p=dl->VtxBuffer[i].pos;
        p.x*=u;p.y*=u;
    }
}
const std::string& prompt(const App& a,Action action){
    return a.keys.label(action,a.padActive&&a.keys.first(action,true));
}
#include "town_map.inl"
#include "menu_widgets.inl"
#include "control_diagrams.inl"
#include "key_editor.inl"
#include "menu_pages.inl"

void vista(const App& a,const World& world,const MenuLayout& sheet){
    auto size=GetIO().DisplaySize;
    auto dl=GetBackgroundDrawList();
    float u=sheet.unit,right=sheet.corner.x,edge=45*u;
    // Retain the live scene for light, weather and lens adjustments. Shield
    // the labels from bright skies and the panel from detail behind it.
    dl->AddRectFilledMultiColor({0,0},size,0,IM_COL32(5,19,22,150),IM_COL32(5,19,22,150),0);
    if(right<275*u)return;
    dl->AddRectFilledMultiColor({0,size.y-200*u},{right,size.y},0,0,
                                IM_COL32(7,19,23,143),IM_COL32(7,21,23,222));
    float y=size.y-122*u;
    dl->AddRectFilled({edge,y+6*u},{edge+28*u,y+56*u},IM_COL32(173,60,41,240),2*u);
    dl->AddRect({edge+2*u,y+8*u},{edge+26*u,y+54*u},IM_COL32(255,214,157,230),2*u);
    label(dl,script,21*u,{edge+4*u,y+10*u},ivory,"枕",false);
    label(dl,script,21*u,{edge+4*u,y+29*u},ivory,"河",false);
    auto name=street(a.camera,world);
    float fontSize=56.f*u;
    fontSize*=std::min(1.f,(right-2*edge-46*u)/script->CalcTextSizeA(fontSize,5000.f,0,name).x);
    label(dl,script,fontSize,{edge+44*u,y+(57*u-fontSize)*.53f},ivory,name);
    std::string info=std::string(seasons[int(a.clock.seasonTarget)])+"    /    "+skies[a.options.air.mode]+
                     "    /    "+timeText(a.clock.hour);
    float infoSize=std::min(19.f*u,19.f*u*(right-edge-25*u)/normal->CalcTextSizeA(19.f*u,4000,0,info.c_str()).x);
    label(dl,normal,infoSize,{edge+2*u,y+70*u},ivory,info.c_str());
}
void panel(App& a,const World& w,size_t triangles){
    auto size=GetIO().DisplaySize;
    MenuLayout layout(size.x,size.y,a.panel.zoom);
    float u=layout.unit;
    Box frame{{layout.corner.x,layout.corner.y},layout.size.x/u,layout.size.y/u,u};
    float width=frame.w,height=frame.h;
    vista(a,w,layout);
    SetNextWindowPos(frame.p,ImGuiCond_Always);
    SetNextWindowSize({layout.size.x,layout.size.y},ImGuiCond_Always);
    PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    PushStyleVar(ImGuiStyleVar_WindowBorderSize,0.f);
    PushStyleVar(ImGuiStyleVar_WindowRounding,0.f);
    PushStyleVar(ImGuiStyleVar_ItemSpacing,{10*u,9*u});
    PushStyleVar(ImGuiStyleVar_ScrollbarSize,std::round(15*u));
    PushStyleVar(ImGuiStyleVar_GrabMinSize,26*u);
    constexpr int flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground;
    Begin("##Zhenhe",nullptr,flags);
    auto dl=GetWindowDrawList();
    dl->AddRectFilled(frame.p,frame.end(),IM_COL32(12,33,37,246),9*u);
    dl->AddRectFilledMultiColor(frame.at(2,2),frame.at(width-2,155),
        IM_COL32(35,82,80,180),IM_COL32(28,71,68,148),0,0);
    dl->AddRect(frame.p,frame.end(),IM_COL32(217,193,140,178),9*u,0,1.35f*u);
    dl->AddRect(frame.at(6,6),frame.at(width-6,height-6),IM_COL32(161,181,149,63),6*u);
    for(float x:{13.f,width-13})for(float y:{13.f,height-13}){
        frame.stroke(x,y,x+(x<15?24:-24),y,brass,1.3f);
        frame.stroke(x,y,x,y+(y<15?24:-24),brass,1.3f);
        diamond(dl,frame.at(x,y),3.5f*u,brass);
    }
    frame.text("枕河 · 四时",36,52,42,ivory,0,script,213);
    art::riverside(dl,frame.at(265,13),frame.at(width-178,86),IM_COL32(224,205,159,194));
    Box close{frame.at(width-157,28),122,46,u};
    SetCursorScreenPos(close.p);
    if(InvisibleButton("##return",{close.w*u,close.h*u}))a.menu=false;
    audit(a,"返回",close);
    bool hover=IsItemHovered();
    dl->AddRectFilled(close.p,close.end(),hover?IM_COL32(67,102,98,255):IM_COL32(23,51,54,208),6*u);
    dl->AddRect(close.p,close.end(),hover?gold:lineInk,6*u);
    close.text("返回",16,23,20,ivory);
    close.text(a.keys.label(a.padActive?Action::Back:Action::Menu,a.padActive).c_str(),90,23,18,brass,.5f,nullptr,51);
    constexpr const char* titles[]={"时令","天气","漫游","渲染","地图","操控"};
    constexpr int count=int(std::size(titles));
    static_assert(count==menuPages);
    float tabw=(width-64)/count;
    for(int k=0;k<count;k++){
        Box tab{frame.at(32+k*tabw,98),tabw,61,u};
        SetCursorScreenPos(tab.p);
        PushID(800+k);
        if(InvisibleButton("##tab",{tabw*u,tab.h*u})){
            a.page=k;a.panel.navigating=false;
        }
        audit(a,titles[k],tab);
        PopID();
    }
    if(a.panel.last!=a.page){
        a.panel.last=a.page;
        a.panel.ensureVisible=true;
        a.panel.clear();
    }
    frame.stroke(31,159,width-31,159,IM_COL32(210,195,149,92));
    for(int k=0;k<count;k++){
        Box tab{frame.at(32+k*tabw,98),tabw,61,u};
        bool on=a.page==k;
        bool over=IsMouseHoveringRect(tab.p,tab.end())&&!a.panel.navigating;
        if(on||over){
            ImU32 t=on?IM_COL32(228,198,139,65):IM_COL32(133,213,190,53);
            dl->AddRectFilledMultiColor(tab.p,tab.end(),0,0,t,t);
        }
        if(on){
            tab.stroke(0,61,tabw,61,brass,2.55f);
            diamond(dl,tab.at(tabw*.5f,61),5.2f*u,brass);
        }
        ImU32 col=on?brass:over?ivory:soft;
        art::icon(dl,Motif(k),tab.at(tabw*.5f-26,30),26*u,col);
        tab.text(titles[k],tabw*.5f+17,30,22,col,.5f);
    }
    float top=174,foot=height-65;
    SetCursorScreenPos(frame.at(35,top));
    PushID(a.page);
    BeginChild("##body",{(width-57)*u,(foot-top)*u},false,ImGuiWindowFlags_NoBackground);
    audit(a,"##body",Box{GetWindowPos(),GetWindowWidth()/u,GetWindowHeight()/u,u});
    // Keep the full row targets away from the scroll thumb. The body
    // alone scrolls, keeping section switches and the return key visible.
    Journal j(a,u);
    switch(a.page){
        case 0: clockPage(j);break;
        case 1: weatherPage(j);break;
        case 2: journeyPage(j,w);break;
        case 3: renderPage(j,triangles);break;
        case 4: mapPage(j,w);break;
        case 5: inputPage(j);break;
    }
    j.finish();
    j.space(4);
    bool more=GetCursorScreenPos().y-GetStyle().ItemSpacing.y>GetWindowPos().y+GetWindowHeight()+.75f;
    EndChild();PopID();
    frame.stroke(32,foot+6,width-32,foot+6,IM_COL32(226,210,158,79));
    auto hint=[&](float x,float w,const char* key,const char* value){
        Box k{frame.at(x,height-46),w,28,u};
        dl->AddRectFilled(k.p,k.end(),IM_COL32(36,63,62,255),4*u);
        dl->AddRect(k.p,k.end(),IM_COL32(157,196,180,136),4*u);
        k.text(key,w*.5f,14,16,ivory,.5f,nullptr,w-6);
        k.text(value,w+10,14,17,muted);
    };
    hint(35,76,a.keys.pair(Action::PrevPage,Action::NextPage,a.padActive).c_str(),"翻页");
    hint(width*.273f,74,a.keys.directions(Action::MenuUp,a.padActive).c_str(),"选择");
    hint(width*.497f,65,a.keys.label(Action::Confirm,a.padActive).c_str(),"确认");
    if(more){
        frame.text(a.padActive?"向下查看更多":"下滚查看更多",width-61,height-32,17,brass,1);
        frame.stroke(width-52,height-35,width-45,height-28,brass,1.8f);
        frame.stroke(width-45,height-28,width-38,height-35,brass,1.8f);
    }else frame.text((a.keys.pair(Action::Menu,Action::Back,a.padActive)+"    返回").c_str(),
                     width-35,height-32,17,muted,1,nullptr,width*.25f);
    if(!a.editor.active()&&!a.editor.shield&&IsMouseClicked(ImGuiMouseButton_Left)&&IsMousePosValid()&&
       !IsMouseHoveringRect(frame.p,frame.end(),false))a.menu=false;
    End();
    PopStyleVar(6);
}
}
void setupUI(GLFWwindow* window){
    IMGUI_CHECKVERSION();CreateContext();
    auto& io=GetIO();io.IniFilename=nullptr;
    ImFontGlyphRangesBuilder ranges;
    // Restrict the atlas to displayed text so all size tiers fit without
    // regenerating textures during F11, page switches or slider changes.
    ranges.AddRanges(io.Fonts->GetGlyphRangesDefault());
    ranges.AddText("时令春夏秋冬日板控制区前往交互倒影模式隐藏图解跳转拉近万物性质着说明把握滑动级别腾至");
    constexpr auto places="栖云峰麓听松崖石泉台望江台栖霞塔醉月阁登塔道一二三四五六层行舟浣花埠乌篷桃听雨东南西北山茶径观澜亭听泉桥溪涧穿堂后门香绣连廊松风兰桂花酿晒台桃源记楼花架堂竹里巷锦绣居织户酒坊云舟阁书斋松月棋室风荷扇暖香家宴听琴舍";
    ranges.AddText(places);
    ranges.AddText("船头受阻，倒划船尾前划转向收桨制动按住继续");
    for(int i=0;i<actionCount;++i)ranges.AddText(spec(Action(i)).title);
    for(auto& g:bindingGroups)ranges.AddText(g.title);
    for(int k=0;k<key::end;++k)ranges.AddText(key::name(k).c_str());
    ranges.AddText("压于内只扳机独要这需自定键位主备选二改撤销复位冲突录入退格已修改圆点带连线沿用设置清除此键取消更替换绑定重复将移确认");
    ranges.AddText("保留开关全部没有断开无法识别该个项换为案返回恢复冲突正金色表示新键盘长按启轻两个动作选择输入？");
    ranges.AddText("翻页选择确认按住松开拖动靠拢摇杆手柄左右键切换滚动脚步步行精准慢快反转对焦帮助头部信号背景点击");
    ranges.AddText("左键点地选择近附路面台阶前方无法通行请换个落点停止右拖环视键鼠行走按住或松开即持续前进");
    ranges.AddText("格行走方式界面大小连转缓冲右轻动切换返回操控轻点复位方向标准特大紧凑缩放上下点击手柄已连接等待允许");
    ranges.AddText("自动流转暂停中气候时刻条预览光线侧身保持按下步伐到访街上跟随指引查看更多操作一览键盘菜单");
    ranges.AddText("会话偏好全屏导航位置显示指针取消脚下暂存随身清除记住提示选择正常调整启用使用快捷换个定向");
    ranges.AddText("场景划船手札时间流动中环境返回关闭地图设置上下在先再试一次来时长对照开启间隔选项释放漫游调距路面");
    ranges.AddText("、。％，！请注意常用驾驶快走左键单击键鼠按住行走持续前行暂停左右慢走加速点地位置手柄射线角度预览进度确认");
    ranges.AddText("游览点楼台漫游手记单击地图标记位置右键清除");
    ranges.AddText("叩响铜钟正在驶来可先岸上走靠近河沿石阶平行再按登船唤小舟途中划敲前进退坐标方向高低清除路过点亮信息地图单击右键自由埠头渡口宅院手记发现寻访本次游览足迹标记前厅到过取消目的地跟随所选任意位置入口连廊桥下泛舟下方西岭");
    for(auto& site:highlights){ranges.AddText(site.title);ranges.AddText(site.way);}
    for(auto& site:peakMarks){ranges.AddText(site.title);ranges.AddText(site.way);}
    ranges.AddText("溪水深约厘米枕河戏水下河起跳趟河站上攀登臂继续上次最远涉水浅滩深处河床游泳划水踩水鱼池石岸快慢游冲刺靠近石岸桃花埠出发走下入水继续上岸松开沿横渡");
    ranges.AddText("进入深水松开方向键踩水恢复耐力浅水可步行靠近石岸可以攀上去慢游或踩水划臂停留高度过桥消耗借力中途加速");
    ranges.AddText("跃起踏空纸鸢抓住松手攀爬翻越蹬墙壁横移自动跳离收伞开伞空中滑翔转向俯冲减速推低");
    ranges.AddText("不些栏杆站稳驻足歇脚休息最更受阻山脚出发山顶试飞向岩台优先也可耐力体力耗尽落水岸上距离恢复攀也可以下河游泳漫游起点");
    for(auto& pier:piers)ranges.AddText(pier.name);
    ranges.AddText("醉月楼戏台云水居望河台听涛亭栖霞亭桂花酿酒楼锦绣坊绣楼木梯观景阳台后巷打开店门请先离开门槛，再关门后可入靠近按进左右转上凉亭看");
    ranges.AddText("曝光、，移动加速滚轮变焦允许权限降低天气全屏换季高度显示状态");
    ranges.AddText("第一三人称跟随距离鼠标环视调轮廓线笔锋淡彩设色色阶强度墨浓明暗过渡湿晕染空间层次触");
    ranges.AddText("显示身体和影子彩墨设色笔触大小颜料厚度");
    ranges.AddText("鼠标菜单右键拖动转向按住灵敏度倍米秒视角与步速垂直行走恢复调整中心点复位返回单击画面继续结束游览画质流畅均衡原生。");
    ranges.AddText("查看猎装时域抗锯齿天空补光景深强度对焦距离切换视角");
    ranges.AddText("晴天多云细雨大雨大雾烟雨水雾浓度风向风力切换天气停后地面逐渐变干雨量路湿度阳光与雾浣花埠月洞门太阳随身地图截图失败请检查目录权限全屏");
    ranges.AddText("枕河镇四时听雨桥灯市长街水上看桥望月乌篷埠风荷廊云泛舟竹里巷南渡口栖霞塔园行朝丹枫晨曦灯夜落回到帧移步换景当前位置飞行漫游渲染写实动漫水墨油画三角形遮蔽影管线缓冲贴图描边粗细显示强度滤镜正午泛晕花瓣萤火与飘雪霜季暂停继续流动每天午夜气氛远雾调节快慢变焦视野提高降低自动保存纯画面退出收起接触光源偏角背外扩实时阴最终恢复默认值深法世界平反射边缘检测提取秒升高显隐雪每个调节·°");
    static ImVector<ImWchar> chars;
    ranges.BuildRanges(&chars);
    ImFontGlyphRangesBuilder brush;
    brush.AddText(places);
    brush.AddText("醉月楼戏台云水居望河台听涛亭栖霞亭桂花酿酒楼锦绣坊绣楼木梯观景阳台后巷");
    for(const auto& pier:piers)brush.AddText(pier.name);
    brush.AddText("听风园鱼池下枕河·四时听雨桥灯市长街水上看望月乌篷埠风荷廊云泛舟竹里巷南渡口栖霞塔园浣花洞门");
    brush.AddRanges(io.Fonts->GetGlyphRangesDefault());
    static ImVector<ImWchar> special;brush.BuildRanges(&special);
    static const ImWchar numbers[]={'0',':',0};
    for(size_t i=0;i<std::size(fontPixels);i++){
        ImFontConfig cfg;cfg.OversampleH=1;cfg.OversampleV=1;
        cfg.RasterizerMultiply=1.07f;
        auto& set=fonts[i];
        set={};
        for(auto path:{"C:/Windows/Fonts/msyh.ttc","C:/Windows/Fonts/simhei.ttf","C:/Windows/Fonts/simsun.ttc",
                       "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc","/System/Library/Fonts/PingFang.ttc"})
            if(std::filesystem::exists(path)){
                set.normal=io.Fonts->AddFontFromFileTTF(path,fontPixels[i],&cfg,chars.Data);break;
            }
        if(!set.normal)set.normal=io.Fonts->AddFontDefault();
        if(i!=0&&i!=3){
            set.script=fonts[i-1].script;set.digits=fonts[i-1].digits;
            continue;
        }
        cfg.RasterizerMultiply=1.f;
        set.script=set.digits=set.normal;
        for(auto path:{"C:/Windows/Fonts/STXINGKA.TTF","C:/Windows/Fonts/simkai.ttf"})
            if(std::filesystem::exists(path)){
                set.script=io.Fonts->AddFontFromFileTTF(path,i?128.f:67.f,&cfg,special.Data);break;
            }
        if(std::filesystem::exists("C:/Windows/Fonts/georgia.ttf"))
            set.digits=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/georgia.ttf",i?142.f:72.f,&cfg,numbers);
    }
    StyleColorsDark();
    auto& s=GetStyle();
    s.WindowRounding=12;s.FrameRounding=6;s.GrabRounding=4;s.ScrollbarRounding=4;
    s.WindowPadding={12,9};s.FramePadding={7,6};s.ItemSpacing={9,10};s.ScrollbarSize=6;s.GrabMinSize=10;
    auto* col=s.Colors;
    col[ImGuiCol_Text]=ImColor(cream);col[ImGuiCol_TextDisabled]=ImColor(166,187,183);
    col[ImGuiCol_WindowBg]=ImColor(19,38,42,244);col[ImGuiCol_Border]=ImColor(196,179,129,112);
    col[ImGuiCol_CheckMark]=ImColor(gold);col[ImGuiCol_Button]=ImColor(45,82,80);
    col[ImGuiCol_FrameBg]=ImColor(46,69,72);col[ImGuiCol_FrameBgHovered]=ImColor(57,86,88);
    col[ImGuiCol_FrameBgActive]=ImColor(56,98,94);col[ImGuiCol_ButtonHovered]=ImColor(63,103,99);
    col[ImGuiCol_SliderGrab]=ImColor(118,181,160);col[ImGuiCol_SliderGrabActive]=ImColor(cyan);
    col[ImGuiCol_ScrollbarBg]=ImColor(0,0,0,0);col[ImGuiCol_ScrollbarGrab]=ImColor(112,164,149,225);
    ImGui_ImplGlfw_InitForOpenGL(window,true);ImGui_ImplOpenGL3_Init("#version 410 core");
    // The GLFW context survives a monitor change. Upload once, then release
    // the per-size TTF copies and CPU atlas while keeping glyph metrics.
    if(ImGui_ImplOpenGL3_CreateDeviceObjects()){
        io.Fonts->ClearInputData();
        io.Fonts->ClearTexData();
    }
}
void drawUI(App& a,const World& world,size_t triangles,vec2 canvas,bool paint){
    auto& io=GetIO();
    if(a.menu&&!a.editor.active()&&!a.editor.shield)io.ConfigFlags&=~ImGuiConfigFlags_NoMouse;
    else io.ConfigFlags|=ImGuiConfigFlags_NoMouse;
    ImGui_ImplOpenGL3_NewFrame();ImGui_ImplGlfw_NewFrame();
    if(canvas.x>0&&canvas.y>0){
        io.DisplaySize={canvas.x,canvas.y};
        io.DisplayFramebufferScale={1,1};
    }
    const auto display=io.DisplaySize;
    if(display.x<1||display.y<1)return;
    MenuLayout design(display.x,display.y,a.panel.zoom);
    float u=a.menu?design.unit:std::clamp(design.unit,1.f,3.f);
    Fonts use=fonts[u<.92f?0:u<1.19f?1:u<1.65f?2:u<2.35f?3:4];
    normal=use.normal;digits=use.digits;script=use.script;
    io.FontDefault=normal;
    io.FontGlobalScale=std::round(19.f*u)/normal->FontSize;
    a.actionRect={};a.shortcuts.rects={};
    NewFrame();
    if(a.menu){
        bool blocked=a.editor.active()||a.editor.shield;
        if(blocked)BeginDisabled();
        panel(a,world,triangles);
        if(blocked)EndDisabled();
        if(a.editor.active())bindingOverlay(a,design);
    }
    else {
        hud(a,world,u);
        if(a.minimap&&a.hud)townMap(a,world,true,u);
    }
    Render();
    if(paint)ImGui_ImplOpenGL3_RenderDrawData(GetDrawData());
}
void shutdownUI(){
    ImGui_ImplOpenGL3_Shutdown();ImGui_ImplGlfw_Shutdown();DestroyContext();
}
}
