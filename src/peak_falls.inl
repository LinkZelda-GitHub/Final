// A short stone sill carries the last pool across the bevel of a
// cliff. Stop the cap exactly at the lip, with open air beyond it.
void springLip(World& w,vec3 tip,float radius,float rock){
    float width=radius+.118f,run=.72f;
    // Ripple relief displaces the centre line by a few millimetres.
    vec3 end{tip.x+soleMargin,rock-.011f,tip.z},base=end-dx(run*.5f);
    w.deck(base,run,2.f*width,"石泉台");
    w.barrier(base-up(.174f),{run,.348f,2.f*width});
    vec3 rim[]{end-dx(run)-dz(width),end-dx(run)+dz(width),end+dz(width),end-dz(width)};
    vec3 heel[4];
    w.panel(rim[0],rim[1],rim[2],rim[3],lichen*.89f,Crag,{1,1},{-2,0});
    for(int i=0;i<4;i++)heel[i]=glm::mix(rim[i],base,.094f)-up(.334f+.024f*sinf(7.f*i+tip.y));
    for(int i=0;i<4;i++){
        int j=(i+1)%4;
        vec3 a=rim[i]-up(.078f),b=rim[j]-up(.078f);
        w.panel(rim[i],a,b,rim[j],granite*1.12f,Crag,{1,1},{-2,0});
        w.panel(a,heel[i],heel[j],b,granite*.86f,Crag,{1,1},{-2,0});
    }
    w.panel(heel[3],heel[2],heel[1],heel[0],granite*.61f,Crag,{1,1},{-2,0});
}

// Three plunge pools join the spring above the old tea walk. The travel
// time coordinate matches the downstream sheet at its original starting
// point. Each free fall narrows, accelerates and then fans out in the air.
void upperSpring(World& w){
    struct Section {vec3 p;float clock,radius,foam,drop;};
    std::vector<Section> water;
    float speed=.43f;
    auto flow=[&](float x,float y,float z,float radius,float nextSpeed,float foam){
        vec3 p{x,y,axis+z};
        float time=0;
        if(!water.empty()){
            const auto& last=water.back();
            time=last.clock+2*glm::length(p-last.p)/(speed+nextSpeed);
        }
        water.push_back({p,time,radius,foam,0});
        speed=nextSpeed;
    };
    auto fall=[&](float x,float y,float z,float rock){
        vec3 landing{x,y,axis+z};
        Section start=water.back();
        springLip(w,start.p,start.radius,rock);
        float height=start.p.y-y;
        float duration=sqrtf(height/4.905f);
        for(int i=1;i<=14;i++){
            float u=i/14.f;
            vec3 p=glm::mix(start.p,landing,u);
            p.y=start.p.y-height*u*u;
            float width=start.radius*(.637f+.363f*sq(1.f-u)+.646f*sq(u*u)+.027f*sinf(23.f*u));
            water.push_back({p,start.clock+duration*u,width,u>.77f?4.f*(u-.77f):0.f,u});
        }
        speed=.84f;
        // The spring vertex path integrates these glints as ballistic
        // particles, reusing their lifetime and lateral launch velocity.
        for(int k=0;k<57;k++){
            float a=k*2.39996f;
            vec3 p=landing+dx(w.rnd(-.11f,.07f))+dz(start.radius*cosf(a))-up(.017f);
            float size=w.rnd(.009f,.023f);
            vec3 arc{w.rnd(.217f,.95f),-w.rnd(.21f,.51f),w.rnd(-.94f,.94f)};
            auto dot=[&](vec3 d){return Vertex{p+d,up(1),{a,3},{1,0,0,float(Spring)},arc};};
            vec3 across=radial(a)*size;
            w.block(p).mesh.tri(dot(-across),dot(up(2.39f*size)),dot(across));
        }
    };

    flow(-45.18f,32.813f,-6.12f,.214f,.39f,0);
    flow(-44.74f,32.811f,-6.87f,.396f,.47f,0);
    flow(-44.23f,32.81f,-7.61f,.527f,.49f,0);
    flow(-43.22f,32.808f,-7.97f,.693f,.44f,0);
    flow(-42.61f,32.806f,-8.13f,.602f,.55f,0);
    flow(-41.81f,32.801f,-8.21f,.459f,.61f,0);
    flow(-41.26f,32.797f,-8.26f,.357f,.67f,0);
    fall(-40.443f,25.693f,-8.294f,32.76f);
    flow(-40.242f,25.686f,-8.287f,.513f,.71f,.48f);
    flow(-39.913f,25.681f,-8.273f,.472f,.62f,.27f);
    flow(-39.67f,25.675f,-8.267f,.399f,.83f,.16f);
    fall(-38.91f,21.316f,-8.079f,25.64f);
    flow(-38.74f,21.313f,-8.061f,.503f,.67f,.61f);
    flow(-38.35f,21.311f,-8.053f,.567f,.52f,.27f);
    flow(-37.61f,21.307f,-8.176f,.506f,.59f,.06f);
    flow(-37.24f,21.303f,-8.218f,.409f,.67f,0);
    flow(-36.96f,21.298f,-8.279f,.388f,.82f,0);
    fall(-35.683f,9.948f,-9.012f,21.27f);
    flow(-35.44f,9.913f,-9.076f,.442f,.58f,.52f);
    flow(-35.32f,9.88f,ridge::stream-axis+.089f*sinf(-35.32f*1.73f),.392f,.35f,0);

    // A few strands separate from the edges of each sheet. The widening
    // steps follow the same ballistic path, so all joins remain seamless.
    auto vertex=[&](unsigned i,float a,float side=0.f){
        const auto& q=water[i];
        const auto& prev=i?water[i-1]:q;
        const auto& next=i+1<water.size()?water[i+1]:q;
        vec3 n=glm::normalize(glm::cross(next.p-prev.p,dz(-1)));
        float plunge=1-n.y,time=q.clock-water.back().clock;
        float ripple=cosf(a*11.2f+.56f*time)+.461f*cosf(a*18.21f+time);
        float spray=plunge*q.drop;
        float waver=spray*(.037f*sinf(q.p.y*6.1f+a)+.031f*sinf(7.3f*a-.71f*q.p.y));
        float lateral=a*q.radius+waver;
        if(side!=0){
            float line=.017f+.016f*sinf(q.p.y*3.74f+side);
            lateral=side*(q.radius-.031f+spray*(.199f+.078f*cosf(q.p.y*2.3f)))+a*line;
        }
        vec3 p=q.p-dz(lateral)+n*(.006f+.037f*plunge)*(ripple+.431f*(1-a*a));
        if(q.drop==0.f&&i+1<water.size())p.y-=.037f*sq(a*a)*(1-plunge);
        if(side!=0)p+=dx(.085f*spray);
        n=glm::normalize(n-dz(.151f*plunge*sinf(11.2f*a+.56f*time)));
        float foam=q.foam+.21f*spray+(side==0?0.f:.44f);
        return Vertex{p,n,{time,a},{foam,0,0,float(Spring)}};
    };
    for(unsigned i=1;i<water.size();i++){
        auto& mesh=w.block(water[i].p).mesh;
        if(water[i].drop>.0f){
            for(float side:{-1.f,1.f})
                mesh.quad(vertex(i-1,-1,side),vertex(i,-1,side),vertex(i,1,side),vertex(i-1,1,side));
        }
        for(int k=-8;k<8;k++){
            float a=k*.125f,b=a+.125f;
            land::spring(w,mesh,vertex(i-1,a),vertex(i,a),vertex(i,b),vertex(i-1,b),water[i].drop==0);
        }
    }

    // Pebble banks only alongside the pools. Leave open air between each
    // curtain and its rock wall where the water has left the brink.
    for(unsigned i=1;i<water.size();i++){
        const auto& a=water[i-1];
        const auto& b=water[i];
        if(b.drop>0)continue;
        int count=int(std::ceil(glm::length(a.p-b.p)/.295f));
        for(float side:{-1.f,1.f})for(int j=0;j<count;j++){
            float f=(j+.5f)/count;
            float radius=glm::mix(a.radius,b.radius,f);
            vec3 p=glm::mix(a.p,b.p,f)+dz(side*(radius+w.rnd(.116f,.194f)));
            float y=ledgeAt(w,p);
            if(std::abs(y-p.y)>.15f)continue;
            p.y=y;
            float scale=w.rnd(.68f,1.13f);
            flake(w,p,vec3(.247f,.132f,.237f)*scale,i*side);
            if(w.rnd()<.38f)fern(w,p+dz(.121f*side),.371f*scale,i);
        }
    }
}
