// On the town plan north follows the river to the right, west is uphill.
// Draw approach paths from the same coordinates used by the stair builders.
constexpr float planWest=-61.f,planEast=30.f,planHeight=planEast-planWest,planWidth=140.f;
void townMap(App& a,const World& w,bool overlay,float unit,float pageWidth=0,int focus=-1){
    auto dl=overlay?GetBackgroundDrawList():GetWindowDrawList();
    float width=overlay?mapWidth(GetIO().DisplaySize.x/unit)*unit:pageWidth;
    float scale=width/planWidth,h=scale*planHeight;
    float icon=std::clamp(scale,1.7f*unit,3.2f*unit);
    ImVec2 p=overlay?ImVec2(GetIO().DisplaySize.x-width-24*unit,24*unit):GetCursorScreenPos();
    if(!overlay)InvisibleButton("##town",{width,h},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
    if(!overlay&&a.panel.inspect)a.panel.inspect("枕河镇",{p.x,p.y},{width,h});
    bool mouse=!overlay&&!a.panel.navigating&&IsItemHovered();
    auto& guide=a.guide;
    auto at=[&](float x,float z){return ImVec2(p.x+width*.5f-z*scale,p.y+(x-planWest)*scale);};
    auto point=[&](vec2 q){return at(q.x,q.y);};
    auto line=[&](vec2 q,vec2 r,ImU32 paint,float thickness){
        dl->AddLine(point(q),point(r),paint,thickness*icon);
    };
    ImU32 warm=IM_COL32(252,150,108,255),water=IM_COL32(134,221,251,255);
    ImU32 path=IM_COL32(171,186,151,255),frost=IM_COL32(198,220,203,215);
    dl->AddRectFilled(p,{p.x+width,p.y+h},IM_COL32(21,44,45,226),9);
    bool highlighted=overlay&&a.shortcuts.add(HudButtons::Plan,{p.x,p.y,p.x+width,p.y+h});
    dl->AddRect(p,{p.x+width,p.y+h},highlighted?gold:IM_COL32(225,208,162,168),9,0,highlighted?2*unit:1.f);
    // A contour behind the tea gardens, then the two parallel village lanes.
    dl->AddRectFilled(at(-34.8f,10.f),at(-19.f,-31.f),IM_COL32(59,90,69,193),5);
    for(float x:{-16.42f,-5.1f,5.1f,15.03f})
        line({x,44.4f},{x,-44.4f},IM_COL32(126,145,120,143),2.02f);
    dl->AddRectFilled(at(-bank,47),at(bank,-47),IM_COL32(57,120,132,254));
    for(float z:bridges){
        line({-16.64f,z},{15.03f,z},IM_COL32(126,145,120,134),1.76f);
        dl->AddRectFilled(at(-5.66f,z+1.62f),at(5.66f,z-1.62f),IM_COL32(219,194,148,255),1);
    }
    for(auto& b:w.walls){
        if(b.half.x<1||b.half.y<1||std::abs(b.center.x)>18||std::abs(b.center.y)>47)continue;
        vec2 half=std::abs(b.s)>.5f?vec2(b.half.y,b.half.x):b.half;
        auto v=b.center;
        dl->AddRectFilled(at(v.x-half.x,v.y+half.y),at(v.x+half.x,v.y-half.y),IM_COL32(133,136,111,205),2);
    }
    for(auto& shelter:w.shelters){
        auto& b=shelter.area;
        auto v=b.center;
        vec2 half=std::abs(b.s)>.5f?vec2(b.half.y,b.half.x):b.half;
        dl->AddRectFilled(at(v.x-half.x,v.y+half.y),at(v.x+half.x,v.y-half.y),IM_COL32(172,111,76,221),2);
    }
    for(auto gate:{ridge::north,ridge::south}){
        auto turns=ridge::ascent(gate);
        for(size_t i=1;i<turns.size();++i)line(turns[i-1],turns[i],path,1.23f);
    }
    line({ridge::valleyX,ridge::north.turn()},{ridge::valleyX,ridge::south.turn()},path,.83f);
    // Leave the ascent open between the two spurs. Each contour meets an
    // actual rock face so the egress side remains legible on the minimap.
    for(size_t i=0;i<peak::ledges.size();++i){
        float back=peak::summit.x-9.3f+i*1.45f,span=16.8f-i*3.1f;
        auto contour=[&](float x,float z){
            return at(glm::mix(back,peak::ledges[i].face,x),peak::axis+z*span);
        };
        dl->PathLineTo(contour(1,.29f));
        dl->PathBezierQuadraticCurveTo(contour(.96f,.52f),contour(1.08f,.87f),6);
        dl->PathBezierQuadraticCurveTo(contour(.67f,1.04f),contour(.55f,.83f),6);
        dl->PathBezierQuadraticCurveTo(contour(.47f,.70f),contour(.28f,.67f),5);
        dl->PathBezierQuadraticCurveTo(contour(.16f,.64f),contour(.16f,.39f),5);
        dl->PathBezierQuadraticCurveTo(contour(-.08f,.26f),contour(.04f,-.12f),7);
        dl->PathBezierQuadraticCurveTo(contour(.06f,-.38f),contour(.27f,-.52f),5);
        dl->PathBezierQuadraticCurveTo(contour(.39f,-.88f),contour(.63f,-.96f),6);
        dl->PathBezierQuadraticCurveTo(contour(.92f,-.97f),contour(.93f,-.62f),5);
        dl->PathBezierQuadraticCurveTo(contour(.92f,-.42f),contour(1,-.28f),4);
        dl->PathStroke(IM_COL32(176,218,181,65+i*12),0,1.2f*unit);
    }
    line({ridge::summitX,ridge::summitZ},{peak::approach.x,peak::approach.z},path,1.22f);
    for(int i=0;i<5;i++){
        float t=i/5.f;
        auto ramp=[&](float k){return vec2(glm::mix(peak::approach.x,peak::summit.x,k),
                                           glm::mix(peak::approach.z,peak::summit.z,k));};
        line(ramp(t),ramp(t+.112f),gold,.64f);
    }
    for(auto& v:{pagoda::north,pagoda::south}){
        float z=v.sign*48.7f;
        for(float x:{-5.16f,5.16f})line({x,.893f*z},{x,z},frost,1.34f);
        line({-5.16f,z},{5.16f,z},frost,1.34f);
        line({5.16f*v.sign,z},v.center,frost,1.28f);
        dl->AddCircleFilled(point(v.center),4.33f*scale,IM_COL32(170,107,71,235),8);
        dl->AddCircle(point(v.center),4.33f*scale,warm,8,1.35f*unit);
    }
    // Pick the nearest mark in screen space so neighbours have distinct,
    // predictable hit targets even where two floors overlap.
    ImVec2 cursor=GetIO().MousePos;
    float best=sq(10.f*unit);
    FieldGuide::Pin hover{};
    const char* help=nullptr;
    auto mark=[&](FieldGuide::Pin target,ImU32 color,float radius,const char* hint=nullptr){
        auto q=at(target.point.x,target.point.z);
        float r=radius*icon;
        diamond(dl,q,r+1.1f*unit,ink);diamond(dl,q,r,color);
        if(mouse){
            float d=sq(cursor.x-q.x)+sq(cursor.y-q.y);
            if(d<best){best=d;hover=target;help=hint;}
        }
    };
    for(auto& platform:w.decks){
        auto v=platform.area.center;
        if(!platform.label)continue;
        FieldGuide::Pin key{{v.x,platform.height,v.y},platform.label,true};
        if(std::abs(platform.height-lane-.24f)<.001f&&std::abs(v.x)<18.f)mark(key,cyan,1.3f);
        else if(std::abs(v.y)>47.9f&&std::abs(v.x)<.1f&&platform.height<4.f)mark(key,warm,1.35f);
        else if(std::string_view(platform.label)=="穿堂后门"){
            auto r=platform.area.center;
            line({r.x-1.38f,r.y},{r.x+1.38f,r.y},cream,.78f);
        }
    }
    std::string doorHint,pierHint;
    if(mouse){
        auto& use=prompt(a,Action::Interact);
        auto& dock=prompt(a,Action::Dock);
        doorHint=use+"  开关门";
        pierHint=use==dock?use+"  唤船、登船或靠岸":use+"  唤船、登船    "+dock+"  靠岸";
    }
    for(const auto& d:w.doors)mark({d.sill,d.label,false},gold,1.29f,doorHint.c_str());
    for(auto& pier:piers){
        vec2 q=pier.shore();
        mark({{q.x,.46f,q.y},pier.name,false},water,1.26f,pierHint.c_str());
    }
    for(size_t i=0;i<highlights.size();++i){
        const auto& site=highlights[i];
        if(guide.seen[i])dl->AddCircle(at(site.point.x,site.point.z),icon*2.44f,cream,16,1.55f*unit);
        mark({site.point,site.title,!site.water},i<2?warm:cyan,1.58f,site.way);
    }
    for(const auto& site:peakMarks)
        mark({site.point,site.title,true},cyan,1.8f,site.way);
    if(mouse){
        if(!hover.title)hover={{(cursor.y-p.y)/scale+planWest,0,(p.x+.5f*width-cursor.x)/scale},"标记",false};
        if(IsMouseClicked(ImGuiMouseButton_Left))guide.pin=hover;
        if(help)SetTooltip("%s\n%s",hover.title,help);
        else if(best<sq(10.f*unit))SetTooltip("%s",hover.title);
    }
    auto caption=[&](float x,float z,const char* name){
        auto q=at(x,z);float font=overlay?(icon<2.35f*unit?13:14)*unit:17*unit;
        float w=normal->CalcTextSizeA(font,1000,0,name).x;
        label(dl,normal,font,{q.x-w*.5f,q.y-font*.58f},soft,name);
    };
    caption(-19.f,-56,"栖霞塔");caption(-15.25f,56,"醉月阁");
    if(overlay)caption(peak::summit.x,14.f,"栖云峰");
    else{
        char altitude[32];
        std::snprintf(altitude,sizeof(altitude),"栖云峰   %.0f 米",peak::summit.y);
        caption(peak::summit.x,19.f,altitude);
    }
    caption(-26.f,29,"西山");caption(18.82f,-5,"听风园");
    caption(17.f,-59,"北");
    line({17.f,-63},{17.f,-66},gold,.5f);
    dl->AddTriangleFilled(at(17.f,-67.2f),at(15.95f,-65.6f),at(18.05f,-65.6f),gold);
    if(!a.camera.boat.active()){
        auto q=point(a.camera.boat.center);
        dl->AddCircleFilled(q,icon*1.23f,ink);
        dl->AddCircle(q,icon*1.22f,water,16,1.52f*unit);
    }
    auto v=a.camera.eye;
    float theta=glm::radians(a.camera.yaw);
    float pad=11.f*unit/scale,limit=planWidth*.5f-pad;
    auto pt=at(glm::clamp(v.x,planWest+pad,planEast-pad),glm::clamp(v.z,-limit,limit));
    auto offset=[&](float a,float r){return ImVec2(pt.x+cosf(a)*r*unit,pt.y+sinf(a)*r*unit);};
    if(guide.pin.title){
        auto target=at(guide.pin.point.x,guide.pin.point.z);
        dl->AddLine(pt,target,IM_COL32(231,242,190,159),1.38f*unit);
        dl->AddCircle(target,9.4f*unit,cream,24,2.f*unit);
        dl->AddCircle(target,11.f*unit,ink,24);
    }
    if(focus>=0){
        const auto& selected=mapSite(focus);
        auto q=at(selected.point.x,selected.point.z);
        dl->AddCircle(q,15*unit,ink,32,4*unit);
        dl->AddCircle(q,15*unit,gold,32,2*unit);
        float widthLabel=normal->CalcTextSizeA(18*unit,3000,0,selected.title).x;
        ImVec2 anchor{std::clamp(q.x-widthLabel*.5f,p.x+9*unit,p.x+width-widthLabel-9*unit),
            q.y-p.y<56*unit?q.y+21*unit:q.y-41*unit};
        dl->AddRectFilled({anchor.x-7*unit,anchor.y-3*unit},{anchor.x+widthLabel+7*unit,anchor.y+21*unit},ink,4*unit);
        label(dl,normal,18*unit,anchor,gold,selected.title,false);
    }
    dl->AddCircleFilled(pt,9*unit,IM_COL32(25,39,48,215),24);
    dl->AddTriangleFilled(offset(theta,10),offset(theta+2.4f,7),offset(theta-2.4f,7),gold);
}
