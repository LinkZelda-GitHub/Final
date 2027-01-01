// Controls page, custom layout. Use the same grid navigation and scroll
// handling as the rest of the journal. A capture is its own input context.
void bindingPage(Journal& j){
    auto& a=j.a;
    auto& edit=a.editor;
    auto& map=a.keys;
    j.beginRow(4,edit.pad?1:0);
    if(j.option("键盘与鼠标",0,4,!edit.pad,46))edit.pad=false;
    if(j.option("手柄",1,4,edit.pad,46))edit.pad=true;
    if(j.option("撤销上次",2,4,false,46)){
        if(edit.hasUndo)edit.undo(map);
        else edit.message("没有可撤销的改动");
    }
    if(j.option("全部复位",3,4,false,46)){
        edit.phase=BindingEditor::Restore;
        edit.proposed=BindingChange{};
        edit.buttons={};edit.feedbackTime=0;
    }
    constexpr int groups=int(std::size(bindingGroups));
    // The group strip stays above the scrolling list on wide displays.
    PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(3*j.u,9*j.u));
    j.beginRow(groups,edit.group);
    for(int i=0;i<groups;++i){
        auto name=bindingGroups[i].title;
        if(j.option(name,i,groups,i==edit.group,44,-1,false,(std::string("group.")+std::to_string(i)).c_str())){
            edit.group=i;
            edit.feedbackTime=0;
        }
    }
    PopStyleVar();
    const auto& group=bindingGroups[edit.group];
    if(edit.feedbackTime>0)j.note(edit.feedback.c_str(),brass);
    else if(edit.pad&&!a.travel.padEnabled)j.note("手柄控制已关闭，可在偏好设置中重新启用。",brass);
    else if(edit.pad&&!a.padConnected)j.note("等待连接手柄。连接后可按下按键、扳机或推动摇杆。");
    else if(group.first==Action::ClimbUp||group.first==Action::Paddle)
        j.note("带连线的键位沿用行走设置。单独修改只影响当前动作。",jade);
    else j.note("选中键位后按下新按键。金色圆点表示已改动。",muted);

    // Reserve enough space for a useful scroll area. On a very short
    // window the whole page scrolls instead, keeping row targets large.
    bool pin=GetWindowHeight()>414*j.u;
    float oldWidth=j.width;
    if(pin){
        PushID(100+edit.group*2+edit.pad);
        BeginChild("##keys",{j.width*j.u,GetContentRegionAvail().y-22*j.u},false,
                   ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_AlwaysVerticalScrollbar);
        if(j.nav.vertical<-1)SetScrollY(0);
        j.width-=GetStyle().ScrollbarSize/j.u+5;
    }
    int first=edit.pad?keysPerAction:0,cols=edit.pad?slotsPerAction-keysPerAction:keysPerAction;
    float indent=j.width*.337f,gap=8,cell=(j.width-indent+gap)/cols-gap;
    // Everything below the group strip belongs to the scrolling child,
    // including the key backgrounds when the rows move under the strip.
    auto dl=GetWindowDrawList();
    if(j.fromRow>j.row&&j.focus.row>j.row)j.focus.column=j.fromColumn;
    Box head=j.box(28);
    head.text("动作",12,14,17,muted);
    for(int i=0;i<cols;++i)
        head.text(i==0?"主键":i==1?"备选一":"备选二",indent+(cell+gap)*i+cell*.5f,14,17,muted,.5f);
    j.space(28);
    for(int k=index(group.first);k<=index(group.last);++k){
        Action action=Action(k);
        const auto& def=spec(action);
        j.beginRow(cols);
        Box row=j.box(45);
        if((k-index(group.first))%2==0)
            dl->AddRectFilled(row.p,row.end(),IM_COL32(83,149,138,20),4*j.u);
        row.text(def.title,12,23,20,j.selected&&j.nav.navigating?brass:ivory,0,nullptr,indent-18);
        auto origin=GetCursorScreenPos();
        for(int col=0;col<cols;++col){
            KeySlot slot{action,first+col};
            int code=map.get(action,slot.column);
            bool custom=map.raw(slot)!=def.defaults[slot.column];
            bool linked=map.raw(slot)==key::follow;
            Box b{row.at(indent+col*(cell+gap),0),cell,row.h,j.u};
            SetCursorScreenPos(b.p);
            PushID(k+400);PushID(slot.column);
            bool tap=InvisibleButton("##bind",{b.w*b.u,b.h*b.u});
            PopID();PopID();
            char id[64];std::snprintf(id,sizeof(id),"bind.%s.%d",def.id,slot.column);
            audit(a,id,b);
            bool hover=IsItemHovered();
            if(hover&&IsMouseClicked(ImGuiMouseButton_Left)){
                j.nav.navigating=false;j.focus.row=j.row;j.focus.column=col;
            }
            bool aim=j.nav.navigating&&j.selected&&j.focus.column==col;
            if(aim)j.track(b);
            bool hot=aim||hover;
            auto fill=hot?IM_COL32(59,106,95,255):code?IM_COL32(34,69,69,247):IM_COL32(13,39,42,168);
            dl->AddRectFilled(b.p,b.end(),fill,5*j.u);
            dl->AddRect(b.p,b.end(),hot?brass:lineInk,5*j.u);
            if(aim)focusCorners(b,brass);
            if(custom)dl->AddCircleFilled(b.at(12,12),3.1f*j.u,brass,12);
            else if(linked&&code){
                b.stroke(7,14,12,9,jade,1.4f);b.stroke(11,16,16,11,jade,1.4f);
            }
            b.text(code?key::name(code).c_str():"+",b.w*.5f,23,code?20:24,
                   custom?brass:code?ivory:muted,.5f,nullptr,b.w-31);
            if(tap||(aim&&j.nav.confirm))edit.begin(slot);
        }
        SetCursorScreenPos(origin);
        j.space(row.h);
    }
    if(pin){EndChild();PopID();j.width=oldWidth;}
}
void bindingOverlay(App& a,const MenuLayout& layout){
    auto& e=a.editor;
    float u=layout.unit;
    float width=std::min(layout.size.x/u-44,635.f),height=308;
    Box b{{layout.corner.x+(layout.size.x-width*u)*.5f,layout.corner.y+(layout.size.y-height*u)*.5f},width,height,u};
    SetNextWindowPos(b.p);
    SetNextWindowSize({width*u,height*u});
    PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    Begin("##keyCapture",nullptr,ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoInputs|
          ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    auto* dl=GetWindowDrawList();
    dl->PushClipRectFullScreen();
    dl->AddRectFilled({0,0},GetIO().DisplaySize,IM_COL32(2,12,15,190));
    dl->AddRectFilled(b.p,b.end(),IM_COL32(15,43,45,255),10*u);
    gradient(dl,b.at(3,3),b.w*.93f*u,78*u,IM_COL32(72,132,117,110));
    dl->AddRect(b.p,b.end(),brass,10*u,0,1.4f*u);
    dl->AddRect(b.at(6,6),b.at(width-6,height-6),lineInk,7*u);
    dl->PopClipRect();
    float center=width*.5f;
    auto line=[&](std::string text,float y,float size,ImU32 color=ivory){
        b.text(text.c_str(),center,y,size,color,.5f,nullptr,width-68);
    };
    auto button=[&](int i,float x,float w,const char* title,bool active=false){
        Box r{b.at(x,230),w,52,u};
        e.buttons[i]={r.p.x,r.p.y,r.end().x,r.end().y};
        bool hover=e.pointer[0]>=r.p.x&&e.pointer[0]<r.end().x&&e.pointer[1]>=r.p.y&&e.pointer[1]<r.end().y;
        dl->AddRectFilled(r.p,r.end(),active?brass:hover?IM_COL32(65,118,106,255):IM_COL32(36,69,71,255),5*u);
        dl->AddRect(r.p,r.end(),hover?ivory:lineInk,5*u);
        r.text(title,w*.5f,26,20,active?deep:ivory,.5f,nullptr,w-15);
    };
    bool listen=e.phase==BindingEditor::Listen;
    diamond(dl,b.at(40,38),6.2f*u,brass);
    b.text(e.phase==BindingEditor::Restore?"恢复键位":listen?"录入按键":"键位重复",56,38,22,brass);
    b.text(e.phase==BindingEditor::Restore?"键盘、鼠标与手柄":e.pad?"手柄":"键盘与鼠标",width-31,38,18,muted,1);
    b.stroke(30,66,width-30,66,lineInk);
    if(listen){
        auto& def=spec(e.slot.action);
        auto slot=e.slot.column-(e.pad?keysPerAction:0);
        line(std::string(def.title)+"    "+(slot==0?"主键":slot==1?"备选一":"备选二"),95,21,jade);
        int d=def.defaults[e.slot.column];
        std::string base=d==key::follow?"沿用 "+std::string(spec(def.parent).title):key::name(d);
        line("当前  "+key::name(a.keys.get(e.slot.action,e.slot.column))+"      默认  "+base,131,19,muted);
        line(e.feedbackTime>0?e.feedback:e.heldSpecial?"按住以绑定  "+key::name(e.heldSpecial):
             e.pad?"按下手柄按键或推动摇杆":"请按下新按键",166,25,e.feedbackTime>0?brass:ivory);
        if(e.heldSpecial)b.stroke(62,184,62+(width-124)*std::min(e.heldTime/.55f,1.f),184,jade,3);
        line(e.pad?"轻按 B 取消、X 清除、Y 复位。长按可绑定。":
                   "轻按 Esc 取消、退格清除、Del 复位。长按可绑定。",207,17,muted);
        float w=(width-80)/3;
        button(0,30,w,"清除此键");
        button(1,40+w,w,d==key::follow?"恢复沿用":"恢复此键");
        button(2,50+2*w,w,"取消");
    }else{
        bool reset=e.phase==BindingEditor::Restore;
        const auto& plan=e.proposed;
        if(reset){
            line("恢复所有默认键位？",111,28);
            line("保留步速、灵敏度和界面大小。",156,20,jade);
        }else{
            std::string before=key::name(a.keys.get(e.slot.action,e.slot.column));
            std::string next=key::name(plan.next.get(e.slot.action,e.slot.column));
            line(std::string(spec(e.slot.action).title)+"     "+before+"   >   "+next,99,22);
            std::string other,kept;
            int affected=0,empty=0;
            for(int i=0;i<actionCount;++i){
                Action act=Action(i);
                for(int col=0;col<slotsPerAction;++col){
                    KeySlot s{act,col};
                    if(plan.next.get(act,col)==a.keys.get(act,col)){
                        if(a.keys.raw(s)==key::follow&&plan.next.raw(s)!=key::follow)
                            kept=std::string(spec(act).title)+" 保留原键  "+key::name(a.keys.get(act,col));
                        continue;
                    }
                    if(a.keys.get(act,col)!=plan.next.get(e.slot.action,e.slot.column))continue;
                    if(affected<2){
                        if(affected)other+="、";
                        other+=spec(act).title;
                    }
                    ++affected;
                    if(!plan.next.first(act,e.pad))++empty;
                    break;
                }
            }
            if(affected>2)other+=" 等 "+std::to_string(affected)+" 项";
            line(other+(plan.exchange?" 将改用  "+before:" 将移除此键"),137,20,brass);
            if(empty)line(std::to_string(empty)+" 项动作将没有"+(e.pad?"手柄":"键鼠")+"按键",171,17,brass);
            else if(!kept.empty())line(kept,171,17,jade);
        }
        line(a.keys.label(Action::Confirm,e.pad)+" 确认     "+a.keys.label(Action::Back,e.pad)+" 取消",207,17,muted);
        float w=(width-76)*.5f;
        button(0,30,w,reset?"恢复默认":plan.exchange?"交换按键":"替换按键",true);
        button(2,width-30-w,w,"取消");
    }
    End();
    PopStyleVar(2);
}
