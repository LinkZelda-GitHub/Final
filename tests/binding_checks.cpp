#include "controls.hpp"
#include "preferences.hpp"
#include "traversal.hpp"
#include <glad/gl.h>
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <set>

// Only the hidden GLFW window receives these events.
extern "C" {
void _glfwInputWindowFocus(GLFWwindow*,int);
void _glfwInputKey(GLFWwindow*,int,int,int,int);
void _glfwInputCursorPos(GLFWwindow*,double,double);
void _glfwInputMouseClick(GLFWwindow*,int,int,int);
void _glfwInputScroll(GLFWwindow*,double,double);
}
using namespace zh;
namespace {
using A=Action;
void require(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
void roundtrip(const Bindings& source){
    App a,b;
    a.keys=source;a.travel.sensitivity=1.32f;
    std::istringstream input(controlSettings(a));
    loadControls(input,b);
    require(controlSettings(a)==controlSettings(b),"saved keys changed");
}
void layout(){
    Bindings initial;
    require(initial.valid()&&initial.defaultFor(false)&&initial.defaultFor(true),"defaults conflict");
    std::set<std::string> fields;
    int checks=0;
    for(int k=0;k<key::end;k++){
        if(key::token(k).empty())continue;
        require(key::parse(key::token(k))==k&&!key::name(k).empty(),"unreadable physical input");
    }
    for(int i=0;i<actionCount;i++){
        auto a=A(i);
        require(fields.insert(spec(a).id).second,"duplicate INI name");
        for(int c=0;c<slotsPerAction;c++){
            KeySlot slot{a,c};
            auto changed=initial.propose(slot,c<keysPerAction?GLFW_KEY_F8:key::pad+GLFW_GAMEPAD_BUTTON_GUIDE);
            require(!changed.error&&changed.next.valid(),"failed to assign a free key");
            auto restore=changed.next.propose(slot,spec(a).defaults[c]);
            require(!restore.error&&restore.next.values==initial.values,"single key reset");
            roundtrip(changed.next);++checks;
        }
    }
    auto flip=initial.propose({A::Forward,0},'S');
    require(!flip.error&&flip.conflicts&&flip.exchange,"missing swap");
    auto& after=flip.next;
    require(after.first(A::ClimbUp,false)=='S'&&after.first(A::SwimDown,false)=='W'&&
            after.first(A::Dive,false)=='S'&&after.first(A::Brake,false)=='W',"movement inheritance");
    auto row=after.propose({A::Paddle,0},'W');
    require(row.exchange&&row.next.first(A::Brake,false)=='S'&&row.next.first(A::Dive,false)=='S',
            "local rowing override escaped its context");
    auto different=initial.propose({A::Rise,0},'Q');
    require(different.conflicts==1&&different.exchange&&different.next.first(A::Interact,false)=='E'&&
            different.next.first(A::NextPage,false)=='E',"E and Q contexts interfered");
    auto jump=initial.propose({A::Jump,0},'E');
    require(jump.exchange&&!jump.error&&jump.next.first(A::Interact,false)==GLFW_KEY_SPACE&&
            jump.next.first(A::Dock,false)=='E'&&jump.next.first(A::PauseAlt,false)==GLFW_KEY_SPACE&&
            jump.next.first(A::Deploy,false)=='E',"jump swap broke docking");
    roundtrip(jump.next);
    auto use=initial.propose({A::Interact,0},GLFW_KEY_SPACE);
    require(use.exchange&&!use.error&&use.next.values==jump.next.values,"asymmetric interact/jump swap");
    // A valid proposal must preserve the requested slot, leave the
    // original untouched and produce a complete, reloadable layout.
    auto evolving=initial;
    for(int i=0;i<actionCount;++i)for(int col=0;col<slotsPerAction;++col){
        KeySlot s{A(i),col};
        for(int key:{initial.get(A((i*13+31)%actionCount),col>=keysPerAction?keysPerAction:0),
                     col>=keysPerAction?key::lsDown:GLFW_KEY_SPACE,spec(s.action).defaults[col]}){
            auto old=evolving;
            auto plan=evolving.propose(s,key);
            require(old.values==evolving.values,"proposal applied too early");
            if(plan.error)continue;
            require(plan.next.valid()&&plan.next.raw(s)==key,"invalid conflict resolution");
            evolving=plan.next;
        }
        if(col==slotsPerAction-1)roundtrip(evolving);
    }
    auto extra=initial.propose({A::Forward,1},'S');
    require(extra.conflicts&&!extra.exchange&&extra.next.first(A::Backward,false)==0,
            "occupied alternate must be disclosed");
    require(initial.propose({A::Forward,0},key::wheelUp).error,"scroll allowed on held movement");
    require(initial.propose({A::Jump,0},key::lt).error,"controller in mouse slot");
    require(initial.propose({A::Menu,0},0).error,"stranded keyboard user");
    require(initial.propose({A::Menu,0},-5).error,"negative key code");
    require(initial.propose({A::Count,0},10).error,"invalid command");
    auto reassigned=after;
    for(int i=0;i<actionCount;i++){
        auto change=reassigned.propose({A(i),1},GLFW_KEY_F1+(i%12));
        if(!change.error)reassigned=change.next;
    }
    roundtrip(reassigned);
    // Load more than the old 64-line limit, including cross-context swaps.
    App edited;
    for(int i=0;i<actionCount;i++){
        auto change=edited.keys.propose({A(i),2},i<26?'A'+i:0);
        if(!change.error)edited.keys=change.next;
    }
    std::ostringstream all;
    for(int i=0;i<actionCount;i++){
        all<<"bind."<<spec(A(i)).id<<"=";
        for(int j=0;j<slotsPerAction;j++)all<<(j?",":"")<<key::token(edited.keys.values[i][j]);
        all<<"\r\n";
    }
    all<<"walkSpeed=2.65\r\n";
    App read;
    std::istringstream many(all.str());
    loadControls(many,read);
    require(read.keys.values==edited.keys.values&&read.travel.walkSpeed==2.65f,"long or CRLF layout truncated");
    App old;
    std::istringstream bad("uiPercent=115\nmouseSensitivity=1.3\nbind.forward=Esc,-,-,PadLsUp,-\n"
        "bind.lookDown=*,*\nbind.menu=-,-,-,-,-\nbind.dock=Bad,-,-,-,-\nbind.left=NotAKey\n");
    loadControls(bad,old);
    require(old.keys.values==initial.values&&old.panel.zoom==2&&old.travel.sensitivity==1.3f,
            "invalid file disabled menu or lost comfort settings");
    auto testFile=std::filesystem::temp_directory_path()/
        ("Zhenhe-check-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".ini");
    App saved;
    ControlFile io(testFile,saved);
    require(!std::filesystem::exists(testFile)&&io.save(saved)&&!std::filesystem::exists(testFile),
            "wrote untouched file");
    saved.keys=after;
    require(io.save(saved),"write new preferences");
    saved.keys=row.next;
    require(io.save(saved),"replace preferences");
    std::ifstream stream(testFile);
    App loaded;
    loadControls(stream,loaded);stream.close();
    std::filesystem::remove(testFile);
    require(loaded.keys.values==row.next.values,"reopened file has wrong keys");
    std::cout<<actionCount<<" actions, "<<checks<<" assign/reset/save cases OK\n";
}

bool connected=false;
GLFWgamepadstate pad{};
int readPad(int id,GLFWgamepadstate* state){
    if(!connected||id!=GLFW_JOYSTICK_1)return GLFW_FALSE;
    *state=pad;return GLFW_TRUE;
}
std::map<std::string,vec2> centers;
void input(GLFWwindow* win){
    World w;w.build();
    App a;
    Controls controls(readPad);
    controls.attach(win);setupUI(win);
    a.panel.inspect=[](const char* id,vec2 p,vec2 d){centers[id]=p+.5f*d;};
    Camera& c=a.camera;
    c.jump(startView);
    _glfwInputWindowFocus(win,GLFW_TRUE);
    auto step=[&](int n=1){
        for(int i=0;i<n;i++){
            controls.update(win,a,w,1.f/60);
            a.time+=1.f/60;centers.clear();
            drawUI(a,w,0,{},false);
            controls.syncCursor(win,a);
        }
    };
    auto press=[&](int k,int value){_glfwInputKey(win,k,glfwGetKeyScancode(k),value,0);};
    auto tap=[&](int k){press(k,GLFW_PRESS);press(k,GLFW_RELEASE);step();};
    auto mouse=[&](int b,int action){_glfwInputMouseClick(win,b,action,0);step();};
    auto click=[&](vec2 p){
        _glfwInputCursorPos(win,p.x,p.y);step(2);
        mouse(0,GLFW_PRESS);mouse(0,GLFW_RELEASE);step(2);
    };
    auto at=[&](const char* name){
        if(!centers.count(name))throw std::runtime_error(std::string("missing ")+name);
        click(centers.at(name));
    };
    auto dialog=[&](int i){
        auto b=a.editor.buttons[i];
        require(b[2]>b[0],"no modal button");
        click({(b[0]+b[2])*.5f,(b[1]+b[3])*.5f});
    };
    auto padTap=[&](int k){
        pad.buttons[k]=GLFW_PRESS;step();
        pad.buttons[k]=GLFW_RELEASE;step(2);
    };
    auto bind=[&](A action,int code,int col=0){
        auto choice=a.keys.propose({action,col},code);
        require(!choice.error,"unable to configure test input");
        a.keys=choice.next;
    };
    step(3);
    vec3 start=c.eye;
    tap(GLFW_KEY_TAB);step(2);at("操控");at("自定键位");
    require(a.panel.bindings==3&&a.menu,"missing key editor");
    tap(GLFW_KEY_HOME);
    for(int k=0;k<3;++k)tap(GLFW_KEY_DOWN);
    tap(GLFW_KEY_RIGHT);tap(GLFW_KEY_DOWN);tap(GLFW_KEY_ENTER);step();
    require(a.editor.active()&&a.editor.slot==KeySlot{A::Backward,1},"navigation dropped alternate column");
    tap(GLFW_KEY_ESCAPE);step();
    tap(GLFW_KEY_END);step(4);tap(GLFW_KEY_ENTER);step();
    require(a.editor.active()&&a.editor.slot==KeySlot{A::Orbit,1},"last alternate not reachable");
    tap(GLFW_KEY_ESCAPE);step();
    tap(GLFW_KEY_HOME);step(4);
    at("bind.forward.0");
    require(a.editor.phase==BindingEditor::Listen,"click did not start capture");
    tap('S');
    require(a.editor.phase==BindingEditor::Conflict&&a.keys.first(A::Forward,false)=='W',"conflict applied before confirmation");
    tap(GLFW_KEY_ESCAPE);step();
    require(!a.editor.active()&&a.menu&&a.keys.defaultFor(false)&&!glfwWindowShouldClose(win),"cancel leaked");
    at("bind.forward.0");tap('S');step();dialog(0);
    require(a.keys.first(A::Forward,false)=='S'&&a.keys.first(A::Backward,false)=='W'&&a.menu,"swap button failed");
    at("撤销上次");
    require(a.keys.defaultFor(false),"undo did not restore linked actions");
    at("bind.forward.0");tap('U');step(2);
    at("bind.forward.0");tap(GLFW_KEY_DELETE);step(2);
    require(a.keys.defaultFor(false),"keyboard cannot reset one key");
    at("bind.forward.0");tap('I');step(2);
    require(a.keys.first(A::Paddle,false)=='I'&&!a.editor.active(),"primary key failed");
    at("bind.forward.1");mouse(3,GLFW_PRESS);mouse(3,GLFW_RELEASE);step();
    require(a.keys.get(A::Forward,1)==key::mouse+3,"side button not assigned");
    at("bind.forward.1");tap(GLFW_KEY_BACKSPACE);step();
    require(a.keys.get(A::Forward,1)==0,"erase alternate");
    at("bind.forward.2");tap(GLFW_KEY_F12);step();
    require(!a.save&&a.editor.phase==BindingEditor::Conflict,"function key leaked");
    tap(GLFW_KEY_ENTER);step();
    require(!a.save&&a.keys.get(A::Forward,2)==GLFW_KEY_F12,"capture leaked screenshot");
    at("bind.forward.2");dialog(1);
    require(a.keys.get(A::Forward,2)==0&&a.menu,"restore key failed");
    at("bind.backward.0");tap(GLFW_KEY_TAB);step();
    require(a.menu&&a.editor.phase==BindingEditor::Conflict,"menu key leaked from dialog");
    tap(GLFW_KEY_ESCAPE);step();
    at("bind.backward.0");
    press(GLFW_KEY_ESCAPE,GLFW_PRESS);step(42);press(GLFW_KEY_ESCAPE,GLFW_RELEASE);step();
    require(a.menu&&!glfwWindowShouldClose(win)&&a.editor.phase==BindingEditor::Conflict,"held Esc not bindable");
    dialog(2);
    at("bind.forward.1");_glfwInputScroll(win,0,1);step();
    require(a.editor.active()&&a.editor.feedbackTime>0,"invalid wheel silently accepted");
    dialog(2);
    at("bind.forward.1");
    _glfwInputWindowFocus(win,GLFW_FALSE);step(2);
    require(!a.editor.active()&&a.menu,"focus loss kept listening");
    _glfwInputWindowFocus(win,GLFW_TRUE);step(2);
    tap(GLFW_KEY_TAB);step();
    require(!a.menu&&c.eye==start,"movement while rebinding");
    press('W',GLFW_PRESS);step(12);press('W',GLFW_RELEASE);step();
    require(c.eye==start,"retired movement key still active");
    press('I',GLFW_PRESS);step(14);
    require(glm::distance(c.eye,start)>.28f,"changed movement ignored");
    tap(GLFW_KEY_TAB);step();vec3 stopped=c.eye;tap(GLFW_KEY_TAB);step(12);
    require(c.eye==stopped,"held remapped key leaked through menu");
    press('I',GLFW_RELEASE);step();
    bind(A::Menu,GLFW_KEY_F8);
    bind(A::View,key::mouse+3);
    bind(A::Shot,GLFW_KEY_F9);
    bind(A::NextPage,'U');
    tap(GLFW_KEY_TAB);tap('P');require(!a.menu&&!c.thirdPerson,"obsolete shortcuts fired");
    mouse(3,GLFW_PRESS);mouse(3,GLFW_RELEASE);
    require(c.thirdPerson,"camera not on mouse side key");
    tap(GLFW_KEY_F9);require(a.save,"remapped screenshot");a.save=false;
    tap(GLFW_KEY_F8);step();
    require(a.menu&&a.page==5,"new menu key");
    tap('E');require(a.page==5,"old page command");
    tap('U');require(a.page==0,"new page command");
    at("操控");step();
    at("全部复位");dialog(2);
    require(a.keys.first(A::Menu,false)==GLFW_KEY_F8,"restore cancelled but applied");
    at("全部复位");dialog(0);
    require(a.keys.defaultFor(false)&&a.keys.defaultFor(true)&&a.menu,"reset all failed");
    bind(A::Confirm,key::mouse+1);
    tap(GLFW_KEY_HOME);step(3);
    for(int k=0;k<3;++k)tap(GLFW_KEY_DOWN);
    mouse(1,GLFW_PRESS);mouse(1,GLFW_RELEASE);
    require(a.editor.active()&&a.editor.slot==KeySlot{A::Forward,0},"right-button confirm lost focus");
    tap(GLFW_KEY_ESCAPE);step(3);
    a.keys=Bindings{};
    bind(A::Back,GLFW_KEY_ENTER);
    at("bind.forward.0");tap('S');step();tap(GLFW_KEY_ENTER);step();
    require(!a.editor.active()&&a.keys.first(A::Forward,false)=='W',"remapped cancel confirmed instead");
    at("bind.forward.0");tap('S');step();tap(GLFW_KEY_ESCAPE);step();
    require(!a.editor.active()&&a.keys.first(A::Forward,false)=='S',"remapped confirm cancelled instead");
    a.keys=Bindings{};
    at("手柄");
    connected=true;
    pad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]=-1;
    step(26);require(a.padConnected&&a.editor.pad,"controller not attached");
    at("bind.forward.3");
    pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]=-1;step();
    pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]=0;step();
    require(a.editor.phase==BindingEditor::Conflict,"stick conflict missing");
    padTap(GLFW_GAMEPAD_BUTTON_A);
    require(a.keys.get(A::Forward,3)==key::rsUp&&a.keys.get(A::LookUp,3)==key::lsUp,"stick swap failed");
    at("bind.forward.3");padTap(GLFW_GAMEPAD_BUTTON_Y);
    require(a.editor.phase==BindingEditor::Conflict,"pad individual reset missing");
    padTap(GLFW_GAMEPAD_BUTTON_B);
    at("bind.forward.4");padTap(GLFW_GAMEPAD_BUTTON_X);
    require(a.keys.get(A::Forward,4)==0&&!a.editor.active(),"clear secondary pad binding");
    at("bind.forward.4");pad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=1;step();
    pad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=-1;step();
    require(a.editor.phase==BindingEditor::Conflict,"trigger not captured");
    padTap(GLFW_GAMEPAD_BUTTON_B);
    require(!a.editor.active()&&a.menu&&a.keys.get(A::Slow,3)==key::lt,"controller cancel leaked");
    at("bind.forward.4");connected=false;step();
    require(!a.editor.active()&&a.menu&&!a.padConnected,"disconnected controller stuck in capture");
    connected=true;step(24);
    tap(GLFW_KEY_TAB);step();
    vec3 before=c.eye;
    float pitch=c.pitch;
    pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]=-.74f;step(24);
    pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]=0;step();
    require(glm::distance(before,c.eye)>.26f&&c.pitch==pitch,"remapped analog movement");
    pad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=-.72f;step(12);
    pad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=0;step();
    require(c.pitch>pitch+3,"remapped analog camera");
    // Verify that individual actions stay independent across the same key.
    a.keys=Bindings{};tap('R');step();
    bind(A::Jump,'I');bind(A::Deploy,'O');bind(A::Fold,'U');
    tap(GLFW_KEY_SPACE);require(!c.traverse.flying(),"old jump key");
    peakTrip(c,true);step();
    tap('I');step(15);
    require(c.traverse.phase==Traverse::Air,"custom jump");
    tap('O');step(10);require(c.traverse.phase==Traverse::Glide,"custom open");
    tap('U');step();require(c.traverse.phase==Traverse::Air,"custom fold");
    tap('R');step();
    bind(A::LookRight,'N');bind(A::Closer,'L');bind(A::Farther,'Y');
    float yaw=c.yaw;press('N',GLFW_PRESS);step(15);press('N',GLFW_RELEASE);step();
    require(c.yaw>yaw+8,"digital camera key");
    float zoom=c.thirdPerson?c.followDistance:c.fov;
    press('L',GLFW_PRESS);step(20);press('L',GLFW_RELEASE);step();
    require((c.thirdPerson?c.followDistance:c.fov)<zoom-.1f,"remapped zoom");
    tap('Y');step(12);
    require((c.thirdPerson?c.followDistance:c.fov)>zoom-.72f,"quick zoom press lost");
    // Go from walking to a different set of physical keys at each
    // transition. A held land key cannot drive a custom water axis.
    a.keys=Bindings{};tap('R');step();
    bind(A::Grip,'I');bind(A::ClimbUp,'O');bind(A::ClimbAuto,'U');
    peakTrip(c,false);step();
    press('W',GLFW_PRESS);
    for(int i=0;i<64&&!c.traverse.nearby;++i)step();
    press('W',GLFW_RELEASE);step();
    tap('I');step(10);require(c.traverse.climbing(),"custom grip");
    float low=c.eye.y;
    press('O',GLFW_PRESS);step(18);press('O',GLFW_RELEASE);step();
    require(c.eye.y>low+.16f,"custom climb up");
    tap('U');require(c.traverse.autoUp,"custom climb assist");
    tap('I');require(c.traverse.phase==Traverse::Air,"custom grip release");
    a.keys=Bindings{};tap('R');step();
    riverTrip(c);step();
    bind(A::SwimUp,'U');bind(A::Stroke,'I');
    press('W',GLFW_PRESS);
    for(int i=0;i<300&&!c.traverse.wading();++i)step();
    press('W',GLFW_RELEASE);step();
    require(c.traverse.wading(),"missed wading transition");
    press('U',GLFW_PRESS);
    for(int i=0;i<240&&!c.traverse.swimming();++i)step();
    press('U',GLFW_RELEASE);step();
    tap('I');
    require(c.traverse.swimming()&&c.traverse.stroke>.75f,"custom swim axis or stroke");
    a.keys=Bindings{};tap('R');step();
    c.eye={4.12f,lane+eyeHeight,32};c.yaw=c.bodyYaw=-90;++c.relocation;
    bind(A::Interact,'I');bind(A::Dock,'O');bind(A::Paddle,'U');bind(A::Brake,'L');bind(A::Port,'N');
    tap('E');require(!c.boat.active(),"old pier key");
    tap('I');step(150);
    require(c.boat.state==Canoe::Paddling,"custom boarding");
    tap('I');require(c.boat.state==Canoe::Paddling,"dock inherited despite override");
    tap('O');require(c.boat.state==Canoe::Landing,"custom dock");
    step(230);require(!c.boat.active(),"custom disembark");
    tap('I');step(100);press('W',GLFW_PRESS);step(15);press('W',GLFW_RELEASE);step();
    require(c.boat.state==Canoe::Paddling&&std::abs(c.boat.speed)<.03f,"old paddle key fired");
    press('U',GLFW_PRESS);step(180);press('U',GLFW_RELEASE);step();
    require(c.boat.speed>1.8f,"custom paddle");
    press('L',GLFW_PRESS);step(33);press('L',GLFW_RELEASE);step();
    require(std::abs(c.boat.speed)<.16f,"custom brake");
    press('N',GLFW_PRESS);step(12);press('N',GLFW_RELEASE);step(12);
    require(c.boat.yaw<-9.f,"custom port turn");
    require(!glfwWindowShouldClose(win),"rebinding closed the game");
    std::cout<<"GLFW keyboard, pointer, wheel, triggers, analog axes, conflicts, focus and flight OK\n";
    shutdownUI();controls.detach(win);
}
}
int main(){
    try{
        layout();
        require(glfwInit(),"GLFW init");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        auto* win=glfwCreateWindow(1280,720,"Zhenhe - key bindings",nullptr,nullptr);
        require(win,"GL window");
        glfwMakeContextCurrent(win);
        require(gladLoadGL((GLADloadfunc)glfwGetProcAddress),"GLAD");
        input(win);
        glfwDestroyWindow(win);glfwTerminate();
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";glfwTerminate();return 1;
    }
}
