// Show the difference between the bow (cream) and the boat's actual
// velocity (gold). Both are relative to the view, not map north.
bool boatMeter(ImDrawList* dl,ImVec2 size,const App& a){
    const auto& b=a.camera.boat;
    if(!b.active()||a.options.debug||!a.travel.hints)return false;
    float speed=std::hypot(b.speed,b.drift);
    float x=66,y=size.y-130;
    ImVec2 p{x,y};
    float yaw=glm::radians(b.yaw-a.camera.yaw);
    auto pt=[&](float forward,float right=0.f){
        return ImVec2(x+sinf(yaw)*forward+cosf(yaw)*right,y-cosf(yaw)*forward+sinf(yaw)*right);
    };
    auto dark=IM_COL32(11,30,34,212);
    dl->AddRectFilled({x,y-32},{x+194,y+32},dark);
    gradient(dl,{x+194,y-32},98,64,dark);
    dl->AddCircleFilled(p,39,IM_COL32(10,31,34,245),64);
    dl->AddCircle(p,35,IM_COL32(232,213,167,134),64,1.2f);
    for(int i=0;i<8;i++){
        float t=i*PI*.25f;
        dl->AddLine({x+30*sinf(t),y-30*cosf(t)},{x+34*sinf(t),y-34*cosf(t)},gold,1.2f);
    }
    dl->AddQuadFilled(pt(21),pt(7,7),pt(-15,5),pt(-15,-5),IM_COL32(97,162,150,147));
    dl->AddTriangleFilled(pt(21),pt(7,-7),pt(-15,-5),IM_COL32(97,162,150,147));
    for(int sign:{-1,1}){
        dl->AddLine(pt(21),pt(7,7*sign),cream,1.7f);
        dl->AddLine(pt(7,7*sign),pt(-15,5*sign),cream,1.7f);
    }
    dl->AddLine(pt(-15,-5),pt(-15,5),cream,1.7f);
    dl->AddLine(pt(3,-6),pt(3,6),cyan,1.5f);
    dl->AddLine(pt(-6,-5),pt(-6,5),cyan,1.5f);
    // The blade can be out of sight in first person. Project its actual
    // water contact into the hull diagram, including on a steering sweep.
    int hit=b.blockedEnd();
    if(hit){
        dl->AddLine(pt(25.f*hit,-8),pt(25.f*hit,8),gold,3.f);
    }else if(b.state==Canoe::Paddling&&b.blade.contact!=0){
        vec2 forward=b.forward(),offset=b.blade.trail-b.center;
        float side=glm::dot(offset,vec2(-forward.y,forward.x))<0?-14.f:14.f;
        float along=glm::clamp(15.f*glm::dot(offset,forward),-14.f,16.f);
        float effort=glm::smoothstep(0.f,5.f,std::abs(b.blade.load));
        dl->AddLine(pt(along-3,side),pt(along+3,side),cyan,2.f+1.5f*effort);
        dl->AddCircleFilled(pt(along,side),2.f+effort,cream,10);
    }
    if(speed>.06f&&b.state==Canoe::Paddling){
        float angle=yaw+atan2f(b.drift,b.speed)-PI*.5f;
        float spread=glm::clamp(speed*.154f,.052f,.68f);
        dl->PathArcTo(p,34,angle-spread,angle+spread,18);
        dl->PathStroke(gold,0,3.4f);
        diamond(dl,{x+34*cosf(angle),y+34*sinf(angle)},4.6f,gold);
    }
    bool braking=b.state==Canoe::Paddling&&b.blade.brace*b.speed>.02f&&std::abs(b.blade.brace)>.14f;
    const char* title;
    if(b.state==Canoe::Boarding)title="登船";
    else if(b.state==Canoe::Landing)title=b.transition<b.mooringTime?"靠岸":b.weight>paddleAtRest?"收桨":"起身";
    else if(hit)title="受阻";
    else if(braking)title="制动";
    else if(b.pushOff<1.f&&b.pushOff>0.f)title="离岸";
    else if(b.drive<.13f)title=speed<.055f?"停舟":"滑行";
    else title=b.speed<-.12f?"倒划":std::abs(b.turnRate)>28.f?"转向":"划船";
    label(dl,normal,21,{114,y-25},cream,title,false);
    char status[64];
    std::snprintf(status,sizeof(status),"%.1f 米/秒",speed);
    label(dl,normal,17,{171,y-22},cyan,status,false);
    std::string tip;
    auto key=[&](Action id)->const std::string&{return a.keys.label(id,a.padActive);};
    if(b.state!=Canoe::Paddling)tip=piers[b.destination].name;
    else if(braking)tip=b.speed>0?key(Action::Brake)+"  按住继续倒划":key(Action::Paddle)+"  按住继续前划";
    else if(speed>.25f&&std::abs(b.speed)>.17f)
        tip=key(b.speed>0?Action::Brake:Action::Paddle)+"  反向压桨制动";
    else tip=a.keys.pair(Action::Port,Action::Starboard,a.padActive)+"  转向";
    float font=16*std::min(1.f,212.f/std::max(1.f,normal->CalcTextSizeA(16,500,0,tip.c_str()).x));
    label(dl,normal,font,{114,y+5},soft,tip.c_str(),false);
    return true;
}

// Keep the center of the frame free for the next handhold and the landing.
// All coordinates are in the same logical pixels as the walking HUD.
bool staminaMeter(ImDrawList* dl,ImVec2 size,App& a){
    const auto& c=a.camera;
    const auto& t=c.traverse;
    if(c.fly||c.tour||c.inspecting||a.options.debug)return false;
    if(c.boat.active())return boatMeter(dl,size,a);
    bool mountain=c.eye.x<ridge::brow&&std::abs(c.eye.z-peak::axis)<15.f;
    if(c.relocation!=a.meterRelocation){
        a.meterRelocation=c.relocation;
        a.exertedAt=a.lastGlideAt=-10.f;
        a.onMountain=false;
    }
    float stamina=glm::clamp(t.stamina,0.f,1.f);
    bool landed=t.landedGlide()&&t.age<3.f;
    if((landed&&t.age<2.4f)||t.controlling()||t.spring||t.exhausted||stamina<.999f||(mountain&&!a.onMountain))a.exertedAt=a.time;
    a.onMountain=mountain;
    if(t.phase!=Traverse::Air)a.lastGlideAt=t.phase==Traverse::Glide?a.time:-10.f;
    // Leave the height on screen briefly when reaching each stopping
    // point. A full meter otherwise fades away, even on a roof or rail.
    float age=a.time-a.exertedAt,hold=mountain?2.2f:.13f;
    if(age<0||age>hold+.42f)return false;
    float alpha=1.f-glm::smoothstep(hold,hold+.42f,age);
    auto tint=[&](ImU32 color){return art::detail::tint(color,alpha);};
    bool warning=t.exhausted||stamina<=.20f;
    bool gliding=t.phase==Traverse::Glide;
    constexpr auto coral=IM_COL32(255,139,112,255);
    ImU32 charge=tint(warning?coral:stamina<.38f?gold:cyan);
    float x=66,y=size.y-130;
    auto p=ImVec2(x,y);
    auto at=[&](float r,float angle){return ImVec2(x+r*sinf(angle),y-r*cosf(angle));};

    auto backdrop=tint(IM_COL32(11,30,34,212));
    dl->AddRectFilled({x,y-32},{x+194,y+32},backdrop);
    gradient(dl,{x+194,y-32},98,64,backdrop);
    dl->AddCircleFilled(p,39,tint(IM_COL32(10,31,34,245)),64);
    // Five separate bands make the remaining fifth readable without colour.
    dl->AddCircle(p,36,tint(IM_COL32(238,212,163,167)),64,1.15f);
    constexpr float tau=2*PI;
    for(int i=0;i<5;i++){
        float start=i*.2f*tau,end=start+.2f*tau;
        auto arc=[&](float finish,ImU32 color){
            if(finish<start+.095f)return;
            dl->PathArcTo(p,29,start-.5f*PI+.04f,finish-.5f*PI-.04f,14);
            dl->PathStroke(color,0,5.5f);
        };
        arc(end,tint(IM_COL32(73,99,99,202)));
        arc(std::min(end,tau*stamina),charge);
        diamond(dl,at(36,start),1.85f,tint(gold));
    }
    if(warning){
        float pulse=.5f+.5f*sinf(a.time*6.f);
        dl->AddCircle(p,38+2*pulse,art::detail::tint(charge,.78f-.52f*pulse),64,1.75f);
    }
    const char* title;
    art::Motif icon;
    char line[160];
    float height=c.feet().y;
    bool blocked=t.climbing()&&t.reroute>0;
    if(t.inWater()){
        float speed=glm::length(vec2(t.velocity.x,t.velocity.z));
        bool idle=speed<.14f;
        title=t.wading()?"涉水":t.stroke>.16f?"划水":idle?"踩水":t.exhausted?"慢游":speed>1.95f?"快游":"游泳";
        icon=t.wading()?art::Motif::Wade:art::Motif::Swim;
        if(t.spring)
            std::snprintf(line,sizeof(line),"溪水深约 %.0f 厘米    %.1f 米/秒",100.f*t.waterDepth,speed);
        else if(t.nearby&&a.travel.hints)
            std::snprintf(line,sizeof(line),"水深 %.1f 米    按 %s 攀上岸",t.waterDepth,a.keys.label(Action::Grip,a.padActive).c_str());
        else if(t.exhausted&&a.travel.hints)
            std::snprintf(line,sizeof(line),"水深 %.1f 米    停止移动可恢复",t.waterDepth);
        else std::snprintf(line,sizeof(line),"水深 %.1f 米    %.1f 米/秒",t.waterDepth,speed);
    }else if(t.climbing()){
        title=blocked?"顶部受阻":t.phase==Traverse::Mantle?"翻越":t.autoUp?"自动上攀":
              t.age>.2f&&glm::length(t.velocity)<.08f?"抓住":"攀爬";
        icon=art::Motif::Climb;
        if(blocked&&a.travel.hints)
            std::snprintf(line,sizeof(line),"%s 横移   %s 下攀   %s 跳离",
                          a.keys.pair(Action::ClimbLeft,Action::ClimbRight,a.padActive).c_str(),
                          a.keys.label(Action::ClimbDown,a.padActive).c_str(),a.keys.label(Action::Kick,a.padActive).c_str());
        else if(height<0.f)
            std::snprintf(line,sizeof(line),"向上攀爬    距顶 %.1f 米",std::max(0.f,t.ledge-height));
        else std::snprintf(line,sizeof(line),"高度 %.1f 米    距顶 %.1f 米",height,std::max(0.f,t.ledge-height));
    }else if(t.flying()){
        bool folded=a.time-a.lastGlideAt<.48f;
        title=gliding?"滑翔":t.exhausted?"耐力耗尽":folded?"收伞下落":t.velocity.y>.01f?"跃起":"下落";
        icon=gliding?art::Motif::Glider:art::Motif::Leap;
        float speed=gliding?glm::length(vec2(t.velocity.x,t.velocity.z)):std::abs(t.velocity.y);
        std::snprintf(line,sizeof(line),"离地 %.1f 米    %.1f 米/秒",std::max(0.f,t.altitude),speed);
    }else{
        bool moving=glm::length(t.velocity)>.2f;
        title=stamina<.999f?"恢复中":mountain?(moving?"行走":"驻足"):"落地";
        icon=art::Motif::Crag;
        float toSummit=peak::summit.y-height;
        if(landed){
            title="落地";
            icon=art::Motif::Glider;
            std::snprintf(line,sizeof(line),"滑翔 %.1f 米    高度 %.1f 米",t.glideMeters,height);
        }else if(mountain&&toSummit>.35f&&!moving)
            std::snprintf(line,sizeof(line),"高度 %.1f 米    距峰顶 %.1f 米",height,toSummit);
        else{
            const char* tip=!a.travel.hints?"":stamina<.999f&&moving?"停步恢复更快":
                mountain&&toSummit<=.35f?"起跳后开伞":t.nearby&&!t.exhausted?"贴墙攀爬":"";
            std::snprintf(line,sizeof(line),"高度 %.1f 米    %s",height,tip);
        }
    }
    art::icon(dl,icon,p,31,tint(cream));
    char remaining[36];
    std::snprintf(remaining,sizeof(remaining),warning?"耐力 %.0f%% !":"耐力 %.0f%%",stamina*100.f);
    float value=114+normal->CalcTextSizeA(21,500,0,title).x+15;
    label(dl,normal,21,{114,y-25},tint(blocked?gold:cream),title,false);
    label(dl,normal,17,{value,y-22},charge,remaining,false);
    float font=16.f*std::min(1.f,212.f/std::max(1.f,normal->CalcTextSizeA(16,500,0,line).x));
    label(dl,normal,font,{114,y+5},tint(soft),line,false);
    if(gliding){
        // Show where the air is going, in the player's current view, not
        // relative to the heading of the kite when the camera is orbiting.
        const auto& air=a.options.air;
        auto v=air.direction();
        float bearing=atan2f(v.x,-v.y)-glm::radians(c.yaw);
        ImVec2 wind{294,y-13};
        label(dl,normal,15,{259,y-22},tint(soft),"风",false);
        dl->AddCircle(wind,12,tint(IM_COL32(211,227,222,110)),24,1.3f);
        if(air.speed()<.01f)diamond(dl,wind,2.5f,tint(soft));
        else{
            auto needle=[&](float r,float offset=0.f){
                return ImVec2(wind.x+sinf(bearing+offset)*r,wind.y-cosf(bearing+offset)*r);
            };
            dl->AddLine(needle(-8),wind,tint(gold),1.8f);
            dl->AddTriangleFilled(needle(9),needle(4.8f,1.85f),needle(4.8f,-1.85f),tint(gold));
        }
    }
    return true;
}
