// Record inputs through the same window callbacks as the tests. Neither
// the operating system's input queue nor the player's preferences are used.
struct InputFrames {
    GLFWwindow* win;
    App& a;
    Renderer& renderer;
    Controls& controls;
    World& w;
    int width=0,height=0;
    std::vector<unsigned char> rgb;
    InputFrames(GLFWwindow* window,App& state,Renderer& view,Controls& input,World& world)
        : win(window),a(state),renderer(view),controls(input),w(world){
#ifdef _WIN32
        _setmode(_fileno(stdout),_O_BINARY);
#endif
        glfwGetFramebufferSize(win,&width,&height);
        rgb.resize(size_t(width)*height*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadBuffer(GL_BACK);
        a.options.quality=Quality::Native;
        a.clock.daySeconds=1600;
    }
    std::array<bool,GLFW_KEY_LAST+1> down{};
    void hold(int key,bool held){
        if(held==down[key])return;
        _glfwInputKey(win,key,glfwGetKeyScancode(key),held?GLFW_PRESS:GLFW_RELEASE,0);
        down[key]=held;
    }
    void write(){
        auto& c=a.camera;
        int offset=0;
        if(a.menu){
            MenuLayout sheet(float(width),float(height),a.panel.zoom);
            offset=int(std::round((width-sheet.corner.x)*.5f));
        }
        renderer.draw(c,a.clock,a.options,a.time,width,height,offset);
        if(a.route.active())renderer.destination(a.route.goal(),a.time);
        drawUI(a,w,renderer.triangles());
        controls.syncCursor(win,a);
        glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
        require(glGetError()==GL_NO_ERROR,"OpenGL film");
        require(std::fwrite(rgb.data(),1,rgb.size(),stdout)==rgb.size(),"video pipe closed");
    }
};
void controlReel(GLFWwindow* win,App& a,World& w,Renderer& renderer,Controls& controls,int rate){
    InputFrames frames(win,a,renderer,controls,w);
    auto& c=a.camera;
    c.perspective(w,true);c.yaw=c.bodyYaw=0;c.pitch=-9;
    ++c.relocation;
    int width=frames.width,height=frames.height;
    auto key=[&](int k){
        for(int action:{GLFW_PRESS,GLFW_RELEASE})_glfwInputKey(win,k,glfwGetKeyScancode(k),action,0);
    };
    auto button=[&](int id,int action){_glfwInputMouseClick(win,id,action,0);};
    auto aim=[&](float yaw,float pitch){
        double x,y;glfwGetCursorPos(win,&x,&y);
        _glfwInputCursorPos(win,x+(yaw-c.yaw)/.06f,y+(c.pitch-pitch)/.06f);
    };
    auto ground=[&](vec2 point){
        vec3 goal(point.x,w.footing(point,c.feet().y),point.y);
        vec2 uv=renderer.project(goal);
        vec3 hit{};
        if(!renderer.groundHit(uv,hit)||glm::distance(hit,goal)>.28f){
            std::cerr<<"Blocked target "<<point.x<<", "<<point.y<<" by "<<hit.x<<" "<<hit.y<<" "<<hit.z<<"\n";
            throw std::runtime_error("occluded film target");
        }
        _glfwInputCursorPos(win,uv.x*width,uv.y*height);
        button(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
        button(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
    };
    constexpr int length=46;
    bool lookingRight=false;
    vec3 beforeWalk{};
    float dt=1.f/rate;
    for(int i=0;i<length*rate;++i){
        float t=float(i)/rate;
        auto at=[&](float atTime){return i==int(std::round(atTime*rate));};
        if(at(.40f)){key(GLFW_KEY_X);a.notify("X    持续前行");}
        if(at(2.55f))key(GLFW_KEY_X);
        if(at(3))key(GLFW_KEY_TAB);
        if(at(4))key(GLFW_KEY_RIGHT);
        if(at(4.65f))key(GLFW_KEY_ENTER);
        if(at(5.55f))key(GLFW_KEY_EQUAL);
        if(at(6.96f))key(GLFW_KEY_0);
        if(at(7.36f))key(GLFW_KEY_TAB);
        if(at(7.8f)){ground({5.15f,8.31f});a.notify("左键    点地行走");}
        if(at(11.45f))ground({6.12f,.06f});
        if(at(14.2f)){button(GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS);a.notify("右键拖动    环视");}
        if(t>14.26f&&t<16.31f){
            float s=glm::smoothstep(14.31f,16.24f,t);
            aim(-90*s,-9+4*s);
        }
        if(at(16.36f))button(GLFW_MOUSE_BUTTON_RIGHT,GLFW_RELEASE);
        if(at(16.94f))ground({.4f,0});
        if(at(19.74f)){
            connected=true;
            gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]=-1;
            gamepad.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]=-1;
        }
        auto& pad=gamepad.buttons;
        pad[GLFW_GAMEPAD_BUTTON_START]=at(20.38f);
        pad[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER]=at(20.98f)||at(21.55f)||at(22.52f);
        pad[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT]=at(23.14f)||at(24.65f);
        pad[GLFW_GAMEPAD_BUTTON_A]=at(23.34f)||at(24.85f);
        pad[GLFW_GAMEPAD_BUTTON_B]=at(26.69f);
        gamepad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]=-glm::smoothstep(26.92f,27.55f,t)*
                                                (1-glm::smoothstep(28.98f,29.52f,t));
        gamepad.axes[GLFW_GAMEPAD_AXIS_RIGHT_X]=.9f*glm::smoothstep(28.52f,29.15f,t)*
                                                (1-glm::smoothstep(29.55f,29.95f,t));
        if(at(29.95f))require(!a.menu&&c.eye.x<-3.f,"gamepad did not reach other bank");
        // Reassign W, inspect the proposed exchange, undo it and add I as
        // a second forward binding. Every click lands on a real UI item.
        if(at(30.30f))key(GLFW_KEY_TAB);
        auto click=[&](float end,const char* label){
            if(at(end-.32f)){
                require(rects.count(label)!=0,"film button unavailable");
                vec2 hit=rects.at(label).center();
                _glfwInputCursorPos(win,hit.x,hit.y);
            }
            if(at(end-.095f))button(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
            if(at(end))button(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
        };
        click(31.31f,"自定键位");
        click(32.98f,"bind.forward.0");
        if(at(34.45f))key(GLFW_KEY_S);
        if(at(36.37f))key(GLFW_KEY_ENTER);
        click(37.80f,"撤销上次");
        click(38.85f,"bind.forward.1");
        if(at(39.93f))key(GLFW_KEY_I);
        if(at(41.03f))key(GLFW_KEY_TAB);
        // Turn from the stone railing to face along the bridge before
        // testing the new key. The rail should still block a direct walk.
        bool turn=t>41.18f&&t<43.23f&&c.yaw<90.f;
        if(turn!=lookingRight){
            _glfwInputKey(win,GLFW_KEY_RIGHT,glfwGetKeyScancode(GLFW_KEY_RIGHT),turn?GLFW_PRESS:GLFW_RELEASE,0);
            lookingRight=turn;
        }
        if(at(43.32f)){
            beforeWalk=c.eye;
            _glfwInputKey(win,GLFW_KEY_I,glfwGetKeyScancode(GLFW_KEY_I),GLFW_PRESS,0);
            a.notify("I    前行");
        }
        if(at(45.23f))_glfwInputKey(win,GLFW_KEY_I,glfwGetKeyScancode(GLFW_KEY_I),GLFW_RELEASE,0);
        controls.update(win,a,w,dt,&renderer);
        a.clock.tick(dt);a.options.air.tick(dt);a.time+=dt;a.noticeLife-=dt;
        if(at(6.35f))require(a.menu&&a.panel.zoom==2&&a.travel.clickWalk,"film menu zoom");
        if(at(11.3f))require(std::abs(c.eye.z-8.31f)<.24f,"first film destination");
        if(at(16.82f))require(std::abs(c.eye.z)<.27f,"second film destination");
        if(at(20.24f))require(std::abs(c.eye.x-.4f)<.31f,"bridge film destination");
        if(at(25.87f))require(a.menu&&a.page==5&&a.panel.bindings==2&&a.padActive,"film diagram");
        if(at(33.34f))require(a.menu&&a.editor.phase==BindingEditor::Listen,"film keyboard slot");
        if(at(35.4f))require(a.editor.phase==BindingEditor::Conflict,"film exchange preview");
        if(at(37.2f))require(a.keys.first(Action::Backward,false)=='W',"film exchange failed");
        if(at(38.26f))require(a.keys.defaultFor(false),"film undo failed");
        if(at(40.69f))require(a.keys.get(Action::Forward,1)=='I',"film alternative missing");
        frames.write();
    }
    require(!a.menu&&glm::distance(beforeWalk,c.eye)>1.f,"alternate forward key did not move");
}

// A single continuous ride. Inputs, hull forces, the berth test and the
// whole stand-up animation all run at the actual recording rate.
void rowingReel(GLFWwindow* win,App& a,World& w,Renderer& renderer,Controls& controls,int rate){
    InputFrames frames(win,a,renderer,controls,w);
    auto& c=a.camera;
    auto& b=c.boat;
    c.perspective(w,true);
    vec2 shore=piers[6].shore();
    c.eye={shore.x,eyeHeight+w.floorAt(shore,ground(shore)),shore.y};
    c.bodyYaw=-90;c.yaw=31;c.pitch=-10;c.followDistance=2.62f;
    ++c.relocation;
    a.clock.hour=16.92f;
    float dt=1.f/rate,orbit=0;
    float coast=0;
    bool arrival=false;
    for(int i=0;i<22*rate;++i){
        float t=float(i)/rate;
        auto at=[&](float s){return i==int(std::round(s*rate));};
        auto ease=[&](float l,float r){return glm::smoothstep(l,r,t);};
        bool land=!arrival&&b.state==Canoe::Paddling&&b.center.y<10.30f;
        arrival|=land;
        frames.hold(GLFW_KEY_E,at(.70f)||land);
        frames.hold(GLFW_KEY_W,!arrival&&((t>=2.45f&&t<5.95f)||(t>=7.95f&&t<10.45f)||t>=11.85f));
        frames.hold(GLFW_KEY_S,t>=10.45f&&t<11.f);
        // Brief key taps followed by coasting into the new heading.
        float endpoint=b.yaw+b.turnRate/(2.95f+.43f*std::abs(b.speed));
        float steer=t>=3.8f&&t<4.1f&&endpoint>-7.4f?-1.f:
                    t>=7.95f&&t<8.34f&&endpoint<-2.f?1.f:0.f;
        if(t>10.72f&&!arrival&&b.state==Canoe::Paddling){
            float aim=glm::degrees(atan2f(-.85f-b.center.x,std::max(4.f,b.center.y-10.25f)));
            if(std::abs(aim-endpoint)>3.8f)steer=glm::sign(aim-endpoint);
        }
        frames.hold(GLFW_KEY_A,steer<0);frames.hold(GLFW_KEY_D,steer>0);
        if(at(2.45f))a.notify("W    划船");
        if(at(5.95f)){coast=b.center.y;a.notify("松开 W    滑行");}
        if(at(7.9f))require(coast-b.center.y>1.4f&&b.speed>.12f&&b.speed<.72f,"coasting distance");
        if(at(10.45f))a.notify("S    反向压桨制动");
        if(at(11.48f))require(std::abs(b.speed)<.16f,"braking failed");
        if(land)a.notify("E    靠岸");
        controls.update(win,a,w,dt,&renderer);
        if(land)require(b.state==Canoe::Landing&&b.destination==4,"missed west berth");
        // Only the offset of the viewer changes. Heading is still the
        // physical result of the two steering keys, even in profile.
        float look=-43*ease(3.7f,6.88f)+57*ease(7.54f,11.74f)-77*ease(13.5f,17.76f);
        c.yaw+=look-orbit;orbit=look;
        c.pitch=-10+7*ease(2.5f,5.7f)-5*ease(11.6f,15.92f);
        c.followDistance=2.62f+.85f*ease(2.4f,4.f)-.98f*ease(5.9f,8.4f)+.43f*ease(17.88f,20.92f);
        a.clock.tick(dt);a.options.air.tick(dt);a.time+=dt;a.noticeLife-=dt;
        frames.write();
    }
    require(arrival&&!b.active()&&glm::distance(vec2(c.eye.x,c.eye.z),piers[4].shore())<.04f,"failed to disembark");
}

// Side views of the live collision response and foot placements. There
// are just two edits, onto the hillside and then to the start of the crag.
// Neither the skinning matrices nor the step phase are driven by the film.
void footworkReel(GLFWwindow* win,App& a,World& w,Renderer& renderer,Controls& controls,int rate){
    InputFrames frames(win,a,renderer,controls,w);
    auto& c=a.camera;
    float dt=1.f/rate;
    a.hud=false;
    auto take=[&](vec2 point,float floor,float view,float face){
        c.jump(startView);
        c.eye=vec3(point.x,floor+eyeHeight,point.y);
        c.traverse.perched=!ordinaryFoot(w,point,floor);
        c.perspective(w,true);
        c.yaw=view;c.bodyYaw=face;c.pitch=-12;c.followDistance=2.94f;c.fov=defaultFov;
    };
    vec3 stopped{};
    for(int i=0;i<26*rate;++i){
        float t=float(i)/rate;
        auto during=[&](float start,float end){return t>=start&&t<end;};
        if(i==0){
            take({5.08f,18.80f},lane,45,90);
            a.clock.hour=16.5f;
        }
        if(i==5*rate){
            vec2 base{-26.574f,-29.68f};
            take(base,w.terrainAt(base),180.0375f,-89.9625f);
            a.clock.hour=13.05f;
        }
        if(i==20*rate){
            peakTrip(c,false);
            c.perspective(w,true);
            c.fov=63;c.followDistance=3.02f;
            a.clock.hour=15.7f;
        }
        frames.hold(GLFW_KEY_W,during(.32f,1.92f)||during(2.31f,2.73f)||during(3.23f,4.45f)||
                              during(20.2f,22.41f)||during(24.67f,25.80f));
        frames.hold(GLFW_KEY_D,during(.32f,1.92f)||during(5.24f,12.49f)||during(23.93f,24.64f));
        frames.hold(GLFW_KEY_A,during(2.82f,4.45f)||during(13.18f,19.56f)||during(22.41f,23.18f));
        frames.hold(GLFW_KEY_LEFT_SHIFT,during(.31f,1.92f)||during(2.29f,4.31f)||during(6.52f,12.29f)||
                                          during(13.85f,19.14f));
        frames.hold(GLFW_KEY_Z,during(20.24f,21.15f));
        controls.update(win,a,w,dt,&renderer);
        if(i==int(1.54f*rate))stopped=c.eye;
        if(i==int(1.9f*rate))require(c.eye.x>6&&glm::distance(stopped,c.eye)<.025f,"wall approach failed");
        if(i==int(4.91f*rate))require(c.eye.z<stopped.z-1.1f,"cannot slide around the column");
        if(i==int(12.95f*rate))require(c.eye.x<-34&&!c.traverse.flying(),"uphill footwork");
        if(i==int(19.95f*rate))require(c.eye.x>-29&&!c.traverse.flying(),"downhill footwork");
        if(t>21.75f)require(c.traverse.climbing(),"wall support lost while changing direction");
        a.clock.tick(dt);a.options.air.tick(dt);a.time+=dt;
        frames.write();
    }
}
