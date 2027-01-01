#pragma once
#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace zh {
// Actions are independent of GLFW. A saved keyboard layout also works on
// machines with no controller attached, or with another controller model.
enum class Action {
    Forward,Backward,Left,Right,Fast,Slow,Auto,Interact,Jump,Grip,WalkMode,Lead,Orbit,
    ClimbUp,ClimbDown,ClimbLeft,ClimbRight,ClimbAuto,Kick,
    SwimUp,SwimDown,SwimLeft,SwimRight,SwimAuto,Stroke,
    Paddle,Brake,Port,Starboard,Dock,Deploy,Fold,Dive,Flare,BankLeft,BankRight,
    View,LookUp,LookDown,LookLeft,LookRight,Closer,Farther,Center,Inspect,Flight,Rise,Lower,Tour,
    Pause,PauseAlt,Earlier,Later,Season,Weather,Photo,Anime,Ink,Oil,Debug,
    Menu,Back,Map,Hud,Home,NextView,Fullscreen,Shot,
    PrevPage,NextPage,MenuUp,MenuDown,MenuLeft,MenuRight,Confirm,First,Last,
    Bigger,Smaller,ResetSize,ClearPin,Count
};
constexpr int index(Action a){return int(a);}
constexpr int actionCount=index(Action::Count);
constexpr int keysPerAction=3,slotsPerAction=5;
using KeySlots=std::array<int,slotsPerAction>;
namespace key {
constexpr int follow=-1,none=0,mouse=400,wheelUp=408,wheelDown=409;
constexpr int pad=500,lt=515,rt=516,lsUp=517,lsDown=518,lsLeft=519,lsRight=520,
              rsUp=521,rsDown=522,rsLeft=523,rsRight=524,end=525;
constexpr bool controller(int k){return k>=pad&&k<end;}
constexpr bool wheel(int k){return k==wheelUp||k==wheelDown;}
constexpr bool stick(int k){return k>=lsUp&&k<end;}
const std::string& name(int k);
const std::string& token(int k);
int parse(const std::string&);
}
enum Context : unsigned {
    Foot=1,Cliff=2,Wet=4,Fall=8,Wing=16,Row=32,Fly=64,Portrait=128,Route=256,Panel=512
};
struct ActionSpec {
    const char* id;       // Stable INI field, independent of display text.
    const char* title;
    unsigned contexts;
    KeySlots defaults;
    Action parent=Action::Count;
    bool continuous=false;
};
const ActionSpec& spec(Action a);
struct BindingGroup {const char* title; Action first,last;};
inline constexpr BindingGroup bindingGroups[]={
    {"行走",Action::Forward,Action::Orbit},{"攀游",Action::ClimbUp,Action::Stroke},
    {"舟伞",Action::Paddle,Action::BankRight},{"视角",Action::View,Action::Tour},
    {"时令",Action::Pause,Action::Debug},{"系统",Action::Menu,Action::Shot},
    {"面板",Action::PrevPage,Action::ClearPin}
};
struct KeySlot {
    Action action=Action::Count;
    int column=0;
    bool valid()const{return index(action)>=0&&index(action)<actionCount&&column>=0&&column<slotsPerAction;}
    bool pad()const{return column>=keysPerAction;}
    bool operator==(KeySlot b)const{return action==b.action&&column==b.column;}
};
struct BindingChange;
struct Bindings {
    std::array<KeySlots,actionCount> values{};
    Bindings();
    int& raw(KeySlot s){return values[index(s.action)][s.column];}
    int raw(KeySlot s)const{return values[index(s.action)][s.column];}
    int get(Action a,int slot)const;
    int first(Action a,bool controller)const;
    const std::string& label(Action a,bool controller=false)const;
    std::string pair(Action a,Action b,bool controller=false)const;
    std::string directions(Action up,bool controller=false)const;
    bool defaultFor(bool pad)const;
    bool valid()const;
    BindingChange propose(KeySlot target,int newKey)const;
    void write(std::ostream&)const;
    bool readField(const std::string& id,const std::string& value);
};
struct BindingChange {
    Bindings next;
    KeySlot other{};
    int conflicts=0;
    bool exchange=false;
    const char* error=nullptr;
};
struct BindingEditor {
    enum Phase {Closed,Listen,Conflict,Restore};
    Phase phase=Closed;
    int group=0;
    bool pad=false,hasUndo=false,shield=false,dirty=false;
    KeySlot slot{};
    Bindings previous;
    BindingChange proposed;
    int heldSpecial=0;
    float heldTime=0,feedbackTime=0;
    // Button hit boxes belong to the capture layer, not the scrolling page.
    std::array<std::array<float,4>,3> buttons{};
    std::array<float,2> pointer{-1,-1};
    std::string feedback;
    bool active()const{return phase!=Closed;}
    void message(std::string text);
    void begin(KeySlot s);
    void cancel();
    void submit(Bindings&,int code);
    void commit(Bindings&);
    void undo(Bindings&);
};
} // namespace zh
