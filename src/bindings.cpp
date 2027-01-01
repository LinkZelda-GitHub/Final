#include "bindings.hpp"
#include <GLFW/glfw3.h>
#include <array>
#include <algorithm>
#include <ostream>
#include <sstream>
#include <utility>

namespace zh {
namespace {
using A=Action;
constexpr int mouseL=key::mouse,mouseR=key::mouse+1,mouseM=key::mouse+2;
constexpr int pad(int button){return key::pad+button;}
constexpr int pA=pad(GLFW_GAMEPAD_BUTTON_A),pB=pad(GLFW_GAMEPAD_BUTTON_B),
              pX=pad(GLFW_GAMEPAD_BUTTON_X),pY=pad(GLFW_GAMEPAD_BUTTON_Y);
constexpr int lb=pad(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER),rb=pad(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
constexpr int north=pad(GLFW_GAMEPAD_BUTTON_DPAD_UP),south=pad(GLFW_GAMEPAD_BUTTON_DPAD_DOWN),
              west=pad(GLFW_GAMEPAD_BUTTON_DPAD_LEFT),east=pad(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT);
// Exclusively active contexts allow E to mean interact, rise or next page
// without losing the benefits of conflict detection within any one context.
constexpr unsigned world=Panel-1,always=world|Panel,land=Foot|Wet|Cliff|Fall|Wing;
constexpr KeySlots keys(int key1,int pad1=0,int key2=0,int pad2=0,int key3=0){
    return {key1,key2,key3,pad1,pad2};
}
constexpr KeySlots link{-1,-1,-1,-1,-1};
constexpr auto none=A::Count;
constexpr ActionSpec table[]={
    {"forward","向前",Foot|Fall|Fly|Portrait|Route,keys('W',key::lsUp),none,true},
    {"backward","后退",Foot|Fall|Fly|Portrait|Route,keys('S',key::lsDown),none,true},
    {"left","向左",Foot|Fall|Fly|Portrait|Route,keys('A',key::lsLeft),none,true},
    {"right","向右",Foot|Fall|Fly|Portrait|Route,keys('D',key::lsRight),none,true},
    {"fast","加速",world,keys(GLFW_KEY_LEFT_SHIFT,key::rt,GLFW_KEY_RIGHT_SHIFT),none,true},
    {"slow","慢行",world,keys(GLFW_KEY_LEFT_CONTROL,key::lt,GLFW_KEY_RIGHT_CONTROL),none,true},
    {"auto","持续前行",Foot,keys('X',pX)},
    {"interact","互动 / 登船",Foot,keys('E',pA)},
    {"jump","跳跃",Foot,keys(GLFW_KEY_SPACE,pA)},
    {"grip","抓住 / 松手",land,keys('Z',pad(GLFW_GAMEPAD_BUTTON_LEFT_THUMB))},
    {"walkMode","切换点地行走",land,keys('Q')},
    {"lead","按住前行 / 点地",land,keys(mouseL),none,true},
    {"orbit","拖动环视 / 停步",world,keys(mouseR),none,true},

    {"climbUp","向上攀爬",Cliff,link,A::Forward,true},
    {"climbDown","向下攀爬",Cliff,link,A::Backward,true},
    {"climbLeft","向左横移",Cliff,link,A::Left,true},
    {"climbRight","向右横移",Cliff,link,A::Right,true},
    {"climbAuto","自动上攀",Cliff,link,A::Auto},
    {"kick","蹬墙跳离",Cliff,link,A::Jump},
    {"swimUp","水中前进",Wet,link,A::Forward,true},
    {"swimDown","水中后退",Wet,link,A::Backward,true},
    {"swimLeft","水中向左",Wet,link,A::Left,true},
    {"swimRight","水中向右",Wet,link,A::Right,true},
    {"swimAuto","持续游动",Wet,link,A::Auto},
    {"stroke","划水 / 浅水跳跃",Wet,link,A::Jump},

    {"paddle","向前划桨",Row,link,A::Forward,true},
    {"brake","制动 / 倒划",Row,link,A::Backward,true},
    {"port","船头向左",Row,link,A::Left,true},
    {"starboard","船头向右",Row,link,A::Right,true},
    {"dock","靠岸起身",Row,link,A::Interact},
    {"deploy","空中开伞",Fall,link,A::Jump},
    {"fold","收伞",Wing,link,A::Jump},
    {"dive","俯冲",Wing,link,A::Forward,true},
    {"flare","抬头减速",Wing,link,A::Backward,true},
    {"bankLeft","滑翔左转",Wing,link,A::Left,true},
    {"bankRight","滑翔右转",Wing,link,A::Right,true},

    {"view","切换人称",world,keys('P',pY)},
    {"lookUp","向上看",world,keys(GLFW_KEY_UP,key::rsUp),none,true},
    {"lookDown","向下看",world,keys(GLFW_KEY_DOWN,key::rsDown),none,true},
    {"lookLeft","向左看",world,keys(GLFW_KEY_LEFT,key::rsLeft),none,true},
    {"lookRight","向右看",world,keys(GLFW_KEY_RIGHT,key::rsRight),none,true},
    {"closer","拉近镜头",world,keys(key::wheelUp,rb)},
    {"farther","拉远镜头",world,keys(key::wheelDown,lb)},
    {"center","距离复位",world,keys(mouseM,pad(GLFW_GAMEPAD_BUTTON_RIGHT_THUMB))},
    {"inspect","查看猎装",land|Portrait,keys('J',south)},
    {"flight","飞行 / 落地",world,keys('F',north)},
    {"rise","自由飞行上升",Fly|Route,keys('E',pA),none,true},
    {"lower","自由飞行下降",Fly|Route,keys('Q',pB),none,true},
    {"tour","自动游览",world,keys('C')},

    {"pause","暂停时间",world,keys('K')},
    {"pauseAlt","行舟 / 飞行时暂停",Row|Fly|Portrait|Route,keys(GLFW_KEY_SPACE)},
    {"earlier","时间倒退",world,keys(GLFW_KEY_LEFT_BRACKET),none,true},
    {"later","时间推进",world,keys(GLFW_KEY_RIGHT_BRACKET),none,true},
    {"season","切换季节",world,keys('T',west)},
    {"weather","切换天气",world,keys('B',east)},
    {"photo","写实",world,keys('1')},
    {"anime","动漫",world,keys('2')},
    {"ink","水墨",world,keys('3')},
    {"oil","油画",world,keys('4')},
    {"debug","管线缓冲区",world,keys('G')},

    {"menu","打开 / 收起面板",always,keys(GLFW_KEY_TAB,pad(GLFW_GAMEPAD_BUTTON_START))},
    {"back","返回 / 停止 / 退出",always,keys(GLFW_KEY_ESCAPE,pB)},
    {"map","随身地图",always,keys('M',pad(GLFW_GAMEPAD_BUTTON_BACK))},
    {"hud","隐藏界面",world,keys('H')},
    {"home","回到长街",world,keys('R')},
    {"nextView","下一景",world,keys('V')},
    {"fullscreen","全屏显示",always,keys(GLFW_KEY_F11)},
    {"shot","保存画面",always,keys(GLFW_KEY_F12)},

    {"prevPage","上一页",Panel,keys('Q',lb)},
    {"nextPage","下一页",Panel,keys('E',rb)},
    {"menuUp","向上选择",Panel,keys(GLFW_KEY_UP,north,0,key::lsUp)},
    {"menuDown","向下选择",Panel,keys(GLFW_KEY_DOWN,south,0,key::lsDown)},
    {"menuLeft","向左调整",Panel,keys(GLFW_KEY_LEFT,west,0,key::lsLeft)},
    {"menuRight","向右调整",Panel,keys(GLFW_KEY_RIGHT,east,0,key::lsRight)},
    {"confirm","确认",Panel,keys(GLFW_KEY_ENTER,pA,GLFW_KEY_SPACE,0,GLFW_KEY_KP_ENTER)},
    {"first","首行",Panel,keys(GLFW_KEY_HOME)},
    {"last","末行",Panel,keys(GLFW_KEY_END)},
    {"bigger","放大界面",Panel,keys(GLFW_KEY_EQUAL,0,GLFW_KEY_KP_ADD)},
    {"smaller","缩小界面",Panel,keys(GLFW_KEY_MINUS,0,GLFW_KEY_KP_SUBTRACT)},
    {"resetSize","大小复位",Panel,keys('0')},
    {"clearPin","清除地图标记",Panel,keys(mouseR)}
};
static_assert(int(std::size(table))==actionCount);

struct Names {
    std::array<std::string,key::end> text{},id{};
    void add(int k,const std::string& code,const std::string& name=""){
        text[k]=name.empty()?code:name;id[k]=code;
    }
    Names(){
        add(0,"-","未绑定");
        for(int k='A';k<='Z';++k)add(k,std::string(1,char(k)));
        for(int k='0';k<='9';++k)add(k,std::string(1,char(k)));
        for(int k=0;k<25;++k)add(GLFW_KEY_F1+k,"F"+std::to_string(k+1));
        for(int k=0;k<=9;++k)add(GLFW_KEY_KP_0+k,"Num"+std::to_string(k));
        add(GLFW_KEY_SPACE,"Space","空格");add(GLFW_KEY_ESCAPE,"Esc");add(GLFW_KEY_TAB,"Tab");
        add(GLFW_KEY_ENTER,"Enter");add(GLFW_KEY_BACKSPACE,"Backspace","退格");
        add(GLFW_KEY_INSERT,"Ins");add(GLFW_KEY_DELETE,"Del");
        add(GLFW_KEY_RIGHT,"Right","右");add(GLFW_KEY_LEFT,"Left","左");
        add(GLFW_KEY_DOWN,"Down","下");add(GLFW_KEY_UP,"Up","上");
        add(GLFW_KEY_PAGE_UP,"PgUp");add(GLFW_KEY_PAGE_DOWN,"PgDn");
        add(GLFW_KEY_HOME,"Home");add(GLFW_KEY_END,"End");
        add(GLFW_KEY_CAPS_LOCK,"Caps");add(GLFW_KEY_SCROLL_LOCK,"Scroll");
        add(GLFW_KEY_NUM_LOCK,"NumLock");add(GLFW_KEY_PRINT_SCREEN,"PrtSc");add(GLFW_KEY_PAUSE,"Pause");
        add(GLFW_KEY_LEFT_SHIFT,"LShift","Shift");add(GLFW_KEY_RIGHT_SHIFT,"RShift","右 Shift");
        add(GLFW_KEY_LEFT_CONTROL,"LCtrl","Ctrl");add(GLFW_KEY_RIGHT_CONTROL,"RCtrl","右 Ctrl");
        add(GLFW_KEY_LEFT_ALT,"LAlt","Alt");add(GLFW_KEY_RIGHT_ALT,"RAlt","右 Alt");
        add(GLFW_KEY_LEFT_SUPER,"LSuper","Win");add(GLFW_KEY_RIGHT_SUPER,"RSuper","右 Win");
        add(GLFW_KEY_MENU,"Menu");
        add(GLFW_KEY_APOSTROPHE,"Quote","'");add(GLFW_KEY_COMMA,"Comma",",");add(GLFW_KEY_MINUS,"Minus","-");
        add(GLFW_KEY_PERIOD,"Period",".");add(GLFW_KEY_SLASH,"Slash","/");add(GLFW_KEY_SEMICOLON,"Semicolon",";");
        add(GLFW_KEY_EQUAL,"Equal","=");add(GLFW_KEY_LEFT_BRACKET,"BracketLeft","[");
        add(GLFW_KEY_RIGHT_BRACKET,"BracketRight","]");add(GLFW_KEY_BACKSLASH,"Backslash","\\");
        add(GLFW_KEY_GRAVE_ACCENT,"Grave","\x60");add(GLFW_KEY_WORLD_1,"World1");add(GLFW_KEY_WORLD_2,"World2");
        const char* keypad[]={"Num.","Num/","Num*","Num-","Num+","NumEnter","Num="};
        for(int i=0;i<7;++i)add(GLFW_KEY_KP_DECIMAL+i,keypad[i]);
        const char* mouse[]={"左键","右键","中键","侧键 4","侧键 5","鼠标 6","鼠标 7","鼠标 8"};
        for(int i=0;i<8;++i)add(key::mouse+i,"Mouse"+std::to_string(i+1),mouse[i]);
        add(key::wheelUp,"WheelUp","滚轮上");add(key::wheelDown,"WheelDown","滚轮下");
        const char* buttons[]={"A","B","X","Y","LB","RB","Back","Start","Guide","L3","R3",
            "十字上","十字右","十字下","十字左","LT","RT","左杆上","左杆下","左杆左","左杆右",
            "右杆上","右杆下","右杆左","右杆右"};
        const char* codes[]={"A","B","X","Y","LB","RB","Back","Start","Guide","L3","R3",
            "Up","Right","Down","Left","LT","RT","LsUp","LsDown","LsLeft","LsRight",
            "RsUp","RsDown","RsLeft","RsRight"};
        static_assert(std::size(buttons)==key::end-key::pad&&std::size(codes)==std::size(buttons));
        for(int i=0;i<key::end-key::pad;i++)add(key::pad+i,std::string("Pad")+codes[i],buttons[i]);
    }
};
const Names& names(){static const Names db;return db;}

bool overlaps(A a,A b,int code){
    if(!code||!(spec(a).contexts&spec(b).contexts))return false;
    if(a==b)return true;
    if(key::controller(code)){
        // On the original pad layout A prioritizes a nearby door or pier.
        // B descends only in free flight. Both pairs may also be separated.
        if((a==A::Jump&&b==A::Interact)||(a==A::Interact&&b==A::Jump))return false;
        if((a==A::Back&&b==A::Lower)||(a==A::Lower&&b==A::Back))return false;
    }
    return true;
}
const char* compatible(KeySlot slot,int code){
    auto& s=spec(slot.action);
    if(code==key::follow&&s.parent!=none)return nullptr;
    if(code==0)return nullptr;
    if(code<0||code>=key::end||key::token(code).empty())return "无法识别该按键";
    if(key::controller(code)!=slot.pad())return slot.pad()?"请按手柄按键或推动摇杆":"请按键盘或鼠标按键";
    if(s.continuous&&key::wheel(code))return "此动作需要按住，请换用按键";
    if((s.contexts&Panel)&&(code==mouseL||key::wheel(code)))
        return "面板内左键和滚轮用于点击与滚动";
    return nullptr;
}
// Include inherited slots in the collision check. In the editor we also
// need to look ahead to actions later in the table (e.g. pause on a boat).
bool duplicate(const Bindings& b,KeySlot s,int code,bool earlierOnly){
    for(int i=0;i<(earlierOnly?index(s.action)+1:actionCount);++i){
        if(!overlaps(A(i),s.action,code))continue;
        int end=earlierOnly&&A(i)==s.action?s.column:slotsPerAction;
        for(int j=0;j<end;++j)
            if(!(s==KeySlot{A(i),j})&&b.get(A(i),j)==code)return true;
    }
    return false;
}
const char* validate(const Bindings& bindings){
    // Every layout must leave a keyboard route back to this page. The
    // pointer remains usable even without a connected gamepad.
    if(!bindings.first(A::Menu,false))return "请保留一个键鼠按键打开面板";
    for(int i=0;i<actionCount;++i)for(int j=0;j<slotsPerAction;++j){
        KeySlot s{A(i),j};
        if(auto issue=compatible(s,bindings.raw(s)))return issue;
        int k=bindings.get(s.action,j);
        if(k&&duplicate(bindings,s,k,true))return "按键重复，请先调整已有键位";
    }
    return nullptr;
}
}
const ActionSpec& spec(Action a){return table[index(a)];}
const std::string& key::name(int k){return names().text[k>0&&k<end?k:0];}
const std::string& key::token(int k){
    static const std::string linked="*",unknown;
    if(k==follow)return linked;
    return k>=0&&k<end?names().id[k]:unknown;
}
int key::parse(const std::string& code){
    if(code=="*")return follow;
    if(!code.empty())for(int k=0;k<end;++k)if(code==names().id[k])return k;
    return -2;
}
Bindings::Bindings(){for(int i=0;i<actionCount;++i)values[i]=table[i].defaults;}
int Bindings::get(Action a,int slot)const{
    int k=values[index(a)][slot];
    if(k==key::follow){
        auto base=spec(a).parent;
        return base==none?key::none:values[index(base)][slot];
    }
    return k;
}
int Bindings::first(Action a,bool pad)const{
    for(int j=pad?keysPerAction:0;j<(pad?slotsPerAction:keysPerAction);++j)
        if(int k=get(a,j))return k;
    return 0;
}
const std::string& Bindings::label(Action a,bool pad)const{return key::name(first(a,pad));}
std::string Bindings::pair(Action a,Action b,bool pad)const{
    return label(a,pad)+" / "+label(b,pad);
}
std::string Bindings::directions(Action up,bool pad)const{
    auto k=[&](int d){return first(A(index(up)+d),pad);};
    if((k(0)==key::lsUp||k(0)==key::rsUp)&&k(1)==k(0)+1&&k(2)==k(0)+2&&k(3)==k(0)+3)
        return k(0)==key::lsUp?"左摇杆":"右摇杆";
    if((k(0)==north&&k(1)==south&&k(2)==west&&k(3)==east)||
       (k(0)==GLFW_KEY_UP&&k(1)==GLFW_KEY_DOWN&&k(2)==GLFW_KEY_LEFT&&k(3)==GLFW_KEY_RIGHT))return "方向键";
    bool spaces=pad;
    for(int d=0;d<4;++d)spaces|=key::name(k(d)).size()!=1;
    std::string text;
    for(int i:{0,2,1,3}){
        if(spaces&&!text.empty())text+=' ';
        text+=key::name(k(i));
    }
    return text;
}
bool Bindings::defaultFor(bool pad)const{
    for(int i=0;i<actionCount;i++)for(int j=pad?keysPerAction:0;j<(pad?slotsPerAction:keysPerAction);j++)
        if(values[i][j]!=table[i].defaults[j])return false;
    return true;
}
bool Bindings::valid()const{return !validate(*this);}
BindingChange Bindings::propose(KeySlot target,int newKey)const{
    BindingChange change;
    change.next=*this;
    if(!target.valid()){change.error="无法识别该动作";return change;}
    if((change.error=compatible(target,newKey)))return change;
    auto& after=change.next;
    int old=get(target.action,target.column);
    after.raw(target)=newKey;
    int code=after.get(target.action,target.column);
    if(!code||old==code){change.error=validate(after);return change;}
    // Simulate first. Editing a general direction may affect climbing,
    // rowing and gliding. A local override must never replace its parent.
    auto resolve=[&](int replacement,bool keepLocal=false){
        after=*this;
        after.raw(target)=newKey;
        change.conflicts=0;change.other={};
        for(int i=0;i<actionCount;++i){
            A a=A(i);
            if(a!=target.action&&!(spec(a).parent==target.action&&raw({a,target.column})==key::follow))continue;
            if(keepLocal&&a!=target.action){
                // In the reverse exchange (interact -> Space), docking
                // is a child of the edited action, not its counterpart.
                KeySlot child{a,target.column};
                if(duplicate(after,child,code,false)&&!duplicate(after,child,old,false)){
                    after.raw(child)=old;
                    continue;
                }
            }
            for(int j=0;j<actionCount;++j){
                if(!overlaps(a,A(j),code))continue;
                for(int col=0;col<slotsPerAction;++col){
                    KeySlot s{A(j),col};
                    if((a==s.action&&target.column==col)||after.get(s.action,col)!=code)continue;
                    if(!change.conflicts)change.other=s;
                    ++change.conflicts;
                    after.raw(s)=replacement;
                }
            }
        }
        // Swapping two general actions must not clear a linked action in
        // another mode. Jump E / interact Space can keep E for docking,
        // where Space already means pause. Keep the old local binding
        // only when it remains available after the swap.
        if(replacement&&change.conflicts){
            for(int i=0;i<actionCount;++i){
                A a=A(i);
                if(spec(a).parent==none||spec(a).parent==target.action)continue;
                for(int col=0;col<slotsPerAction;++col){
                    KeySlot s{a,col};
                    if(after.raw(s)!=key::follow||get(a,col)!=code||after.get(a,col)!=replacement)continue;
                    if(duplicate(after,s,replacement,false)&&!duplicate(after,s,code,false))
                        after.raw(s)=code;
                }
            }
        }
        return validate(after);
    };
    change.error=resolve(old);
    if(change.error&&old&&change.conflicts)change.error=resolve(old,true);
    if(change.error&&old&&change.conflicts)change.error=resolve(0);
    else if(old&&change.conflicts)change.exchange=true;
    return change;
}
void Bindings::write(std::ostream& out)const{
    for(int i=0;i<actionCount;i++)if(values[i]!=table[i].defaults){
        out<<"bind."<<table[i].id<<'=';
        for(int j=0;j<slotsPerAction;++j)out<<(j?",":"")<<key::token(values[i][j]);
        out<<'\n';
    }
}
bool Bindings::readField(const std::string& id,const std::string& value){
    for(int i=0;i<actionCount;++i)if(id==table[i].id){
        KeySlots keys{};
        std::istringstream fields(value);
        std::string field;
        for(int j=0;j<slotsPerAction;++j){
            if(!std::getline(fields,field,','))return false;
            keys[j]=key::parse(field);
            if(compatible({A(i),j},keys[j]))return false;
        }
        if(!fields.eof())return false;
        values[i]=keys;
        return true;
    }
    return false;
}

void BindingEditor::message(std::string text){feedback=std::move(text);feedbackTime=3.5f;}
void BindingEditor::begin(KeySlot s){
    slot=s;pad=s.pad();phase=Listen;buttons={};heldSpecial=0;heldTime=0;
    feedbackTime=0;
}
void BindingEditor::cancel(){
    phase=Closed;heldSpecial=0;heldTime=0;buttons={};shield=true;
    feedbackTime=0;
}
void BindingEditor::submit(Bindings& b,int code){
    proposed=b.propose(slot,code);
    heldSpecial=0;heldTime=0;
    if(proposed.error){message(proposed.error);return;}
    if(proposed.next.values==b.values){cancel();return;}
    if(proposed.conflicts){phase=Conflict;buttons={};feedbackTime=0;return;}
    commit(b);
}
void BindingEditor::commit(Bindings& b){
    if(!active()||proposed.error)return;
    previous=b;hasUndo=true;dirty=true;
    bool reset=phase==Restore;
    b=proposed.next;
    cancel();
    if(reset)message("已恢复全部默认键位");
    else message(std::string(spec(slot.action).title)+"    "+key::name(b.get(slot.action,slot.column))+
                 (proposed.exchange?"    已交换按键":"    已更新"));
}
void BindingEditor::undo(Bindings& b){
    if(!hasUndo)return;
    b=previous;hasUndo=false;dirty=true;
    message("已撤销上次改动");
}
} // namespace zh
