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
    j.section("四时流转","T   切换季节");
    int change=j.choices(seasons,int(c.seasonTarget),4,92,int(Motif::Spring),true);
    if(change>=0)c.choose(change);
    j.toggle("自动换季",c.cycle);
    if(c.cycle){
        float days=float(c.daysPerSeason);
        if(j.slider("每季时长",days,1,90,1,"%.0f 天")){
            c.daysPerSeason=int(days);c.daysElapsed=0;
        }
    }
    j.pairText("空格   暂停或继续","[   ]   调整时间");
}
void weatherPage(Journal& j){
    auto& o=j.a.options;
    auto& air=o.air;
    j.section("天气","B   切换天气");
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
void journeyPage(Journal& j,const World& world){
    App& a=j.a;
    auto& t=a.travel;
    auto& c=a.camera;
    j.section("行走方式","步行时按 Q 切换");
    const char* const inputs[]={"键鼠行走","鼠标点地"};
    int selected=j.choices(inputs,int(t.clickWalk),2,61,int(Motif::Keys));
    if(selected>=0)t.clickWalk=selected==1;
    if(t.clickWalk)j.note("左键点地行走，按住右键环视。轻点右键停止。",jade);
    else if(t.dragLook)j.note("WASD 行走，按住右键环视。按 X 持续前行。",jade);
    else j.note("按住鼠标左键或用 WASD 行走，松开即停。按 X 持续前行。",jade);
    j.slider("步行速度",t.walkSpeed,1.1f,3.4f,.05f,"%.2f 米/秒");
    j.toggles("转向缓冲",t.assist,"显示中心点",t.centerDot);
    j.section("行走视角","P   切换人称");
    const char* const views[]={"第一人称","第三人称"};
    int v=j.choices(views,c.fly?-1:int(c.following()));
    if(v>=0)c.perspective(world,v==1);
    if(c.inspecting)j.slider("查看距离",c.inspectDistance,portraitMin,portraitMax,.05f,"%.2f 米");
    else if(c.following())j.slider("跟随距离",c.followDistance,followMin,followMax,.05f,"%.2f 米");
    else j.slider("垂直视野",c.fov,minFov,maxFov,1,"%.0f°");
    j.slider("鼠标灵敏度",t.sensitivity,.25f,2.5f,.05f,"%.2f 倍");
    if(!c.following())j.toggle("第一人称显示身体和影子",a.options.firstBody);
    j.section("自在漫游","Shift   快走       Ctrl   慢走");
    bool inspect=!c.fly&&!c.boat.active();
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
    j.section("着色风格","1 - 4   切换画风");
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
    j.section("管线缓冲区","G   切换缓冲区");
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
    // Order highlights by their screen X, from south to north on the plan.
    static const auto order=[]{
        std::array<int,highlights.size()> ids{};
        for(size_t i=0;i<ids.size();++i)ids[i]=int(i);
        std::sort(ids.begin(),ids.end(),[](int l,int r){return highlights[l].point.z>highlights[r].point.z;});
        return ids;
    }();
    int initial=0;
    for(size_t i=0;i<order.size();++i)
        if(guide.pin.title==highlights[order[i]].title)initial=int(i);
    j.beginRow(int(order.size()),initial);
    int focus=j.selected&&j.nav.navigating?order[j.focus.column]:-1;
    j.section("枕河镇",focus>=0?"左右选择，确认标记":street(a.camera,world));
    if(focus>=0&&j.nav.confirm){
        auto& site=highlights[focus];
        if(guide.pin.title==site.title)guide.clear();
        else guide.set(site);
    }
    Box map=j.box(j.width*62/140);
    townMap(a,world,false,j.u,j.width*j.u,focus);
    if(focus>=0){
        if(map.h*j.u>GetWindowHeight()-5*j.u){
            float y=(38.f+highlights[focus].point.x)*map.w/140;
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
    b.text("右键清除标记",b.w,14,16,muted,1);
    j.space(b.h);
    char count[48];std::snprintf(count,sizeof(count),"已到访    %d / %d",guide.count(),int(highlights.size()));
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
    for(auto& site:highlights)if(guide.pin.title==site.title)tip=site.way;
    j.note(tip,jade);
    j.beginRow(2);j.toggleAt("随身地图    M",a.minimap,0,2);
    if(j.option("清除标记",1,2,false))guide.clear();
    j.section("移步换景","V   下一景");
    for(int i=0;i<int(views.size());++i){
        if(i%3==0)j.beginRow(3);
        bool here=glm::distance(a.camera.eye,views[i].eye)<.45f;
        if(j.option(views[i].name,i%3,3,here&&!a.camera.tour)){
            a.landmark=i;a.camera.jump(i);a.options.debug=0;
        }
    }
    if(j.action("保存纯画面    F12"))a.save=true;
}
void inputPage(Journal& j){
    auto& a=j.a;
    auto& t=a.travel;
    auto& section=a.panel.bindings;
    const char* const tabs[]={"偏好设置","键鼠图解","手柄图解"};
    int pick=j.choices(tabs,section);
    if(pick>=0&&pick!=section){section=pick;SetScrollY(0);}
    if(section==0){
        j.section("界面大小","-  /  +   缩放      0   复位");
        const char* const scale[]={"紧凑  90%","标准  100%","大  115%","特大  130%"};
        int zoom=j.choices(scale,a.panel.zoom);
        if(zoom>=0)a.zoomUI(zoom);
        bool full=a.fullscreen;
        j.toggles("操作提示",t.hints,"全屏显示    F11",full);
        if(full!=a.fullscreen)a.toggleFullscreen=true;
        j.section("鼠标操作",t.clickWalk?"点地模式":"键鼠模式");
        if(t.clickWalk)j.note("左键选择地面，右键拖动环视，轻点右键停止。步行时按 Q 切换。");
        else j.toggle("显示指针，按住右键环视",t.dragLook);
        j.toggle("反转上下视角",t.invertY);
        j.section("手柄",a.padConnected?"手柄已连接":"等待连接");
        j.toggle("允许手柄控制",t.padEnabled);
        j.slider("摇杆灵敏度",t.padSensitivity,.35f,2.4f,.05f,"%.2f 倍");
        if(j.action("恢复操控默认值")){
            t=Travel{};a.zoomUI(1);
        }
        return;
    }
    bool pad=section==2;
    j.section(pad?"手柄操作":"键盘与鼠标",pad?
              (a.padConnected?"手柄已连接":"等待连接"):(t.clickWalk?"点地模式":"键鼠模式"));
    Box drawing=j.box(224);
    float fit=std::min(1.f,(GetWindowHeight()/j.u-8)/drawing.h);
    drawing.p.x+=drawing.w*j.u*(1-fit)*.5f;
    drawing.u*=fit;
    j.beginRow();
    if(j.nav.navigating&&j.selected){
        j.track(drawing);
        focusCorners(drawing,brass);
    }
    inputDiagram(drawing,pad,t.clickWalk,t.dragLook);
    j.space(drawing.h*fit);
    j.section("操作一览");
    auto guide=[&](const char* title,const char* keys,const char* gamepad){
        auto b=j.box(34);
        j.beginRow();
        if(j.selected&&j.nav.navigating){
            j.track(b);
            j.dl->AddRectFilled(b.p,b.end(),IM_COL32(65,107,99,178),3*j.u);
            b.stroke(0,0,0,34,brass,2);
        }
        b.text(title,12,17,19,brass,0,nullptr,b.w*.41f-16);
        b.text(pad?gamepad:keys,b.w-12,17,19,ivory,1,nullptr,b.w*.59f-16);
        b.stroke(0,34,b.w,34,lineInk);
        j.space(34);
    };
    guide("行走",t.clickWalk?"左键点地   或 WASD":t.dragLook?"WASD":"按住左键   或 WASD","左摇杆");
    guide("环视",t.clickWalk||t.dragLook?"右键拖动或方向键":"鼠标或方向键","右摇杆");
    guide("快走 / 慢走","Shift  /  Ctrl","RT  /  LT");
    guide("持续前行 / 停止","X   /   X 或 Esc","X   /   X 或 B");
    if(!pad)guide("点地行走 / 停步","Q   /   轻点右键","");
    guide("开门 / 登船 / 靠岸","E","A");
    guide("切换视角","P","Y");
    guide("缩放 / 复位","滚轮  /  中键","LB、RB  /  右摇杆按下");
    guide("划船","W、S 划行   A、D 转向","左摇杆");
    guide("飞行 / 落地","F   升降 E、Q","方向键上    升降 A、B");
    guide("查看猎装","J","方向键下");
    guide("换季 / 天气","T  /  B","方向键左 / 右");
    guide("随身地图","M","Back");
    guide("打开面板 / 返回","Tab   /   Tab 或 Esc","Start   /   B 或 Start");
    guide("面板翻页 / 确认","Q、E    /    Enter","LB、RB    /    A");
    guide("选择 / 调整","方向键    Home、End 跳转","方向键或左摇杆");
    if(!pad){
        guide("隐藏界面 / 截图","H   /   F12","");
        guide("自动游览 / 回到长街","C   /   R","");
        guide("全屏 / 退出游戏","F11   /   Esc","");
    }
}
