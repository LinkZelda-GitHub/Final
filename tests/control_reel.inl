// Record inputs through the same window callbacks as the tests. Neither
// the operating system's input queue nor the player's preferences are used.
void controlReel(GLFWwindow* win,App& a,World& w,Renderer& renderer,Controls& controls,int rate){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    auto& c=a.camera;
    c.perspective(w,true);c.yaw=c.bodyYaw=0;c.pitch=-9;
    ++c.relocation;
    int width,height;glfwGetFramebufferSize(win,&width,&height);
    std::vector<unsigned char> rgb(size_t(width)*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadBuffer(GL_BACK);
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
    constexpr int length=30;
    float dt=1.f/rate;
    a.options.quality=Quality::Native;
    a.clock.daySeconds=1600;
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
        controls.update(win,a,w,dt,&renderer);
        a.clock.tick(dt);a.options.air.tick(dt);a.time+=dt;a.noticeLife-=dt;
        if(at(6.35f))require(a.menu&&a.panel.zoom==2&&a.travel.clickWalk,"film menu zoom");
        if(at(11.3f))require(std::abs(c.eye.z-8.31f)<.24f,"first film destination");
        if(at(16.82f))require(std::abs(c.eye.z)<.27f,"second film destination");
        if(at(20.24f))require(std::abs(c.eye.x-.4f)<.31f,"bridge film destination");
        if(at(25.87f))require(a.menu&&a.page==5&&a.panel.bindings==2&&a.padActive,"film diagram");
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
    require(!a.menu&&c.eye.x<-3.f,"gamepad did not reach other bank");
}
