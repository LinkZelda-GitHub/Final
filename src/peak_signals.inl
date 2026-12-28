// Bronze sun ring shared by the trail lamps, summit vane and ground dial.
void ring(World& w,vec3 p,vec3 u,vec3 v,float radius,float width,vec3 hue){
    int n=radius>.29f?40:20;
    auto polar=[&](int i){
        float a=i*(2*PI/n);
        return u*cosf(a)+v*sinf(a);
    };
    for(int i=0;i<n;i++){
        vec3 a=polar(i),b=polar(i+1);
        w.panel(p+a*radius,p+b*radius,p+b*(radius-width),p+a*(radius-width),hue,Gold);
    }
}

void dial(World& w){
    vec3 centre=summit+up(.006f);
    vec3 warm=rgb(0xe1af63);
    float radius=1.19f;
    for(float r:{radius,radius-.067f,.233f,.088f})
        ring(w,centre,dx(1),dz(-1),r,r<.21f?.034f:.021f,bronze);
    for(int i=0;i<32;i++){
        float a=i*(PI/16.f);
        vec3 d=radial(a),side=radial(a+PI*.5f);
        vec3 tick=centre+d*1.096f;
        vec3 wing=side*(i%4?.012f:.032f);
        float length=i%4?.036f:.089f;
        w.panel(tick-wing,tick-wing-d*length,tick+wing-d*length,tick+wing,bronze,Gold);
        if(i%4)continue;
        // Raised tips catch the sun. The vermilion point faces the river.
        vec3 root=centre+d*.245f,point=centre+d*(i%8?.671f:.958f);
        vec3 middle=centre+d*.397f;
        float r=i%8?.057f:.091f;
        facet(w,root,point,middle-side*r,i==0?silk:warm,i==0?Lacquer:Gold);
        facet(w,root,middle+side*r,point,i==0?silk*.81f:bronze,i==0?Lacquer:Gold);
    }
}

// Both lengths of ribbon are anchored at the same knot. Keep each strand
// continuous down the UV strip so gusts bend the long ends independently.
void ribbon(World& w,vec3 knot,vec3 direction,float length,float width,vec3 col){
    vec3 old=w.hook;
    w.hook=w.pos(knot);
    auto strand=[&](float t,float side){
        float angle=.77f*sinf(PI*t+.971f)+.22f*t;
        vec3 offset=direction*(length*(.27f*t*t+.034f*sinf(6.14f*t)));
        vec3 wing=glm::normalize(direction*cosf(angle)+glm::cross(up(1),direction)*sinf(angle));
        return knot+offset+wing*(side*width*(.76f+.24f*t))-up(length*(t+.026f*side*t*t));
    };
    for(int i=0;i<9;i++){
        float t=i/9.f,u=(i+1)/9.f;
        w.panel(strand(t,-1),strand(t,1),strand(u,1),strand(u,-1),i==7?chalk:col,SilkFringe,
                {1,1/9.f},{0,t});
    }
    w.hook=old;
}

void windBell(World& w,vec3 p,float scale){
    Frame local(w,p);
    w.frame=glm::scale(w.frame,vec3(scale));
    vec3 dark=rgb(0x4a4a36),glint=rgb(0xd3a35a);
    w.beam(up(0),up(-.123f),.017f,dark,Metal);
    w.oval(up(-.13f),vec3(.047f,.054f,.047f),glint,Gold);
    w.branch(up(-.13f),up(-.214f),.058f,.116f,bronze,Gold,12);
    w.branch(up(-.214f),up(-.34f),.116f,.148f,dark,Metal,12);
    w.branch(up(-.34f),up(-.376f),.148f,.176f,bronze,Gold,12);
    w.beam(up(-.376f),up(-.396f),.171f,glint,Gold);
    w.beam(up(-.393f),up(-.516f),.011f,dark,Metal);
    w.oval(up(-.512f),vec3(.036f),bronze,Gold);
    ribbon(w,up(-.533f),dz(1),.391f,.057f,silk);
}

void wayLamp(World& w,vec3 p,float side,int print){
    Frame local(w,p);
    const vec3 post=rgb(0x753524);
    w.barrier(up(.764f),{.189f,1.528f,.189f});
    w.box(up(.079f),{.341f,.158f,.341f},granite,Rock);
    w.box(up(.182f),{.277f,.106f,.277f},granite*1.13f,Rock);
    w.box(up(.841f),{.113f,1.249f,.113f},post,Lacquer);
    vec3 arm=up(1.377f)+dz(.193f*side),size{.084f,.098f,.714f};
    w.box(arm,size,post,Lacquer);
    w.faceBarrier(arm,size);
    for(float h:{.267f,1.292f,1.458f})
        w.box(up(h),{.145f,.048f,.145f},bronze,Gold);
    w.oval(up(1.534f),vec3(.068f,.086f,.068f),bronze,Gold);
    land::brace(w,up(1.041f),up(1.351f)+dz(side*.245f),.026f,bark);
    land::hangingLamp(w,up(1.334f)+dz(side*.436f),.597f,false,print);
    ribbon(w,up(.832f)+dx(.071f),dz(-side),.346f,.037f,silk);
}

void mast(World& w){
    Frame frame(w,summit+dx(-.456f)+dz(2.296f));
    vec3 timber=rgb(0x763322),aged=rgb(0x476962);
    // A chipped stone foot and a timber shaft, bound in bronze.
    w.barrier(up(.227f),{.56f,.454f,.56f});
    w.barrier(up(1.837f),{.19f,3.674f,.19f});
    w.box(up(.079f),{.724f,.158f,.724f},granite,Rock);
    w.box(up(.228f),{.61f,.16f,.61f},granite*.89f,Rock);
    w.box(up(.366f),{.622f,.123f,.622f},granite*1.14f,Rock);
    w.beam(up(.412f),up(.621f),.185f,aged,Metal);
    w.branch(up(.594f),up(3.651f),.125f,.087f,timber,Lacquer,10);
    for(float h:{.446f,.614f,.798f,2.932f,3.158f,3.414f,3.584f}){
        float r=h<.7f?.198f:h<1?.135f:.126f;
        w.beam(up(h-.026f),up(h+.026f),r,bronze,Gold);
    }
    // A narrow, upturned crosspiece. The outer end carries a paper lamp,
    // the inside end a cast wind bell and a pair of long silk tails.
    for(float s:{1.f,-1.f}){
        vec3 centre=up(3.283f),joint=centre+dz(s*.572f);
        vec3 end=joint+dz(s*.434f)+up(.113f);
        w.beam(centre,joint,.066f,timber,Lacquer,true);
        w.beam(joint,end,.057f,timber,Lacquer,true);
        w.beam(centre-up(.382f),joint-dz(.081f*s),.044f,aged,Metal,true);
        w.box(joint,{.169f,.154f,.107f},bronze,Gold);
        w.box(end,{.146f,.148f,.131f},bronze,Gold);
    }
    w.lantern(dz(.831f)+up(3.287f),.947f,true,PlumSpray);
    windBell(w,dz(-.879f)+up(3.311f),.98f);
    for(float side:{1.f,-1.f}){
        vec3 knot=dx(.106f)+up(2.671f)+dz(side*.087f);
        w.oval(knot,vec3(.067f,.086f,.092f),silk,Cloth);
        ribbon(w,knot,dz(side),side>0?1.593f:1.324f,.093f,silk);
        ribbon(w,knot-dx(.022f),radial(side*1.794f),1.211f,.058f,chalk);
    }
    vec3 centre=up(3.939f);
    ring(w,centre,up(1),dz(1),.349f,.058f,bronze);
    ring(w,centre,up(1),dx(1),.211f,.028f,bronze);
    w.beam(centre-up(.342f),centre+up(.342f),.017f,bronze,Gold);
    w.oval(centre,vec3(.117f),rgb(0xffac4e),Glow);
    w.oval(centre+up(.341f),vec3(.066f,.128f,.066f),bronze,Gold);
}

// Two small bronze and paper beacons flank the dial. Their light falls
// across the inlay and both boots, below the kite's lowest wing tip.
void launchLight(World& w,float side){
    Frame frame(w,summit+dx(.511f)+dz(1.684f*side));
    const vec3 patina=rgb(0x4f685b),frameDark=rgb(0x613929);
    w.barrier(up(.338f),{.323f,.676f,.323f});
    w.box(up(.046f),{.42f,.092f,.42f},granite,Rock);
    w.box(up(.124f),{.339f,.076f,.339f},granite*1.16f,Rock);
    w.box(up(.176f),{.36f,.035f,.36f},patina,Metal);
    w.box(up(.203f),{.332f,.031f,.332f},bronze,Gold);
    w.box(up(.363f),{.261f,.294f,.261f},rgb(0xffb75a),Glow);
    for(int i=0;i<4;i++){
        Frame face(w,{},float(i)*PI*.5f);
        w.box({.141f,.361f,.141f},{.029f,.31f,.029f},frameDark,Lacquer);
        for(float y:{.246f,.469f})w.box({0,y,.139f},{.266f,.013f,.013f},bronze,Gold);
        for(float x:{-.077f,.077f})w.box({x,.356f,.139f},{.009f,.264f,.009f},patina,Metal);
        w.box({0,.36f,.14f},{.054f,.054f,.011f},bronze,Gold);
        vec3 a(-.193f,.505f,.193f),b(.193f,.505f,.193f);
        vec3 c(.065f,.589f,.065f),d(-.065f,.589f,.065f);
        w.panel(a,b,c,d,patina,Metal);
        w.beam(a,d,.009f,bronze,Gold,true);
    }
    w.box(up(.504f),{.39f,.021f,.39f},patina,Metal);
    w.box(up(.587f),{.134f,.027f,.134f},bronze,Gold);
    w.oval(up(.628f),{.037f,.052f,.037f},bronze,Gold);
    w.light(up(.362f),1.09f);
}

void guideLights(World& w){
    // Move the first lamp onto a small masonry corbel. The whole width of
    // the paving remains a clear approach, even for a running start.
    vec3 corbel{-35.922f,ridge::top,axis+1.625f};
    vec3 base=corbel-up(.519f)-dz(.062f),size{.391f,.819f,1.298f};
    w.box(base,size,granite,Crag);
    w.faceBarrier(base,size);
    w.box(corbel-up(.061f),{.446f,.122f,1.42f},granite,Rock);
    w.deck(corbel,.446f,1.42f,foot);
    wayLamp(w,corbel+dz(.474f),1,PlumSpray);
    // Keep the timber arm outside grab range on both edges of the
    // approach. All four corners of each plinth rest on one ledge.
    wayLamp(w,perch(w,-38.24f,-2.176f),-1,MoonMark);
    wayLamp(w,perch(w,-40.83f,2.132f),1,RiverWaves);
    wayLamp(w,perch(w,-43.43f,-2.146f),-1,PlumSpray);
    // A silk knot, set into the rock just below each lip, lets the next
    // handhold stand out against both dark mineral stains and snow.
    int tier=0;
    for(auto ledge:ledges){
        float side=(tier++%2==0?-1.f:1.f);
        vec3 p={ledge.face+.079f,ledge.top-.514f,axis+side*.886f};
        w.beam(p-dx(.212f),p,.037f,bronze*.63f,Metal);
        w.oval(p,vec3(.056f,.083f,.078f),bronze,Gold);
        ribbon(w,p,dz(side),.528f,.06f,silk);
        ribbon(w,p-dx(.013f),dz(-side),.378f,.041f,silk);
    }
    mast(w);
    dial(w);
    for(float s:{-1.f,1.f})launchLight(w,s);
}
