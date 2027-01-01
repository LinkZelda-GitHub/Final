// Only the cuts set the feet. At the window the orbit stays independent
// of the actor's bearing. At the landing let the boat carry the view.
void postureReel(GLFWwindow* win,App& a,World& w,Renderer& renderer,Controls& controls,int rate){
    InputFrames frames(win,a,renderer,controls,w);
    auto& c=a.camera;
    float dt=1.f/rate;
    a.hud=false;
    auto start=[&](vec3 foot,float yaw,float pitch,float face,float range){
        c.jump(startView);
        c.perspective(w,true);
        c.eye=foot+up(eyeHeight);
        c.yaw=yaw;c.bodyYaw=face;c.pitch=pitch;
        c.fov=68;c.followDistance=range;
    };
    vec3 paused{};
    for(int i=0;i<52*rate;++i){
        float t=float(i)/rate;
        auto at=[&](float s){return i==int(std::round(s*rate));};
        auto during=[&](float s,float e){return t>=s&&t<e;};
        auto ease=[&](float s,float e){return glm::smoothstep(s,e,t);};
        if(i==0){
            start({-20.59f,1.f,-27.5f},0,-14,-90,2.78f);
            a.clock.hour=15.7f;
        }
        if(at(17)){
            start({-11.3883f,2.23232f,-19.58f},0,-12,0,2.77f);
            a.clock.hour=16.67f;
        }
        if(at(25)){
            start({2.75f,2.4625f,1.04f},116.1049f,-11,116.1049f,3.18f);
            a.clock.hour=16.92f;
        }
        if(at(28)){
            start({6.f,1.f,4.26f},193.f,-9.f,261.f,3.12f);
            a.clock.hour=16.3f;
        }
        if(at(32))
            start({12.332f,1.f,-25.727f},-34.f,-10.f,12.f,2.83f);
        if(during(28,32))c.yaw=193.f+139.f*ease(28.14f,31.86f);
        if(during(32,36))c.yaw=-34.f+111.f*ease(32.08f,35.8f);
        if(at(36)){
            start({4.89f,1.f,21.28f},90,-10,90,2.85f);
            a.clock.hour=16.26f;
        }
        // Cross the sill in both directions without a cut. Let the
        // walking eye and the shoulder clear the moving leaves separately.
        if(during(36,44)){
            c.yaw=90.f+180.f*ease(38.84f,40.75f);
            c.pitch=-10.f+6.f*ease(39.12f,40.6f);
        }
        if(at(44)){
            c.jump(startView);
            c.perspective(w,false);
            vec2 edge=piers[6].shore();
            c.eye={edge.x,eyeHeight+w.floorAt(edge,ground(edge)),edge.y};
            c.yaw=c.bodyYaw=-90.f;
            c.fov=defaultFov;
            a.clock.hour=16.92f;
        }
        if(t>=44)c.pitch=-74.f+15.f*ease(45.6f,46.7f)+55.f*ease(47.59f,50.55f);
        frames.hold(GLFW_KEY_E,at(37.f)||at(44.56f));
        bool climb=(during(.36f,4.16f)||during(4.89f,10.06f))&&c.eye.x>-25.97f;
        bool descend=during(10.52f,16.56f)&&c.eye.x< -20.6f;
        frames.hold(GLFW_KEY_A,climb);
        frames.hold(GLFW_KEY_D,descend);
        frames.hold(GLFW_KEY_LEFT_SHIFT,descend);
        bool shop=(during(36.2f,36.96f)&&c.eye.x<6.f)||(during(37.54f,39.f)&&c.eye.x<8.67f)||
                  (during(40.82f,43.58f)&&c.eye.x>4.91f);
        frames.hold(GLFW_KEY_W,(during(17.35f,24.55f)&&c.eye.z>-23.46f)||
                    during(25.36f,27.26f)||shop||during(46.37f,51.33f));
        controls.update(win,a,w,dt,&renderer);
        if(at(4.36f))paused=c.eye;
        if(at(4.83f))require(glm::distance(paused,c.eye)<.004f,"moved during stair pause");
        if(at(10.34f))require(c.feet().y>3.74f,"tea walk ascent");
        if(at(16.9f))require(c.feet().y<1.07f,"tea walk descent");
        if(at(24.88f))require(c.feet().y>4.53f,"loft ascent");
        if(at(27.93f))require(c.eye.x>5.7f&&c.feet().y<1.11f,"stranded at bridge post");
        if(during(28.1f,36))require(std::abs(c.bodyYaw-(t>=32?12.f:261.f))<.1f,"orbit steered the traveler");
        if(at(39.f))require(c.eye.x>8.61f&&c.feet().y>1.12f,"shop entry");
        if(at(43.75f))require(c.eye.x<4.95f&&c.feet().y<1.1f,"shop exit");
        if(at(46.24f))require(!c.following()&&c.boat.state==Canoe::Paddling,"missed eye-view boarding");
        if(at(51.76f))require(c.boat.center.y<26.f&&c.boat.speed>.05f,"did not clear the bridge");
        a.clock.tick(dt);a.options.air.tick(dt);a.time+=dt;
        frames.write();
    }
}
