// On the town plan north follows the river to the right, west is uphill.
// Draw approach paths from the same coordinates used by the stair builders.
void townMap(App& a,const World& w,bool overlay=false){
    auto dl=overlay?GetBackgroundDrawList():GetWindowDrawList();
    float width=overlay?std::clamp(GetIO().DisplaySize.x*.246f,238.f,405.f):GetContentRegionAvail().x;
    float scale=width/140,h=scale*62;
    float icon=std::clamp(scale,1.7f,3.f);
    ImVec2 p=overlay?ImVec2(GetIO().DisplaySize.x-width-24,24):GetCursorScreenPos();
    if(!overlay)InvisibleButton("##town",{width,h},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
    bool mouse=!overlay&&IsItemHovered();
    auto& guide=a.guide;
    auto at=[&](float x,float z){return ImVec2(p.x+width*.5f-z*scale,p.y+(38.f+x)*scale);};
    auto point=[&](vec2 q){return at(q.x,q.y);};
    auto line=[&](vec2 q,vec2 r,ImU32 paint,float thickness){
        dl->AddLine(point(q),point(r),paint,thickness*icon);
    };
    ImU32 warm=IM_COL32(252,150,108,255),water=IM_COL32(134,221,251,255);
    ImU32 path=IM_COL32(171,186,151,255),frost=IM_COL32(198,220,203,215);
    dl->AddRectFilled(p,{p.x+width,p.y+h},IM_COL32(21,44,45,226),9);
    dl->AddRect(p,{p.x+width,p.y+h},IM_COL32(225,208,162,168),9);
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
    for(auto& v:{pagoda::north,pagoda::south}){
        float z=v.sign*48.7f;
        for(float x:{-5.16f,5.16f})line({x,.893f*z},{x,z},frost,1.34f);
        line({-5.16f,z},{5.16f,z},frost,1.34f);
        line({5.16f*v.sign,z},v.center,frost,1.28f);
        dl->AddCircleFilled(point(v.center),4.33f*scale,IM_COL32(170,107,71,235),8);
        dl->AddCircle(point(v.center),4.33f*scale,warm,8,1.35f);
    }
    // Pick the nearest mark in screen space so neighbours have distinct,
    // predictable hit targets even where two floors overlap.
    ImVec2 cursor=GetIO().MousePos;
    float best=sq(7.3f);
    FieldGuide::Pin hover{};
    const char* help=nullptr;
    auto mark=[&](FieldGuide::Pin target,ImU32 color,float radius,const char* hint=nullptr){
        auto q=at(target.point.x,target.point.z);
        float r=radius*icon;
        diamond(dl,q,r+1.1f,ink);diamond(dl,q,r,color);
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
    for(const auto& d:w.doors)mark({d.sill,d.label,false},gold,1.29f,"靠近门前按 E");
    for(auto& pier:piers){
        vec2 q=pier.shore();
        mark({{q.x,.46f,q.y},pier.name,false},water,1.26f,"按 E 唤船、登船或靠岸");
    }
    for(size_t i=0;i<highlights.size();++i){
        const auto& site=highlights[i];
        if(guide.seen[i])dl->AddCircle(at(site.point.x,site.point.z),icon*2.44f,cream,16,1.55f);
        mark({site.point,site.title,!site.water},i<2?warm:cyan,1.58f,site.way);
    }
    if(mouse){
        if(!hover.title)hover={{(cursor.y-p.y)/scale-38.f,0,(p.x+.5f*width-cursor.x)/scale},"标记",false};
        if(IsMouseClicked(ImGuiMouseButton_Right))guide.clear();
        else if(IsMouseClicked(ImGuiMouseButton_Left))guide.pin=hover;
        if(help)SetTooltip("%s\n%s",hover.title,help);
        else if(best<sq(7.3f))SetTooltip("%s",hover.title);
    }
    auto caption=[&](float x,float z,const char* name){
        auto q=at(x,z);float font=icon<2.35f?12:13;
        float w=normal->CalcTextSizeA(font,1000,0,name).x;
        label(dl,normal,font,{q.x-w*.5f,q.y-font*.58f},soft,name);
    };
    caption(-19.f,-56,"栖霞塔");caption(-15.25f,56,"醉月阁");
    caption(-26.f,29,"西山");caption(18.82f,-5,"听风园");
    caption(17.f,-59,"北");
    line({17.f,-63},{17.f,-66},gold,.5f);
    dl->AddTriangleFilled(at(17.f,-67.2f),at(15.95f,-65.6f),at(18.05f,-65.6f),gold);
    if(!a.camera.boat.active()){
        auto q=point(a.camera.boat.center);
        dl->AddCircleFilled(q,icon*1.23f,ink);
        dl->AddCircle(q,icon*1.22f,water,16,1.52f);
    }
    auto v=a.camera.eye;
    float theta=glm::radians(a.camera.yaw);
    auto pt=at(glm::clamp(v.x,-33.f,20.f),glm::clamp(v.z,-65.f,65.f));
    auto offset=[&](float a,float r){return ImVec2(pt.x+cosf(a)*r,pt.y+sinf(a)*r);};
    if(guide.pin.title){
        auto target=at(guide.pin.point.x,guide.pin.point.z);
        dl->AddLine(pt,target,IM_COL32(231,242,190,159),1.38f);
        dl->AddCircle(target,9.4f,cream,24,2.f);
        dl->AddCircle(target,11.f,ink,24);
    }
    dl->AddCircleFilled(pt,9,IM_COL32(25,39,48,215),24);
    dl->AddTriangleFilled(offset(theta,10),offset(theta+2.4f,7),offset(theta-2.4f,7),gold);
}
void guidebook(App& a){
    auto& guide=a.guide;
    float width=GetContentRegionAvail().x;
    TextDisabled("单击地图标记位置，右键清除");
    TextColored(ImColor(gold),"漫游手记    %d / %d",guide.count(),int(highlights.size()));
    if(guide.pin.title){
        SameLine(width*.64f);
        if(SmallButton("清除标记"))guide.clear();
    }
    for(size_t i=0;i<highlights.size();++i){
        auto& mark=highlights[i];
        if(i%2)SameLine();
        PushID(int(i));
        bool selected=guide.pin.title==mark.title;
        if(choice(mark.title,selected,column(width,2))){
            if(selected)guide.clear();
            else guide.set(mark);
        }
        if(guide.seen[i]){
            // Pair colour with a tick, also legible on the gold selected tab.
            auto p=GetItemRectMin();
            auto dl=GetWindowDrawList();
            ImU32 markColor=selected?ink:cyan;
            dl->AddLine({p.x+11,p.y+16},{p.x+14.5f,p.y+19.5f},markColor,1.7f);
            dl->AddLine({p.x+14.5f,p.y+19.5f},{p.x+21.f,p.y+12.5f},markColor,1.7f);
        }
        if(IsItemHovered())SetTooltip("%s",mark.way);
        PopID();
    }
    for(auto& mark:highlights)if(mark.title==guide.pin.title)
        TextWrapped("%s",mark.way);
}
