// Keep the center of the frame free for the next handhold and the landing.
// All coordinates are in the same logical pixels as the walking HUD.
bool staminaMeter(ImDrawList* dl,ImVec2 size,App& a){
    const auto& c=a.camera;
    const auto& t=c.traverse;
    if(c.fly||c.tour||c.inspecting||c.boat.active()||a.options.debug)return false;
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
    char line[96];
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
            std::snprintf(line,sizeof(line),"水深 %.1f 米    %s",t.waterDepth,a.padActive?"按 L3 攀上岸":"按 Z 攀上岸");
        else if(t.exhausted&&a.travel.hints)
            std::snprintf(line,sizeof(line),"水深 %.1f 米    松开方向键恢复",t.waterDepth);
        else std::snprintf(line,sizeof(line),"水深 %.1f 米    %.1f 米/秒",t.waterDepth,speed);
    }else if(t.climbing()){
        title=blocked?"顶部受阻":t.phase==Traverse::Mantle?"翻越":t.autoUp?"自动上攀":
              t.age>.2f&&glm::length(t.velocity)<.08f?"抓住":"攀爬";
        icon=art::Motif::Climb;
        if(blocked&&a.travel.hints)
            std::snprintf(line,sizeof(line),"%s",a.padActive?"左右横移   下拉下攀   A 跳离":"A/D 横移   S 下攀   空格跳离");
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
