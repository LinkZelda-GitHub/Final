void clockPage(Journal& j){
    Clock& c=j.a.clock;
    j.section("一日光景","拖动时刻条预览光线");
    j.beginRow();
    auto tap=j.item("时间流动",0,1,66);
    auto b=tap.b;
    if(tap.click)c.running=!c.running;
    art::icon(j.dl,c.hour<5.75f||c.hour>18.5f?Motif::Night:Motif::Sun,b.at(29,33),43*j.u,brass);
    b.text(timeText(c.hour).c_str(),75,31,51,ivory,0,digits);
    b.text(c.running?"时间流动中":"时间已暂停",237,35,19,muted);
    ImVec2 p=b.at(b.w-191,8),q=b.at(b.w,58);
    j.dl->AddRectFilled(p,q,tap.hovered||tap.aim?IM_COL32(66,108,101,255):IM_COL32(45,75,77,255),5*j.u);
    j.dl->AddRect(p,q,tap.aim?ivory:lineInk,5*j.u);
    if(c.running){
        for(float x:{b.w-163,b.w-156})b.stroke(x,25,x,41,brass,3);
    }else j.dl->AddTriangleFilled(b.at(b.w-164,25),b.at(b.w-151,33),b.at(b.w-164,41),brass);
    b.text(c.running?"暂停时间":"继续流动",b.w-86,33,20,ivory,.5f);
    j.timeBand(c);
    const char* const names[]={"晨曦","正午","落霞","灯夜"};
    int k=j.choices(names,-1,4,53,int(Motif::Dawn));
    if(k>=0)c.hour=std::array<float,4>{6.38f,12.f,17.53f,20.4f}[k];
    j.slider("一天时长",c.daySeconds,30,1800,5,"%.0f 秒");
    j.section("四时流转",(prompt(j.a,Action::Season)+"   切换季节").c_str());
    int change=j.choices(seasons,int(c.seasonTarget),4,92,int(Motif::Spring),true);
    if(change>=0)c.choose(change);
    j.toggle("自动换季",c.cycle);
    if(c.cycle){
        float days=float(c.daysPerSeason);
        if(j.slider("每季时长",days,1,90,1,"%.0f 天")){
            c.daysPerSeason=int(days);c.daysElapsed=0;
        }
    }
    j.pairText((prompt(j.a,Action::Pause)+"   暂停或继续").c_str(),
               (j.a.keys.pair(Action::Earlier,Action::Later)+"   调整时间").c_str());
}
void weatherPage(Journal& j){
    auto& o=j.a.options;
    auto& air=o.air;
    j.section("天气",(prompt(j.a,Action::Weather)+"   切换天气").c_str());
    int k=j.choices(skies,air.mode,3,59,int(Motif::Sun));
    if(k>=0)air.choose(k);
    char wet[100];
    std::snprintf(wet,sizeof(wet),"雨量 %.0f%%     路面湿度 %.0f%%",air.rain*100,air.wet*100);
    j.section("风与雨",wet);
    j.slider("风力",air.wind,0,3,.05f);
    j.slider("风向",air.angle,-180,180,5,"%.0f°");
    j.toggle("花瓣、萤火与飞雪",o.particles);
    j.section("阳光与雾");
    j.slider("太阳偏角",o.sunAngle,-180,180,5,"%.0f°");
    j.slider("水雾浓度",air.mistTarget,0,1.4f,.02f);
    j.slider("远雾",o.haze,0,2.4f,.04f);
    j.slider("灯光泛晕",o.bloom,0,2.25f,.05f);
    j.slider("曝光",o.exposure,.55f,1.65f,.01f);
    j.toggles("实时阴影",o.shadow,"水面倒影",o.reflection);
}
void trailheads(Journal& j){
    auto& a=j.a;
    bool pad=a.padActive;
    char record[96];
    if(a.guide.bestGlide>0)
        std::snprintf(record,sizeof(record),"上次滑翔 %.1f 米    最远 %.1f 米",a.guide.lastGlide,a.guide.bestGlide);
    j.section("漫游起点",a.guide.bestGlide>0?record:"可以攀上墙壁和栏杆，也可以下河游泳");
    j.beginRow(3);
    for(int i=0;i<3;i++){
        const char* title=i==0?"山脚出发":i==1?"山顶试飞":"桃花埠出发";
        auto cell=j.item(title,i,3,80);
        auto& b=cell.b;
        j.ground(cell);
        bool lit=cell.hovered||cell.aim;
        auto wash=lit?IM_COL32(214,186,123,56):IM_COL32(96,188,165,32);
        gradient(j.dl,b.at(2,2),b.w*.42f*j.u,76*j.u,wash);
        auto symbol=i==0?Motif::Crag:i==1?Motif::Glider:Motif::Swim;
        art::icon(j.dl,symbol,b.at(30,39),39*j.u,lit?ivory:jade);
        b.stroke(55,15,55,65,lineInk,1.4f);
        diamond(j.dl,b.at(55,40),3.3f*j.u,lit?brass:jade);
        b.text(title,68,25,22,ivory,0,nullptr,b.w-93);
        auto key=[&](Action id)->const std::string&{return a.keys.label(id,pad);};
        auto tip=i==0?key(Action::Grip)+" 抓住   "+key(Action::ClimbAuto)+" 上攀":
                 i==1?key(Action::Jump)+" 起跳   "+key(Action::Deploy)+" 开伞":
                      key(Action::Stroke)+" 划水   "+key(Action::Grip)+" 上岸";
        b.text(tip.c_str(),68,54,17,lit?ivory:soft,0,nullptr,b.w-77);
        float x=b.w-17;
        b.stroke(x-4,20,x+1,25,brass,1.6f);
        b.stroke(x+1,25,x-4,30,brass,1.6f);
        if(cell.click){
            a.stopWalking();
            if(i==2){
                riverTrip(a.camera);
                a.options.debug=0;a.menu=false;
                if(a.travel.hints)a.notify("沿石阶走下河，浅水步行，深水游泳");
                continue;
            }
            peakTrip(a.camera,i!=0);
            a.options.debug=0;
            a.menu=false;
            if(a.travel.hints){
                if(i)a.notify("按 "+key(Action::Jump)+" 起跳，跃到最高点再按 "+key(Action::Deploy)+" 开伞");
                else a.notify("靠近岩壁，按 "+key(Action::Grip)+" 抓住");
            }
        }
    }
}
void journeyPage(Journal& j,const World& world){
    App& a=j.a;
    auto& t=a.travel;
    auto& c=a.camera;
    j.section("行走方式",("步行时按 "+prompt(a,Action::WalkMode)+" 切换").c_str());
    const char* const inputs[]={"键鼠行走","鼠标点地"};
    int selected=j.choices(inputs,int(t.clickWalk),2,61,int(Motif::Keys));
    if(selected>=0)t.clickWalk=selected==1;
    auto& lead=a.keys.label(Action::Lead);
    auto& orbit=a.keys.label(Action::Orbit);
    auto move=a.keys.directions(Action::Forward);
    if(t.clickWalk)j.note((lead+"点地行走，按住"+orbit+"环视。轻点"+orbit+"停止。").c_str(),jade);
    else{
        auto tip=t.dragLook?move+" 行走，按住"+orbit+"环视。":"按住"+lead+"或用 "+move+" 行走，松开即停。";
        j.note((tip+"按 "+a.keys.label(Action::Auto)+" 持续前行。").c_str(),jade);
    }
    trailheads(j);
    j.section("步速与视角",(prompt(a,Action::View)+"   切换人称").c_str());
    j.slider("步行速度",t.walkSpeed,1.1f,3.4f,.05f,"%.2f 米/秒");
    j.toggles("转向缓冲",t.assist,"显示中心点",t.centerDot);
    const char* const views[]={"第一人称","第三人称"};
    int v=j.choices(views,c.fly?-1:int(c.following()));
    if(v>=0)c.perspective(world,v==1);
    if(c.inspecting)j.slider("查看距离",c.inspectDistance,portraitMin,portraitMax,.05f,"%.2f 米");
    else if(c.following())j.slider("跟随距离",c.followDistance,followMin,followMax,.05f,"%.2f 米");
    else j.slider("垂直视野",c.fov,minFov,maxFov,1,"%.0f°");
    j.slider("鼠标灵敏度",t.sensitivity,.25f,2.5f,.05f,"%.2f 倍");
    if(!c.following())j.toggle("第一人称显示身体和影子",a.options.firstBody);
    j.section("自在漫游",(prompt(a,Action::Fast)+"   快走       "+prompt(a,Action::Slow)+"   慢走").c_str());
    bool inspect=!c.fly&&!c.boat.active()&&!c.traverse.controlling();
    int n=inspect?3:2;
    j.beginRow(n);
    if(j.option(c.tour?"结束游览":"自动游览",0,n,c.tour))c.toggleTour(world);
    if(j.option(c.fly?"落地步行":"自由飞行",1,n,c.fly&&!c.tour))c.toggleFlight(world);
    if(inspect&&j.option(c.inspecting?"返回行走":"查看猎装",2,n,c.inspecting)){
        c.inspect();a.menu=false;
    }
    if(j.action("恢复视角与步速")){
        t.walkSpeed=2.15f;t.sensitivity=1.f;t.centerDot=true;t.assist=true;
        c.inspecting=false;c.fov=defaultFov;c.followDistance=followDefault;
        a.options.firstBody=true;
    }
}
void renderPage(Journal& j,size_t tris){
    App& a=j.a;
    auto& o=a.options;
    char stats[96];
    if(a.fps>0)std::snprintf(stats,sizeof(stats),"%.0f FPS      %.1f 万三角形",a.fps,tris/10000.);
    else std::snprintf(stats,sizeof(stats),"%.1f 万三角形      OpenGL 4.1",tris/10000.);
    j.section("画质",stats);
    const char* const quality[]={"流畅","均衡","原生"};
    int q=j.choices(quality,int(o.quality));
    if(q>=0)o.quality=Quality(q);
    auto artKeys=a.keys.pair(Action::Photo,Action::Anime)+" / "+a.keys.pair(Action::Ink,Action::Oil);
    j.section("着色风格",(artKeys+"   切换画风").c_str());
    int style=j.choices(styles,o.style);
    if(style>=0){o.style=style;o.debug=0;}
    j.slider("光源偏角",o.sunAngle,-180,180,5,"%.0f°");
    j.slider("曝光",o.exposure,.55f,1.65f,.01f);
    auto& art=o.art[o.style];
    if(o.style==1||o.style==2){
        j.slider(o.style==1?"轮廓线":"笔锋",art.edges,0,2.15f,.05f);
        j.slider(o.style==1?"色阶强度":"墨色浓度",art.strength,0,1,.02f);
        j.slider(o.style==1?"明暗过渡":"湿墨晕染",art.softness,0,1,.02f);
        j.slider("空间层次",art.depth,0,1,.02f);
        if(o.style==2)j.slider("彩墨设色",o.inkTint,0,1,.02f);
    }else if(o.style==3){
        j.slider("笔触强度",art.strength,0,1,.02f);
        j.slider("笔触大小",art.softness,0,1,.02f);
        j.slider("颜料厚度",art.depth,0,1,.02f);
    }else{
        j.slider("天空补光",o.skyFill,.45f,1.8f,.03f);
        j.slider("景深强度",o.aperture,0,1,.02f);
        if(o.aperture>.001f)j.slider("对焦距离",o.focus,.65f,21.f,.05f,"%.2f 米");
        if(o.quality!=Quality::Fast)j.toggle("时域抗锯齿",o.temporal);
    }
    j.toggles("实时阴影",o.shadow,"水面倒影",o.reflection);
    j.toggles("接触阴影",o.ao,"背面外扩",o.outline);
    j.section("管线缓冲区",(prompt(a,Action::Debug)+"   切换缓冲区").c_str());
    int buffer=j.choices(buffers,o.debug,4,47);
    if(buffer>=0)o.debug=buffer;
    if(j.action("恢复渲染默认值")){
        auto air=o.air;float strike=o.bellStrike;
        bool first=o.firstBody;
        o=Options{};o.air=air;o.bellStrike=strike;o.firstBody=first;
    }
}
void mapPage(Journal& j,const World& world){
    App& a=j.a;
    auto& guide=a.guide;
    if(a.clearMapPin){guide.clear();a.clearMapPin=false;}
    // Order highlights by their screen X, from south to north on the plan.
    static const auto order=[]{
        std::array<int,highlights.size()+peakMarks.size()> ids{};
        for(size_t i=0;i<ids.size();++i)ids[i]=int(i);
        std::sort(ids.begin(),ids.end(),[](int l,int r){
            vec3 a=mapSite(l).point,b=mapSite(r).point;
            return a.z!=b.z?a.z>b.z:a.x<b.x;
        });
        return ids;
    }();
    int initial=0;
    for(size_t i=0;i<order.size();++i)
        if(guide.pin.title==mapSite(order[i]).title)initial=int(i);
    j.beginRow(int(order.size()),initial);
    int focus=j.selected&&j.nav.navigating?order[j.focus.column]:-1;
    j.section("枕河镇",focus>=0?"左右选择，确认标记":street(a.camera,world));
    if(focus>=0&&j.nav.confirm){
        auto& site=mapSite(focus);
        if(guide.pin.title==site.title)guide.clear();
        else guide.set(site);
    }
    Box map=j.box(j.width*planHeight/planWidth);
    townMap(a,world,false,j.u,j.width*j.u,focus);
    if(focus>=0){
        if(map.h*j.u>GetWindowHeight()-5*j.u){
            float y=(mapSite(focus).point.x-planWest)*map.w/planWidth;
            map.p.y+=std::clamp(y-52,0.f,map.h-104)*j.u;
            map.h=104;
        }
        j.track(map);
    }
    auto b=j.box(28);
    int i=0;
    auto legend=[&](const char* label,ImU32 color){
        float x=b.w*i++*.184f;
        diamond(j.dl,b.at(x+7,14),5.5f*j.u,color);
        b.text(label,x+22,14,17,muted);
    };
    legend("门",gold);legend("河埠",IM_COL32(134,221,251,255));legend("游览点",cyan);
    legend("楼台",IM_COL32(250,150,108,255));
    b.text((prompt(a,Action::ClearPin)+"清除标记").c_str(),b.w,14,16,muted,1,nullptr,160);
    j.space(b.h);
    char count[48];std::snprintf(count,sizeof(count),"已到访    %d / %d",guide.count(),int(highlights.size()));
    j.section("栖云峰","标记登山路线");
    j.beginRow(2);
    for(int i=0;i<2;++i){
        const auto& site=peakMarks[i];
        bool active=guide.pin.title==site.title;
        if(j.option(site.title,i,2,active,48,int(i==0?Motif::Climb:Motif::Crag))){
            if(active)guide.clear();
            else guide.set(site);
        }
        if(!j.nav.navigating&&IsItemHovered())SetTooltip("%s",site.way);
    }
    j.section("漫游手记",count);
    for(int i=0;i<int(highlights.size());++i){
        if(i%4==0)j.beginRow(4);
        const auto& site=highlights[i];
        bool active=guide.pin.title==site.title;
        if(j.option(site.title,i%4,4,active,46,-1,false,nullptr,guide.seen[i])){
            if(active)guide.clear();
            else guide.set(site);
        }
        if(!j.nav.navigating&&IsItemHovered())SetTooltip("%s",site.way);
    }
    const char* tip="点选地图或手记标记目的地，在街上跟随指引。";
    for(int i:order)if(guide.pin.title==mapSite(i).title)tip=mapSite(i).way;
    j.note(tip,jade);
    j.beginRow(2);j.toggleAt(("随身地图    "+prompt(a,Action::Map)).c_str(),a.minimap,0,2);
    if(j.option("清除标记",1,2,false))guide.clear();
    j.section("移步换景",(prompt(a,Action::NextView)+"   下一景").c_str());
    for(int i=0;i<int(views.size());++i){
        if(i%3==0)j.beginRow(3);
        bool here=glm::distance(a.camera.eye,views[i].eye)<.45f;
        if(j.option(views[i].name,i%3,3,here&&!a.camera.tour)){
            a.landmark=i;a.camera.jump(i);a.options.debug=0;
        }
    }
    if(j.action(("保存纯画面    "+prompt(a,Action::Shot)).c_str()))a.save=true;
}
void inputPage(Journal& j){
    auto& a=j.a;
    auto& t=a.travel;
    auto& section=a.panel.bindings;
    const char* const tabs[]={"偏好设置","键鼠图解","手柄图解","自定键位"};
    int pick=j.choices(tabs,section);
    if(pick>=0&&pick!=section){section=pick;SetScrollY(0);}
    if(section==3){bindingPage(j);return;}
    if(section==0){
        auto zoomKeys=a.keys.pair(Action::Smaller,Action::Bigger)+"   缩放      "+a.keys.label(Action::ResetSize)+"   复位";
        j.section("界面大小",zoomKeys.c_str());
        const char* const scale[]={"紧凑  90%","标准  100%","大  115%","特大  130%"};
        int zoom=j.choices(scale,a.panel.zoom);
        if(zoom>=0)a.zoomUI(zoom);
        bool full=a.fullscreen;
        j.toggles("操作提示",t.hints,("全屏显示    "+prompt(a,Action::Fullscreen)).c_str(),full);
        if(full!=a.fullscreen)a.toggleFullscreen=true;
        j.section("鼠标操作",t.clickWalk?"点地模式":"键鼠模式");
        auto& orbit=a.keys.label(Action::Orbit);
        if(t.clickWalk)j.note((a.keys.label(Action::Lead)+"选择地面，"+orbit+"拖动环视，轻点"+orbit+"停止。步行时按 "+a.keys.label(Action::WalkMode)+" 切换。").c_str());
        else j.toggle(("显示指针，按住"+orbit+"环视").c_str(),t.dragLook);
        j.toggle("反转上下视角",t.invertY);
        j.section("手柄",a.padConnected?"手柄已连接":"等待连接");
        j.toggle("允许手柄控制",t.padEnabled);
        j.slider("摇杆灵敏度",t.padSensitivity,.35f,2.4f,.05f,"%.2f 倍");
        if(j.action("恢复偏好默认值")){
            t=Travel{};a.zoomUI(1);
        }
        return;
    }
    bool pad=section==2;
    j.section(pad?"手柄操作":"键盘与鼠标",pad?
              (a.padConnected?"手柄已连接":"等待连接"):(t.clickWalk?"点地模式":"键鼠模式"));
    Box drawing=j.box(224);
    // Leave a real scroll margin after rounding to whole framebuffer pixels.
    float fit=std::min(1.f,(GetWindowHeight()/j.u-16)/drawing.h);
    drawing.p.x+=drawing.w*j.u*(1-fit)*.5f;
    drawing.u*=fit;
    j.beginRow();
    if(j.nav.navigating&&j.selected){
        j.track(drawing);
        focusCorners(drawing,brass);
    }
    if(a.keys.defaultFor(pad))inputDiagram(drawing,pad,t.clickWalk,t.dragLook);
    else customDiagram(drawing,pad,a.keys);
    j.space(drawing.h*fit);
    auto key=[&](Action id)->const std::string&{return a.keys.label(id,pad);};
    j.section("攀爬与滑翔",("攀爬途中按 "+key(Action::ClimbAuto)+" 自动上攀").c_str());
    Box steps=j.box(86);
    j.beginRow();
    movementDiagram(steps,pad,a.keys);
    if(j.nav.navigating&&j.selected){j.track(steps);focusCorners(steps,brass);}
    j.space(steps.h);
    j.section("操作一览");
    auto guide=[&](const char* title,const std::string& keys){
        auto b=j.box(34);
        j.beginRow();
        if(j.selected&&j.nav.navigating){
            j.track(b);
            j.dl->AddRectFilled(b.p,b.end(),IM_COL32(65,107,99,178),3*j.u);
            b.stroke(0,0,0,34,brass,2);
        }
        b.text(title,12,17,19,brass,0,nullptr,b.w*.41f-16);
        b.text(keys.c_str(),b.w-12,17,19,ivory,1,nullptr,b.w*.59f-16);
        b.stroke(0,34,b.w,34,lineInk);
        j.space(34);
    };
    using A=Action;
    auto pair=[&](A x,A y){return a.keys.pair(x,y,pad);};
    auto axes=[&](A x){return a.keys.directions(x,pad);};
    guide("行走",pad||t.dragLook?axes(A::Forward):axes(A::Forward)+"   或 "+(t.clickWalk?"点按":"按住")+key(A::Lead));
    guide("环视",pad?axes(A::LookUp):((t.clickWalk||t.dragLook?key(A::Orbit)+"拖动":"鼠标")+" 或 "+axes(A::LookUp)));
    guide("快走 / 慢走",pair(A::Fast,A::Slow));
    guide("持续前行 / 停止",pair(A::Auto,A::Back));
    if(!pad)guide("点地行走 / 停步",key(A::WalkMode)+"   /   轻点"+key(A::Orbit));
    guide("抓住 / 松手",key(A::Grip));
    guide("攀爬移动",axes(A::ClimbUp));
    guide("自动上攀 / 停止",key(A::ClimbAuto));
    bool coupled=pad&&a.keys.first(A::Interact,pad)&&a.keys.first(A::Jump,pad)==a.keys.first(A::Interact,pad);
    guide("跳跃 / 蹬墙跳离",pair(A::Jump,A::Kick)+(coupled?"    地面优先互动":""));
    guide("开伞 / 收伞",pair(A::Deploy,A::Fold));
    guide("滑翔转向",pair(A::BankLeft,A::BankRight));
    guide("俯冲 / 减速",pair(A::Dive,A::Flare));
    guide("涉水 / 游泳",axes(A::SwimUp));
    guide("快游 / 划水",pair(A::Fast,A::Stroke));
    guide("踩水恢复耐力","停止移动");
    guide("攀上岸","靠近石岸按 "+key(A::Grip));
    guide("开门 / 登船",key(A::Interact));
    guide("切换视角",key(A::View));
    guide("拉近 / 拉远 / 复位",pair(A::Closer,A::Farther)+" / "+key(A::Center));
    guide("划桨 / 制动",pair(A::Paddle,A::Brake));
    guide("转向 / 靠岸",pair(A::Port,A::Starboard)+"    /    "+key(A::Dock));
    guide("起飞 / 落地",key(A::Flight)+"   升降 "+pair(A::Rise,A::Lower));
    guide("查看猎装",key(A::Inspect));
    guide("换季 / 天气",pair(A::Season,A::Weather));
    guide("随身地图",key(A::Map));
    guide("打开面板 / 返回",pair(A::Menu,A::Back));
    guide("面板翻页 / 确认",pair(A::PrevPage,A::NextPage)+"    /    "+key(A::Confirm));
    guide("选择 / 调整",axes(A::MenuUp));
    if(!pad||a.keys.first(A::Pause,true))guide("时间暂停 / 继续",key(A::Pause));
    if(!pad||a.keys.first(A::Hud,true)||a.keys.first(A::Shot,true))guide("隐藏界面 / 截图",pair(A::Hud,A::Shot));
    if(!pad||a.keys.first(A::Tour,true)||a.keys.first(A::Home,true))guide("自动游览 / 回到长街",pair(A::Tour,A::Home));
    if(!pad)guide("全屏 / 退出游戏",pair(A::Fullscreen,A::Back));
}
