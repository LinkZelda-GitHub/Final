// The artwork and layout share logical coordinates. Every clickable
// rectangle is submitted to ImGui at the same scale as its visible border.
using art::Motif;
constexpr ImU32 brass=IM_COL32(238,199,136,255),ivory=IM_COL32(255,244,213,255);
constexpr ImU32 jade=IM_COL32(139,228,204,255),muted=IM_COL32(179,205,201,255);
constexpr ImU32 lineInk=IM_COL32(180,208,185,58), deep=IM_COL32(13,36,37,255);
struct Box {
    ImVec2 p;
    float w,h,u;
    ImVec2 at(float x,float y) const {return {p.x+x*u,p.y+y*u};}
    ImVec2 end() const {return at(w,h);}
    ImVec2 mid() const {return at(w*.5f,h*.5f);}
    void text(const char* value,float x,float y,float size,ImU32 col,
              float anchor=0.f,ImFont* font=nullptr,float limit=0.f) const{
        if(!value||!*value)return;
        if(!font)font=normal;
        float px=std::round(size*u);
        float width=font->CalcTextSizeA(px,99999,0,value).x;
        if(limit>0&&width>limit*u){
            px*=limit*u/width;
            width=font->CalcTextSizeA(px,99999,0,value).x;
        }
        auto pos=at(x,y);
        label(GetWindowDrawList(),font,px,{std::round(pos.x-anchor*width),std::round(pos.y-px*.54f)},col,value,false);
    }
    void stroke(float x,float y,float ex,float ey,ImU32 col,float thick=1.f) const{
        GetWindowDrawList()->AddLine(at(x,y),at(ex,ey),col,std::max(1.f,u*thick));
    }
};
void audit(App& a,const char* key,Box b){
    if(a.panel.inspect&&key)a.panel.inspect(key,{b.p.x,b.p.y},{b.w*b.u,b.h*b.u});
}
void focusCorners(const Box& b,ImU32 tint){
    float d=10;
    for(float x:{1.5f,b.w-1.5f})for(float y:{1.5f,b.h-1.5f}){
        b.stroke(x,y,x+(x<2?d:-d),y,tint,2.2f);
        b.stroke(x,y,x,y+(y<2?d:-d),tint,2.2f);
    }
}
struct Journal {
    App& a;
    MenuState& nav;
    MenuState::Cursor& focus;
    float u,width;
    int row=-1,fromRow=-1,fromColumn=0;
    ImDrawList* dl;
    bool selected=false;
    Journal(App& app,float scale):a(app),nav(a.panel),focus(nav.cursors[a.page]),u(scale),
        width((GetWindowWidth()-GetStyle().ScrollbarSize)/u-10),dl(GetWindowDrawList()){
        // Keep the track and tabs aligned when a page gains or loses a scrollbar.
        if(focus.scale!=u||focus.height!=GetWindowHeight()){
            if(focus.scale>0&&!nav.navigating)SetScrollY(GetScrollY()*u/focus.scale);
            nav.ensureVisible=true;
            focus.scale=u;focus.height=GetWindowHeight();
        }
        if(nav.vertical){
            int last=std::max(0,focus.count-1);
            int next=std::clamp(focus.row+nav.vertical,0,last);
            if(next!=focus.row){
                fromRow=focus.row;fromColumn=focus.column;
                focus.row=next;focus.column=-1;
            }
        }
    }
    void finish(){
        focus.count=row+1;
        focus.row=std::clamp(focus.row,0,std::max(0,row));
        nav.clear();nav.ensureVisible=false;
    }
    Box box(float h){return {GetCursorScreenPos(),width,h,u};}
    void space(float height){Dummy({1,height*u});}
    void section(const char* title,const char* tag=nullptr){
        Box b=box(35);
        float y=b.h*.57f;
        diamond(dl,b.at(7,y),5.7f*u,brass);
        diamond(dl,b.at(7,y),2.7f*u,deep);
        b.text(title,24,y,20,brass);
        float x=normal->CalcTextSizeA(20*u,2000,0,title).x/u+40;
        float w=tag?normal->CalcTextSizeA(17*u,4000,0,tag).x/u+19:0;
        if(width-w>x)b.stroke(x,y,width-w,y,IM_COL32(224,202,150,87));
        if(tag)b.text(tag,width-1,y,17,muted,1,nullptr,width-x);
        space(b.h);
    }
    void note(const char* body,ImU32 tint=muted,float size=18.f){
        Box b=box(size+8);
        b.text(body,3,b.h*.5f,size,tint,0,nullptr,width-6);
        space(b.h);
    }
    void pairText(const char* a,const char* b){
        Box r=box(33);
        r.text(a,3,r.h*.5f,18,muted,0,nullptr,width*.48f);
        r.text(b,width-3,r.h*.5f,18,muted,1,nullptr,width*.48f);
        space(r.h);
    }
    void beginRow(int columns=1,int start=0){
        ++row;selected=focus.row==row;
        if(!selected)return;
        if(focus.column<0)focus.column=std::max(0,start);
        focus.column=std::clamp(focus.column+nav.horizontal,0,columns-1);
    }
    void track(Box b){
        audit(a,"##focus",b);
        if(!nav.ensureVisible)return;
        float top=GetWindowPos().y,bot=top+GetWindowHeight();
        float margin=std::min(36.f*u,std::max(0.f,(bot-top-b.h*u)*.33f));
        if(b.p.y<top+3*u)SetScrollY(GetScrollY()+b.p.y-top-margin);
        else if(b.end().y>bot-3*u)SetScrollY(GetScrollY()+b.end().y-bot+margin);
    }
    struct Cell {
        Box b;
        bool hovered,active,aim,click;
    };
    Cell item(const char* name,int column,int count,float h){
        if(column)SameLine();
        float gap=GetStyle().ItemSpacing.x/u;
        Box b{GetCursorScreenPos(),(width-gap*(count-1))/count,h,u};
        PushID(row);PushID(column);
        bool tap=InvisibleButton("##item",{b.w*u,b.h*u});
        PopID();PopID();
        audit(a,name,b);
        bool hover=IsItemHovered(),active=IsItemActive();
        if(hover&&IsMouseClicked(ImGuiMouseButton_Left)){
            nav.navigating=false;focus.row=row;focus.column=column;
        }
        bool aim=nav.navigating&&selected&&focus.column==column;
        if(aim)track(b);
        return {b,hover,active,aim,tap||(aim&&nav.confirm)};
    }
    void ground(const Cell& cell,bool on=false,bool flat=false){
        auto& b=cell.b;
        bool light=(cell.hovered&&!nav.navigating)||cell.aim;
        ImU32 color=on?IM_COL32(222,189,135,255):flat?IM_COL32(47,78,76,108):IM_COL32(44,73,75,227);
        if(light)color=on?IM_COL32(248,215,161,255):IM_COL32(58,99,96,255);
        if(cell.active)color=on?IM_COL32(204,165,110,255):IM_COL32(40,87,83,255);
        dl->AddRectFilled(b.p,b.end(),color,5*u);
        ImU32 rim=on?IM_COL32(255,229,169,220):light?IM_COL32(242,220,166,211):lineInk;
        dl->AddRect(b.p,b.end(),rim,5*u,0,std::max(1.f,u));
        if(cell.aim)focusCorners(b,on?deep:ivory);
    }
    bool option(const char* name,int i,int count,bool on,float h=49,int motif=-1,bool stack=false,
                const char* key=nullptr,bool checked=false){
        auto cell=item(key?key:name,i,count,h);
        auto& b=cell.b;
        ground(cell,on);
        ImU32 fg=on?deep:ivory;
        float size=21,mid=h*.5f;
        float x=b.w*.5f,y=mid,maxWidth=b.w-14;
        if(motif>=0){
            float iconSize=stack?32.f:26.f;
            float delta=stack?0.f:std::min((b.w-44)/2.f,normal->CalcTextSizeA(size*u,2400,0,name).x/(2*u)+6);
            art::icon(dl,Motif(motif),b.at(x-delta,stack?mid-13:mid),iconSize*u,on?deep:jade);
            if(stack)y=mid+20;
            else{x+=18;maxWidth-=37;}
        }
        b.text(name,x,y,size,fg,.5f,nullptr,maxWidth);
        if(checked){
            auto col=on?deep:jade;
            b.stroke(11,mid,15,mid+4,col,2);
            b.stroke(15,mid+4,23,mid-5,col,2);
        }
        return cell.click;
    }
    template<size_t N>
    int choices(const char* const (&names)[N],int active,int cols=int(N),float h=50,
                int firstMotif=-1,bool stack=false){
        int choice=-1;
        for(int i=0;i<int(N);++i){
            int col=i%cols,count=std::min(cols,int(N)-i+col);
            if(!col)beginRow(count,active>=i&&active<i+count?active-i:0);
            if(option(names[i],col,count,i==active,h,firstMotif<0?-1:firstMotif+i,stack))choice=i;
        }
        return choice;
    }
    bool action(const char* name,bool on=false,float h=49){
        beginRow();return option(name,0,1,on,h);
    }
    void toggleAt(const char* name,bool& value,int i,int count){
        auto cell=item(name,i,count,49);
        if(cell.click)value=!value;
        auto& b=cell.b;
        ground(cell,false,true);
        b.text(name,18,24.5f,20,ivory,0,nullptr,b.w-102);
        ImVec2 p=b.at(b.w-66,12.5f),q=b.at(b.w-16,36.5f);
        dl->AddRectFilled(p,q,value?IM_COL32(72,155,129,255):IM_COL32(16,39,43,240),13*u);
        dl->AddRect(p,q,value?jade:IM_COL32(144,170,167,210),13*u,0,1.15f*u);
        dl->AddCircleFilled(b.at(b.w-(value?28:54),24.5f),8.5f*u,value?ivory:muted,24);
        if(value){
            b.stroke(b.w-58,24,b.w-54,28,ivory,1.7f);
            b.stroke(b.w-54,28,b.w-47,20,ivory,1.7f);
        }
    }
    void toggle(const char* name,bool& value){beginRow();toggleAt(name,value,0,1);}
    void toggles(const char* a,bool& x,const char* b,bool& y){
        beginRow(2);toggleAt(a,x,0,2);toggleAt(b,y,1,2);
    }
    bool slider(const char* title,float& v,float lo,float hi,float step,const char* fmt="%.2f"){
        beginRow();
        auto cell=item(title,0,1,49);
        auto& b=cell.b;
        ground(cell,false,true);
        const float y=b.h*.5f,left=192,right=width-169;
        const float from=left+30,to=right-30;
        float mx=(GetIO().MousePos.x-b.p.x)/u;
        float start=(GetIO().MouseClickedPos[0].x-b.p.x)/u;
        float old=v;
        int key=cell.aim?nav.horizontal:0;
        if(cell.active){
            if(start>=from-9&&start<=to+9)
                v=lo+std::round(glm::clamp((mx-from)/(to-from),0.f,1.f)*(hi-lo)/step)*step;
            else if(IsMouseClicked(ImGuiMouseButton_Left,true)){
                if(start>=left-22&&start<from)key=-1;
                if(start>to&&start<=right+22)key=1;
            }
        }
        v=std::clamp(v+step*key,lo,hi);
        b.text(title,18,y,20,ivory,0,nullptr,left-47);
        char txt[80];std::snprintf(txt,sizeof(txt),fmt,v);
        b.text(txt,width-17,y,20,cell.active?ivory:jade,1,nullptr,width-right-44);
        for(int sign:{-1,1}){
            float x=sign<0?left:right;
            bool hot=cell.hovered&&std::abs(x-mx)<21;
            ImU32 paint=hot?ivory:muted;
            if(hot)dl->AddCircleFilled(b.at(x,y),16*u,IM_COL32(130,192,179,49),20);
            b.stroke(x-6,y,x+6,y,paint,2.f);
            if(sign>0)b.stroke(x,y-6,x,y+6,paint,2.f);
        }
        float x=from+(to-from)*(v-lo)/(hi-lo);
        b.stroke(from,y,to,y,IM_COL32(107,145,142,199),3.4f);
        b.stroke(from,y,x,y,jade,3.6f);
        diamond(dl,b.at(x,y),10.6f*u,deep);
        diamond(dl,b.at(x,y),8.7f*u,cell.active||cell.aim?ivory:jade);
        return old!=v;
    }
    void timeBand(Clock& c){
        beginRow();
        auto cell=item("时刻",0,1,43);
        auto& b=cell.b;
        float end=width-12;
        if(cell.active)c.hour=glm::clamp(((GetIO().MousePos.x-b.p.x)/u-12)/(end-12)*24,0.f,23.999f);
        if(cell.aim){
            if(nav.horizontal)c.hour=std::fmod(c.hour+24.f+nav.horizontal/12.f,24.f);
            if(nav.confirm)c.running=!c.running;
            focusCorners(b,ivory);
        }
        constexpr ImU32 colors[]={IM_COL32(65,74,121,255),IM_COL32(107,106,165,255),
            IM_COL32(254,181,122,255),IM_COL32(154,207,225,255),IM_COL32(129,192,231,255),
            IM_COL32(164,210,217,255),IM_COL32(250,151,89,255),IM_COL32(124,108,177,255),IM_COL32(65,74,121,255)};
        for(int i=0;i<8;i++){
            float k=12+(end-12)*i/8.f;
            dl->AddRectFilledMultiColor(b.at(k,15),b.at(k+(end-12)/8.f+.25f,28),colors[i],
                                        colors[i+1],colors[i+1],colors[i]);
        }
        for(int i=1;i<24;i++){
            float x=12+(end-12)*i/24.f;
            b.stroke(x,28,x,i%6==0?35:31,i%6==0?brass:lineInk);
        }
        ImVec2 p=b.at(12+(end-12)*c.hour/24,21.5f);
        dl->AddCircleFilled(p,12.f*u,deep,32);
        dl->AddCircleFilled(p,10.f*u,ivory,32);
        dl->AddCircleFilled(p,4.9f*u,IM_COL32(166,98,41,255),20);
    }
};
