#include "interface.hpp"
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
void hints(ImDrawList* dl,ImVec2 size,const App& a,float margin){
    float y=size.y-51,x=size.x-25;
    auto hint=[&](const char* key,const char* text){
        float labelWidth=normal->CalcTextSizeA(16,1000,0,text).x;
        float width=normal->CalcTextSizeA(15,1000,0,key).x+14;
        if(x-width-labelWidth-10<margin)return;
        x-=width+labelWidth+10;
        dl->AddRectFilled({x,y},{x+width,y+25},IM_COL32(19,31,36,161),5);
        dl->AddRect({x,y},{x+width,y+25},IM_COL32(255,250,227,142),5);
        label(dl,normal,15,{x+7,y+4},cream,key,false);
        label(dl,normal,16,{x+width+8,y+3},cream,text);
        x-=18;
    };
    hint("Tab",a.travel.dragLook?"菜单":"鼠标菜单");
    if(a.camera.inspecting){
        hint("J","返回行走");
        if(size.x>810)hint("滚轮","调距离");
        if(size.x>616)hint(a.travel.dragLook?"右键拖动":"鼠标","环视");
        return;
    }
    if(a.camera.boat.active()){
        if(size.x>1220)hint("M","地图");
        if(size.x>1050)hint("P","切换视角");
        if(size.x>920)hint("Shift","加速");
        hint("E","靠岸");
        hint("AD","转向");
        hint("WS","划船");
        return;
    }
    if(size.x>830)hint("B","天气");
    if(size.x>1320&&!a.camera.fly)hint("J","查看猎装");
    if(size.x>1170)hint("M","地图");
    if(size.x>1040)hint("Shift","快走");
    if(size.x>744&&!a.camera.fly)hint("P","切换视角");
    if(a.camera.tour)hint("C","结束游览");
    else hint(a.travel.dragLook?"右键拖动":"鼠标","转向");
    hint("WASD",a.camera.fly?"移动":"行走");
}
const char* street(const Camera& c,const World& w){
    if(c.boat.active())return "行舟";
    if(!c.fly&&!c.tour)if(auto place=w.place(c.feet()))return place;
    return c.location();
}
void entranceHint(ImDrawList* dl,ImVec2 size,const Camera& c,const World& w){
    if(c.fly||c.tour||c.inspecting)return;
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
        if(b.state==Canoe::Boarding||b.state==Canoe::Landing)return;
        inWay=b.state==Canoe::Calling;
        const char* action=b.active()?"靠岸":inWay?"小舟在途中":
            glm::distance(b.center,pier.berth())<.01f?"登船":"唤船";
        title=std::string(pier.name)+"    "+action;
    }else return;
    float width=normal->CalcTextSizeA(17,1000,0,title.c_str()).x+(inWay?32:68);
    float x=floorf((size.x-width)*.5f),y=size.y-128;
    if(c.following()&&size.y<820)x+=floorf(size.x*.183f);
    dl->AddRectFilled({x,y},{x+width,y+40},IM_COL32(12,30,33,219),7);
    dl->AddRect({x,y},{x+width,y+40},IM_COL32(235,211,156,167),7);
    if(!inWay){
        dl->AddRectFilled({x+9,y+7},{x+36,y+33},gold,4);
        label(dl,normal,17,{x+17,y+10},ink,"E",false);
    }
    label(dl,normal,17,{x+(inWay?16:48),y+10},cream,title.c_str(),false);
}
void pointer(ImDrawList* dl,const App& a){
    const auto& pin=a.guide.pin;
    const auto& c=a.camera;
    if(!pin.title||c.tour||c.inspecting)return;
    vec3 d=pin.point-c.feet();
    float distance=std::sqrt(sq(d.x)+sq(d.z));
    float bearing=atan2f(d.x,-d.z)-glm::radians(c.yaw);
    char suffix[64];
    std::snprintf(suffix,sizeof(suffix),"   %.0f 米",distance);
    std::string name=std::string(pin.title)+suffix;
    if(pin.level&&distance<8.f&&std::abs(d.y)>.93f)
        name+=d.y>0?"   上方":"   下方";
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
void hud(App& a,const World& w){
    ImDrawList* dl=GetBackgroundDrawList();
    ImVec2 size=GetIO().DisplaySize;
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
            text+=a.camera.tour?"   /   自动游览":a.camera.fly?"   /   自由飞行":
                a.camera.inspecting?"   /   查看猎装":a.camera.following()?"   /   第三人称":"   /   第一人称";
            float width=normal->CalcTextSizeA(15,400,0,text.c_str()).x;
            dl->AddRectFilled({28,94},{48+width,119},IM_COL32(14,34,37,157),5);
            label(dl,normal,15,{38,98},cream,text.c_str(),false);
        }
        if(!a.menu&&!a.recording){
            pointer(dl,a);
            newEntry(dl,a);
            if(a.travel.centerDot&&a.focused&&!a.camera.tour&&!a.camera.following()&&!a.options.debug){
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
            if(a.camera.fly&&!a.camera.tour)
                label(dl,normal,15,{end+14,y+15},cream,"飞行  Q / E");
            hints(dl,size,a,end+(a.camera.fly?114:40));
            if(a.focused&&!a.options.debug)entranceHint(dl,size,a.camera,w);
        }
    }
    if(a.noticeLife>0||!a.focused){
        auto text=a.focused?a.notice.c_str():"单击画面继续";
        auto width=CalcTextSize(text).x;
        ImVec2 p{(size.x-width)/2,36};
        dl->AddRectFilled({p.x-14,p.y-8},{p.x+width+14,p.y+26},ink,7);
        label(dl,normal,17,p,cream,text,false);
    }
}
void section(const char* title){
    Spacing();
    auto p=GetCursorScreenPos();auto dl=GetWindowDrawList();
    diamond(dl,{p.x+5,p.y+9},3.8f,gold);
    label(dl,normal,16,{p.x+18,p.y-1},gold,title,false);
    float x=p.x+30+CalcTextSize(title).x;
    dl->AddLine({x,p.y+9},{p.x+GetContentRegionAvail().x,p.y+9},IM_COL32(205,179,124,66));
    Dummy({1,20});
}
bool choice(const char* title,bool active,float w,float height=33){
    PushStyleColor(ImGuiCol_Button,active?IM_COL32(220,184,123,255):IM_COL32(49,73,76,230));
    PushStyleColor(ImGuiCol_ButtonHovered,active?IM_COL32(252,214,146,255):IM_COL32(72,108,104,255));
    PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(143,159,125,255));
    PushStyleColor(ImGuiCol_Text,active?ink:cream);
    bool click=Button(title,{w,height});
    PopStyleColor(4);
    return click;
}
float column(float w,int n){return (w-GetStyle().ItemSpacing.x*(n-1))/n;}
void slider(const char* title,float& v,float lo,float hi,const char* fmt="%.2f"){
    AlignTextToFramePadding();TextUnformatted(title);
    SameLine(94);SetNextItemWidth(-1);
    PushID(title);SliderFloat("##value",&v,lo,hi,fmt,ImGuiSliderFlags_NoInput);PopID();
}
void clockPage(App& a){
    auto& c=a.clock;
    float width=GetContentRegionAvail().x;
    section("一日光景");
    auto p=GetCursorScreenPos();auto dl=GetWindowDrawList();
    sunClock(dl,{p.x+26,p.y+30},c.hour,23);
    label(dl,digits,37,{p.x+69,p.y+11},cream,timeText(c.hour).c_str(),false);
    SetCursorScreenPos({p.x+width-96,p.y+13});
    if(choice(c.running?"暂停时间":"继续流动",false,96))c.running=!c.running;
    SetCursorScreenPos({p.x,p.y+67});
    p=GetCursorScreenPos();
    InvisibleButton("##hour",{width,26});
    if(IsItemActive()){c.hour=glm::clamp((GetIO().MousePos.x-p.x)/width*24,0.f,23.999f);}
    ImU32 colors[]={IM_COL32(43,52,90,255),IM_COL32(81,92,147,255),IM_COL32(255,180,117,255),
        IM_COL32(128,197,213,255),IM_COL32(108,184,230,255),IM_COL32(151,205,211,255),
        IM_COL32(249,152,91,255),IM_COL32(109,96,160,255),IM_COL32(43,52,90,255)};
    for(int i=0;i<8;i++){
        float x=p.x+width*i/8;
        dl->AddRectFilledMultiColor({x,p.y+8},{x+width/8+1,p.y+18},colors[i],colors[i+1],colors[i+1],colors[i]);
    }
    float x=p.x+c.hour/24*width;
    dl->AddCircleFilled({x,p.y+13},8,cream,22);
    dl->AddCircleFilled({x,p.y+13},4,IM_COL32(143,92,53,255),20);
    int k=0;
    for(auto name:{"晨曦","正午","落霞","灯夜"}){
        if(k)SameLine();
        if(choice(name,false,column(width,4)))c.hour=std::array<float,4>{6.38f,12.f,17.53f,20.4f}[k];
        k++;
    }
    slider("一天时长",c.daySeconds,30.f,1800.f,"%.0f 秒");
    section("四时流转");
    for(int i=0;i<4;i++){
        if(i)SameLine();
        if(choice(quarter[i],int(c.seasonTarget)==i,column(width,4),42))c.choose(i);
    }
    Checkbox("自动换季",&c.cycle);
    if(c.cycle){
        AlignTextToFramePadding();TextUnformatted("每季时长");
        SameLine(94);SetNextItemWidth(-1);
        if(SliderInt("##duration",&c.daysPerSeason,1,90,"%d 天",ImGuiSliderFlags_NoInput))c.daysElapsed=0;
    }
    Spacing();
    TextDisabled("空格  暂停时间      [  ]  调时      T  换季");
}
void weatherPage(App& a){
    auto& air=a.options.air;
    float width=GetContentRegionAvail().x;
    section("天气");
    for(int i=0;i<Weather::count;i++){
        if(i%3)SameLine();
        if(choice(skies[i],i==air.mode,column(width,3),34))air.choose(i);
    }
    TextDisabled("B  切换天气      雨停后地面逐渐变干");
    section("风与雨");
    slider("风力",air.wind,0,3.f);
    slider("风向",air.angle,-180.f,180.f,"%.0f°");
    Text("雨量  %.0f%%        路面湿度  %.0f%%",air.rain*100,air.wet*100);
    Checkbox("花瓣、萤火与飞雪",&a.options.particles);
    section("阳光与雾");
    slider("太阳偏角",a.options.sunAngle,-180,180,"%.0f°");
    slider("水雾浓度",air.mistTarget,0,1.4f);
    slider("远雾",a.options.haze,0,2.4f);
    slider("灯光泛晕",a.options.bloom,0,2.25f);
    slider("曝光",a.options.exposure,.55f,1.65f);
    Checkbox("实时阴影",&a.options.shadow);
    SameLine(width*.5f);Checkbox("倒影",&a.options.reflection);
}
#include "town_map.inl"
void journeyPage(App& a,const World& w){
    float width=GetContentRegionAvail().x;
    section("行走视角     P");
    if(choice("第一人称",!a.camera.following()&&!a.camera.fly,column(width,2)))
        a.camera.perspective(w,false);
    SameLine();
    if(choice("第三人称",a.camera.following(),column(width,2)))
        a.camera.perspective(w,true);
    if(a.camera.inspecting)slider("查看距离",a.camera.inspectDistance,portraitMin,portraitMax,"%.2f 米");
    else if(a.camera.following())slider("跟随距离",a.camera.followDistance,followMin,followMax,"%.2f 米");
    else slider("垂直视野",a.camera.fov,minFov,maxFov,"%.0f°");
    slider("灵敏度",a.travel.sensitivity,.25f,2.5f,"%.2f 倍");
    slider("步行速度",a.travel.walkSpeed,1.1f,3.4f,"%.2f 米/秒");
    Checkbox("按住右键转向",&a.travel.dragLook);
    SameLine(width*.57f);Checkbox("中心点",&a.travel.centerDot);
    if(!a.camera.following())Checkbox("第一人称显示身体和影子",&a.options.firstBody);
    if(!a.camera.fly&&!a.camera.boat.active()){
        if(Button(a.camera.inspecting?"返回行走    J":"查看猎装    J",{column(width,2),32})){
            a.camera.inspect();a.menu=false;
        }
        SameLine();
    }
    if(Button("恢复视角与步速",{-1,32})){
        a.camera.inspecting=false;
        a.travel={};a.camera.fov=defaultFov;a.camera.followDistance=followDefault;a.options.firstBody=true;
    }
    TextDisabled(a.camera.following()?"鼠标环视，滚轮调距离，中键复位":"滚轮调整视野，中键复位。Tab 返回行走");
    section("枕河镇");
    townMap(a,w);
    TextColored(ImColor(gold),"当前位置    %s",street(a.camera,w));
    SameLine(width*.64f);Checkbox("随身地图  M",&a.minimap);
    auto key=[&](ImU32 color,const char* name){
        ImVec2 p=GetCursorScreenPos();
        diamond(GetWindowDrawList(),{p.x+5,p.y+10},4.f,color);
        Dummy({13,17});SameLine(0,4);TextUnformatted(name);
    };
    key(gold,"门");SameLine(width*.19f);
    key(IM_COL32(134,221,251,255),"河埠");SameLine(width*.42f);
    key(cyan,"游览点");SameLine(width*.69f);
    key(IM_COL32(250,150,108,255),"楼台");
    guidebook(a);
    section("移步换景");
    for(int i=0;i<int(views.size());i++){
        if(i%3)SameLine();
        bool here=glm::distance(a.camera.eye,views[i].eye)<.45f;
        if(choice(views[i].name,here&&!a.camera.tour,column(width,3))){
            a.landmark=i;a.camera.jump(i);a.options.debug=0;
        }
    }
    if(choice("自动游览",a.camera.tour,column(width,2)))a.camera.toggleTour(w);
    SameLine();
    if(choice(a.camera.fly?"落地步行":"自由飞行",false,column(width,2)))a.camera.toggleFlight(w);
    if(Button("保存纯画面    F12",{-1,34}))a.save=true;
    section("操作");
    TextUnformatted("E  开关门 / 唤船 / 上下船 / 敲钟");
    TextUnformatted("划船    W / S  前进后退    A / D  转向");
    TextUnformatted("WASD  移动     Shift  快走     方向键  转向");
    TextUnformatted("F  步行 / 飞行     Q / E  降低 / 升高");
    TextUnformatted("C  自动游览     V  下一景     R  回到长街");
    TextUnformatted("H  显隐信息     F11  全屏     Esc  关闭或退出");
}
void renderPage(App& a,size_t tris){
    float width=GetContentRegionAvail().x;
    auto& o=a.options;
    section("画质");
    const char* modes[]={"流畅","均衡","原生"};
    for(int i=0;i<3;i++){
        if(i)SameLine();
        if(choice(modes[i],int(o.quality)==i,column(width,3)))o.quality=Quality(i);
    }
    if(a.fps>0)TextDisabled("%.0f FPS      %.1f 万三角形      OpenGL 4.1",a.fps,tris/10000.);
    else TextDisabled("%.1f 万三角形      OpenGL 4.1",tris/10000.);
    section("着色风格");
    for(int i=0;i<4;i++){
        if(i)SameLine();
        if(choice(styles[i],i==o.style,column(width,4))){o.style=i;o.debug=0;}
    }
    slider("光源偏角",o.sunAngle,-180,180,"%.0f°");
    slider("曝光",o.exposure,.55f,1.65f);
    auto& art=o.art[o.style];
    if(o.style==1||o.style==2){
        slider(o.style==1?"轮廓线":"笔锋",art.edges,0,2.15f);
        slider(o.style==1?"色阶强度":"墨色浓度",art.strength,0,1);
        slider(o.style==1?"明暗过渡":"湿墨晕染",art.softness,0,1);
        slider("空间层次",art.depth,0,1);
        if(o.style==2)slider("彩墨设色",o.inkTint,0,1);
    }else if(o.style==3){
        slider("笔触强度",art.strength,0,1);
        slider("笔触大小",art.softness,0,1);
        slider("颜料厚度",art.depth,0,1);
    }else{
        slider("天空补光",o.skyFill,.45f,1.8f);
        slider("景深强度",o.aperture,0,1);
        if(o.aperture>.001f)slider("对焦距离",o.focus,.65f,21.f,"%.2f 米");
        if(o.quality!=Quality::Fast)Checkbox("时域抗锯齿",&o.temporal);
    }
    Checkbox("实时阴影",&o.shadow);SameLine(width*.5f);Checkbox("水面倒影",&o.reflection);
    Checkbox("接触阴影",&o.ao);SameLine(width*.5f);Checkbox("背面外扩",&o.outline);
    section("管线缓冲区");
    for(int i=0;i<7;i++){
        if(i%3)SameLine();
        if(choice(buffers[i],i==o.debug,column(width,3)))o.debug=i;
    }
    Spacing();
    TextDisabled("1 - 4  切换风格       G  切换缓冲区");
    if(Button("恢复渲染默认值",{-1,34})){
        Weather air=o.air;
        o=Options{};o.air=air;
    }
}
void panel(App& a,const World& w,size_t triangles){
    int& page=a.page;
    auto size=GetIO().DisplaySize;
    float width=std::min(406.f,size.x-32);
    // Leave the map, legend and entry directions together on taller displays.
    float height=std::min(size.y-36,page==2?990.f:741.f);
    ImVec2 corner(size.x-width-18,18);
    SetNextWindowPos(corner,ImGuiCond_Always);
    SetNextWindowSize({width,height},ImGuiCond_Always);
    Begin("##Zhenhe",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    auto p=GetCursorScreenPos();auto dl=GetWindowDrawList();
    float avail=GetContentRegionAvail().x;
    label(dl,script,32,p,cream,"枕河 · 四时",false);
    SetCursorScreenPos({p.x+avail-88,p.y+1});
    if(choice("收起  Tab",false,88,31))a.menu=false;
    SetCursorScreenPos({p.x,p.y+50});
    int i=0;
    for(auto name:{"时令","天气","漫游","渲染"}){
        if(i)SameLine();
        if(choice(name,page==i,column(avail,4),36))page=i;
        ++i;
    }
    PushID(page);
    BeginChild("##body",{0,0},false,ImGuiWindowFlags_AlwaysVerticalScrollbar);
    if(page==0)clockPage(a);
    if(page==1)weatherPage(a);
    if(page==2)journeyPage(a,w);
    if(page==3)renderPage(a,triangles);
    EndChild();PopID();
    // A pressed button can temporarily block IsWindowHovered() on its parent.
    // Only close for a genuine click outside the entire panel.
    if(IsMouseClicked(ImGuiMouseButton_Left)&&IsMousePosValid()&&
       !IsMouseHoveringRect(corner,{corner.x+width,corner.y+height},false))
        a.menu=false;
    End();
}
}
void setupUI(GLFWwindow* window){
    IMGUI_CHECKVERSION();CreateContext();
    auto& io=GetIO();io.IniFilename=nullptr;
    ImFontGlyphRangesBuilder ranges;
    ranges.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
    constexpr auto places="栖霞塔醉月阁登塔道一二三四五六层行舟浣花埠乌篷桃听雨东南西北山茶径观澜亭听泉桥穿堂后门香绣连廊松风兰桂花酿晒台桃源记楼花架堂竹里巷锦绣居织户酒坊云舟阁书斋松月棋室风荷扇暖香家宴听琴舍";
    ranges.AddText(places);
    ranges.AddText("游览点楼台漫游手记单击地图标记位置右键清除");
    ranges.AddText("叩响铜钟正在驶来可先岸上走靠近河沿石阶平行再按登船唤小舟途中划敲前进退坐标方向高低清除路过点亮信息地图单击右键自由埠头渡口宅院手记发现寻访本次游览足迹标记前厅到过取消目的地跟随所选任意位置入口连廊桥下泛舟下方西岭");
    for(auto& site:highlights){ranges.AddText(site.title);ranges.AddText(site.way);}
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
    ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=1;
    normal=nullptr;
    for(auto path:{"C:/Windows/Fonts/msyh.ttc","C:/Windows/Fonts/simhei.ttf","C:/Windows/Fonts/simsun.ttc",
                   "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc","/System/Library/Fonts/PingFang.ttc"})
        if(std::filesystem::exists(path)){normal=io.Fonts->AddFontFromFileTTF(path,17,&cfg,chars.Data);break;}
    if(!normal)normal=io.Fonts->AddFontDefault();
    script=normal;digits=normal;
    ImFontGlyphRangesBuilder brush;
    brush.AddText(places);
    brush.AddText("醉月楼戏台云水居望河台听涛亭栖霞亭桂花酿酒楼锦绣坊绣楼木梯观景阳台后巷");
    brush.AddText("枕河·四时听雨桥灯市长街水上看望月乌篷埠风荷廊云泛舟竹里巷南渡口栖霞塔园浣花洞门");
    brush.AddRanges(io.Fonts->GetGlyphRangesDefault());
    static ImVector<ImWchar> special;brush.BuildRanges(&special);
    for(auto path:{"C:/Windows/Fonts/STXINGKA.TTF","C:/Windows/Fonts/simkai.ttf"})
        if(std::filesystem::exists(path)){script=io.Fonts->AddFontFromFileTTF(path,41,&cfg,special.Data);break;}
    if(std::filesystem::exists("C:/Windows/Fonts/georgia.ttf"))
        digits=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/georgia.ttf",36,&cfg);
    StyleColorsDark();
    auto& s=GetStyle();
    s.WindowRounding=12;s.FrameRounding=6;s.GrabRounding=4;s.ScrollbarRounding=4;
    s.WindowPadding={21,21};s.FramePadding={7,6};s.ItemSpacing={9,10};s.ScrollbarSize=6;s.GrabMinSize=10;
    auto* col=s.Colors;
    col[ImGuiCol_Text]=ImColor(cream);col[ImGuiCol_TextDisabled]=ImColor(166,187,183);
    col[ImGuiCol_WindowBg]=ImColor(19,38,42,244);col[ImGuiCol_Border]=ImColor(196,179,129,112);
    col[ImGuiCol_CheckMark]=ImColor(gold);col[ImGuiCol_Button]=ImColor(45,82,80);
    col[ImGuiCol_FrameBg]=ImColor(46,69,72);col[ImGuiCol_FrameBgHovered]=ImColor(57,86,88);
    col[ImGuiCol_FrameBgActive]=ImColor(56,98,94);col[ImGuiCol_ButtonHovered]=ImColor(63,103,99);
    col[ImGuiCol_SliderGrab]=ImColor(118,181,160);col[ImGuiCol_SliderGrabActive]=ImColor(cyan);
    col[ImGuiCol_ScrollbarBg]=ImColor(0,0,0,0);col[ImGuiCol_ScrollbarGrab]=ImColor(75,108,103,197);
    ImGui_ImplGlfw_InitForOpenGL(window,true);ImGui_ImplOpenGL3_Init("#version 410 core");
}
void drawUI(App& a,const World& world,size_t triangles){
    if(a.menu)GetIO().ConfigFlags&=~ImGuiConfigFlags_NoMouse;
    else GetIO().ConfigFlags|=ImGuiConfigFlags_NoMouse;
    ImGui_ImplOpenGL3_NewFrame();ImGui_ImplGlfw_NewFrame();NewFrame();
    hud(a,world);
    if(a.minimap&&a.hud&&!a.menu)townMap(a,world,true);
    if(a.menu)panel(a,world,triangles);
    Render();ImGui_ImplOpenGL3_RenderDrawData(GetDrawData());
}
void shutdownUI(){
    ImGui_ImplOpenGL3_Shutdown();ImGui_ImplGlfw_Shutdown();DestroyContext();
}
}
