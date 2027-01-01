// The journal handles scrolling and focus. This drawing stays in the
// supplied rectangle and follows the current mouse gestures.
void inputDiagram(const Box& b,bool pad,bool point,bool drag){
    auto dl=GetWindowDrawList();
    if(!IsRectVisible(b.p,b.end()))return;
    dl->PushClipRect(b.p,b.end(),true);
    const float u=b.u;
    constexpr ImU32 base=IM_COL32(26,57,59,255),shell=IM_COL32(42,76,77,255);
    constexpr ImU32 border=IM_COL32(124,172,163,255),link=IM_COL32(158,205,192,199);
    constexpr ImU32 shadow=IM_COL32(3,22,24,235);
    dl->AddRectFilled(b.p,b.end(),IM_COL32(7,24,27,107),7*u);
    auto circle=[&](float x,float y,float r,ImU32 fill,ImU32 edge){
        dl->AddCircleFilled(b.at(x,y),r*u,fill);
        if(edge)dl->AddCircle(b.at(x,y),r*u,edge,0,std::max(1.f,u*1.15f));
    };
    auto lead=[&](float x,float y,float end,float h){
        float bend=end+(x<end?-1:1)*std::min(19.f,std::abs(x-end)*.42f);
        b.stroke(x,y,bend,h,link);
        if(x!=end)b.stroke(bend,h,end,h,link);
        diamond(dl,b.at(x,y),2.65f*u,jade);
    };
    auto cap=[&](float x,float y,float w,float h,const char* key,bool lit=false,float sz=22.f){
        float r=std::min(6.f,h*.26f)*u;
        auto l=b.at(x-w*.5f,y-h*.5f),t=b.at(x+w*.5f,y+h*.5f);
        dl->AddRectFilled({l.x,l.y+3*u},{t.x,t.y+3*u},shadow,r);
        dl->AddRectFilled(l,t,lit?IM_COL32(63,107,98,255):base,r);
        dl->AddRect(l,t,lit?jade:border,r,0,std::max(1.f,u*1.2f));
        b.text(key,x,y-.35f,sz,lit?ivory:muted,.5f,nullptr,w-5);
    };
    if(pad){
        float mid=b.w*.5f;
        // Triggers are stacked above the bumpers in this front elevation.
        for(float s:{-1.f,1.f}){
            float x=mid+s*86;
            cap(x,19,45,20,s<0?"LT":"RT",false,17);
            cap(x,43,66,20,s<0?"LB":"RB",true,17);
        }
        // Build both flared grips from the same profile. A short gradient
        // shades the underside without relying on a concave polygon fill.
        const art::detail::Pen pen{dl,b.at(mid,0),u,IM_COL32(59,104,100,255)};
        struct Profile {float x,upper,lower;};
        constexpr Profile profile[]={
            {0,62,149},{25,61,149},{50,58,150},{62,56,151.5f},{68,55,153},{73,54.5f,155},{76,54,157},
            {81,54,162},{90,54,176},{97,55,187},{100,56,191},{103,57,194},{109,60,198},
            {112,62,199.5f},{115,65,201},{118,69,201.8f},{120,73,202},{125,84,202},
            {129,96,201},{133,110,199},
            {136,123,196},{139,139,191},{141,152,185},{142,164,180},{142.25f,171,171}};
        for(float s:{-1.f,1.f}){
            art::detail::Strip fill(pen,.86f,.38f);
            fill.begin(0,profile[0].upper,profile[0].lower);
            for(auto q:profile){
                if(q.x!=0)fill.next(s*q.x,q.upper,q.lower);
                pen.start(s*q.x,q.upper);
            }
            for(int k=int(sizeof(profile)/sizeof(*profile))-2;k>=0;k--)
                pen.start(s*profile[k].x,profile[k].lower);
            dl->PathStroke(border,0,std::max(1.f,1.18f*u));
            pen.start(67*s,59);pen.bend(92*s,54,106*s,64);pen.bend(127*s,82,129*s,134,6);
            pen.stroke(1.15f,.85f);
            pen.start(74*s,146);pen.bend(108*s,147,118*s,193,10);
            pen.stroke(1.2f,.9f);
            for(int k=0;k<3;k++){
                float y=152+7.f*k;
                b.stroke(mid+s*(101+4*k),y,mid+s*(127+2*k),y-13,lineInk,1.45f);
            }
        }
        auto stick=[&](float x,float y){
            circle(x,y+1,23,shadow,jade);
            circle(x,y-1,17.4f,shell,border);
            circle(x,y-1,12.4f,base,lineInk);
            b.stroke(x-4,y-13,x+4,y-13,jade,1.75f);
        };
        stick(mid-86,90);stick(mid+44,123);
        b.text("L3",mid-86,89,13,jade,.5f);
        float cross=mid-44;
        circle(cross,123,22,shadow,border);
        dl->AddRectFilled(b.at(cross-6.2f,105),b.at(cross+6.2f,141),muted,2.5f*u);
        dl->AddRectFilled(b.at(cross-18,116.8f),b.at(cross+18,129.2f),muted,2.5f*u);
        for(float s:{-1.f,1.f}){
            dl->AddTriangleFilled(b.at(cross,123+15*s),b.at(cross-3*s,123+11*s),b.at(cross+3*s,123+11*s),base);
            dl->AddTriangleFilled(b.at(cross+15*s,123),b.at(cross+11*s,123+3*s),b.at(cross+11*s,123-3*s),base);
        }
        // Keep the shape and letter of each face button readable in monochrome.
        auto button=[&](const char* text,float x,float y,ImU32 tint){
            circle(mid+x,y+1,12,shadow,tint);
            b.text(text,mid+x,y,18.f,tint,.5f);
        };
        button("Y",86,70,brass);button("A",86,110,jade);
        button("X",66,90,IM_COL32(148,212,249,255));
        button("B",106,90,IM_COL32(255,165,136,255));
        for(float s:{-1.f,1.f}){
            float x=mid+26*s;
            circle(x,83,10.2f,base,border);
            if(s<0){
                dl->AddRect(b.at(x-5,79),b.at(x+2,85),ivory,0,0,std::max(1.f,u));
                dl->AddRectFilled(b.at(x-2,81),b.at(x+5,87),base);
                dl->AddRect(b.at(x-2,81),b.at(x+5,87),ivory,0,0,std::max(1.f,u));
            }else for(float y:{80.f,83.f,86.f})b.stroke(x-5,y,x+5,y,ivory,1.12f);
            b.text(s<0?"地图":"菜单",x,22,19,muted,.5f);
            lead(x,68,x,37);
        }
        diamond(dl,b.at(mid,83),9.6f*u,brass);
        diamond(dl,b.at(mid,83),6.3f*u,base);
        diamond(dl,b.at(mid,83),3.2f*u,brass);

        float offset=std::min(mid-89,185.f+(b.w-553)*.21f);
        auto legend=[&](float s,float x,float y,float row,const char* title,ImU32 col){
            lead(mid+s*x,y,mid+s*(offset-10),row);
            b.text(title,mid+s*offset,row,20,col,s<0?1:0,nullptr,mid-offset-10);
        };
        for(float s:{-1.f,1.f}){
            legend(s,115,19,19,s<0?"慢走":"快走",ivory);
            legend(s,125,43,59,s<0?"拉远":"拉近",muted);
        }
        legend(-1,113,90,97,"移动",jade);
        legend(-1,70,124,143,"方向键",muted);
        legend(1,122,91,97,"停止 / 松手",ivory);
        legend(1,102,118,143,"互动 / 跳跃",jade);
        b.text("环视",mid,183,20,jade,.5f);
        lead(mid+58,146,mid+27,183);
    }else{
        const float divider=b.w*.512f;
        b.stroke(divider,18,divider,102,lineInk);
        diamond(dl,b.at(divider,112),4*u,brass);
        b.stroke(divider,122,divider,206,lineInk);

        // Stagger the two letter rows, keeping the modifiers separate.
        float key=divider*.5f+30;
        float mod=key-112;
        cap(mod,84,62,41,"Shift",false,19);
        cap(mod,136,62,41,"Ctrl",false,19);
        cap(key-46,84,40,41,"Q");cap(key,84,40,41,"W",true);cap(key+46,84,40,41,"E");
        cap(key-34,136,40,41,"A",true);cap(key+12,136,40,41,"S",true);cap(key+58,136,40,41,"D",true);
        auto keyHint=[&](float x,const char* title,bool below=false){
            float sign=below?1:-1;
            lead(x,112+55*sign,x,112+70*sign);
            b.text(title,x,112+85*sign,19,ivory,.5f);
        };
        keyHint(mod,"快走");
        keyHint(mod,"慢走",true);
        keyHint(key-46,point?"切回键鼠":"点地行走");
        keyHint(key+46,"互动");
        float row=key+12;
        b.stroke(row-46,166,row-46,172,link);
        b.stroke(row+46,166,row+46,172,link);
        b.stroke(row-46,172,row+46,172,link);
        lead(row,172,row,182);
        b.text("移动",row,197,19,jade,.5f);

        // A two-button mouse with a separate wheel. When looking around
        // freely, the callout points to the body instead of the right button.
        float mouse=(b.w+divider)*.5f;
        float side=54+(b.w-553)*.079f;
        float width=(b.w-divider)*.5f-side-8;
        auto rect=[&](float left,float top,float right,float bottom,ImU32 col,float radius,ImDrawFlags flags=0){
            dl->AddRectFilled(b.at(mouse+left,top),b.at(mouse+right,bottom),col,radius*u,flags);
        };
        rect(-38,49,38,184,shadow,37);
        rect(-38,45,38,179,shell,37);
        constexpr ImU32 active=IM_COL32(69,123,111,255);
        rect(-36,47,-1,105,active,34,ImDrawFlags_RoundCornersTopLeft);
        rect(1,47,36,105,(drag||point)?active:base,34,ImDrawFlags_RoundCornersTopRight);
        dl->AddRect(b.at(mouse-38,45),b.at(mouse+38,179),border,37*u,0,std::max(1.f,u*1.2f));
        b.stroke(mouse-37,106,mouse+37,106,shadow,2);
        b.stroke(mouse,46,mouse,106,shadow,2);
        rect(-7,61,7,95,shadow,7);
        rect(-4.4f,64,4.4f,92,brass,4.4f);
        for(int j=0;j<4;j++)b.stroke(mouse-3,70+j*5,mouse+3,70+j*5,base,1.4f);
        diamond(dl,b.at(mouse,144),10*u,brass);
        diamond(dl,b.at(mouse,144),7.4f*u,shell);
        diamond(dl,b.at(mouse,144),3.6f*u,brass);

        lead(mouse,56,mouse,38);
        b.text("滚轮缩放",mouse,21,19,ivory,.5f);
        lead(mouse-22,86,mouse-side+6,74);
        b.text(point?"点地行走":drag?"点击提示":"按住前行",mouse-side,74,19,jade,1,nullptr,width);
        if(point||drag){
            lead(mouse+22,86,mouse+side-6,74);
            b.text("拖动环视",mouse+side,74,19,jade,0,nullptr,width);
        }else{
            lead(mouse+26,128,mouse+side-6,140);
            b.text("移动环视",mouse+side,140,19,jade,0,nullptr,width);
        }
        b.text(point?"轻点右键停止":"中键复位",mouse,203,19,muted,.5f);
    }
    dl->PopClipRect();
}

// With a custom layout draw the actual directions, even if they no
// longer form a WASD cluster or the two thumbsticks have been swapped.
void customDiagram(const Box& b,bool pad,const Bindings& map){
    if(!IsRectVisible(b.p,b.end()))return;
    auto dl=GetWindowDrawList();
    dl->AddRectFilled(b.p,b.end(),IM_COL32(7,24,27,122),7*b.u);
    auto cap=[&](float x,float y,float width,Action a){
        Box r{b.at(x-width*.5f,y-18),width,36,b.u};
        dl->AddRectFilled(r.at(0,4),r.at(width,40),IM_COL32(4,17,21,225),7*b.u);
        dl->AddRectFilled(r.p,r.end(),IM_COL32(40,77,76,255),6*b.u);
        dl->AddRect(r.p,r.end(),IM_COL32(140,194,171,191),6*b.u);
        r.text(map.label(a,pad).c_str(),width*.5f,18,18,ivory,.5f,nullptr,width-8);
    };
    float gap=b.w*.124f;
    for(int i=0;i<2;i++){
        float x=b.w*(.25f+.50f*i);
        b.text(i?"环视":"移动",x,25,20,jade,.5f);
        Action first=i?Action::LookUp:Action::Forward;
        cap(x,70,gap,first);
        cap(x,171,gap,Action(index(first)+1));
        cap(x-gap-8,120,gap,Action(index(first)+2));
        cap(x+gap+8,120,gap,Action(index(first)+3));
        for(int s:{-1,1}){
            b.stroke(x+s*6,120,x+s*19,120,brass,1.4f);
            b.stroke(x,120+s*6,x,120+s*14,brass,1.4f);
        }
        diamond(dl,b.at(x,120),4*b.u,brass);
    }
    b.stroke(b.w*.5f,20,b.w*.5f,204,lineInk);
}

// Input labels follow the current device. The same jump key changes
// function when the traveler releases a wall or leaves the ground.
void movementDiagram(const Box& b,bool pad,const Bindings& map){
    if(!IsRectVisible(b.p,b.end()))return;
    auto dl=GetWindowDrawList();
    dl->AddRectFilled(b.p,b.end(),IM_COL32(7,24,27,122),7*b.u);
    for(int i=0;i<3;++i){
        float x=b.w*(i+.5f)/3;
        if(i){
            float u=b.w*i/3;
            b.stroke(u,11,u,32,lineInk);
            diamond(dl,b.at(u,43),3.6f*b.u,brass);
            b.stroke(u,54,u,75,lineInk);
        }
        const char* key=map.label(i==0?Action::Grip:i==1?Action::Kick:Action::Deploy,pad).c_str();
        const char* title=i==0?"抓墙攀爬":i==1?"蹬墙跳离":"空中开伞";
        art::icon(dl,i==0?Motif::Climb:i==1?Motif::Leap:Motif::Glider,b.at(x,24),33*b.u,jade);
        float half=std::clamp(normal->CalcTextSizeA(17,400,0,key).x*.5f+8,18.f,44.f);
        float left=x-37-half;
        dl->AddRectFilled(b.at(left,47),b.at(left+2*half,75),IM_COL32(50,90,87,255),4*b.u);
        dl->AddRect(b.at(left,47),b.at(left+2*half,75),IM_COL32(140,187,178,210),4*b.u);
        b.text(key,x-37,61,17,ivory,.5f,nullptr,2*half-7);
        b.text(title,x-28+half,61,18,soft);
    }
}
