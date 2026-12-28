    // Four arcade houses share a plan. +Z faces the canal, and the 19 risers
    // turn on a square landing in the left rear corner of the shop.
    static constexpr float sill=.158f,wallDepth=.18f,flight=1.22f,tread=.27f;
    static constexpr int lowerCount=6,upperCount=13;

    const char* shopName() const {
        // Keep in the same order as the three-character lintels in the atlas.
        static const char* names[]={"听雨阁","桂花酿","云水居","桃源记","兰亭茶","锦绣坊","醉月楼","松风堂"};
        return resident==None?names[design]:residents[resident].title;
    }
    const char* loftName() const {
        if(terrace)return "云水居 · 花台";
        if(throughHouse())return design==4?"兰亭茶 · 茶楼":"听雨阁 · 琴室";
        return design==1?"桂花酿 · 酒楼":"锦绣坊 · 绣楼";
    }
    const char* balconyName() const {
        if(throughHouse())return design==4?"兰亭茶 · 观景阳台":"听雨阁 · 观景阳台";
        return design==1?"桂花酿 · 观景阳台":"锦绣坊 · 观景阳台";
    }

    void shopEntry(){
        constexpr float gap=.91f,top=2.478f,toe=.406f;
        g.stairs({0,0,toe},{0,sill,0},2.34f,1,shopName(),Rock);
        bar(0,top+.052f,.064f,2.135f,.104f,.222f,wood);
        for(float k:{-1.f,1.f}){
            // The original recessed display cabinets still face the street.
            // Close their backs and add a jamb that leaves the door track free.
            float span=w-gap,x=k*(gap+.5f*span);
            const float depth=stairBay(k)?.307f:.761f;
            const float cap=level-.225f;
            bar(x+.008f*k,.5f*cap,.073f-depth,span-.016f,cap,.146f,molding,Plaster);
            bar((gap+.048f)*k,1.302f,.5f*(.049f-depth),.096f,2.604f,depth+.049f,wood);
            g.barrier({x,1.284f,.5f*(.082f-depth)},{span,2.568f,depth+.082f});
            // The open leaf rests in front of the display. Keep its track
            // clear of the shoulder even while the door is sliding outward.
            g.barrier({k*(gap+.48f),1.284f,.143f},{.96f,2.568f,.166f});
        }
        g.door({0,sill,.15f},2*gap,top-sill,wood,shopName());
        if(resident!=None)homeScreen(g.doors.back());
    }

    void galleryEntrance(float z){
        constexpr float gap=1.067f,top=2.323f;
        float h=height-level;
        // The folded doors leave a full height central view to the river.
        bar(0,level+.5f*(h+top),z-.09f,2*gap,h-top,.18f,finish,masonry);
        bar(0,level+top+.022f,z-.063f,2*gap+.178f,.119f,.278f,wood);
        bar(0,level+top+.115f,z+.032f,2*gap+.266f,.107f,.241f,molding,Plaster);
        for(float k:{-1.f,1.f}){
            float span=w-gap,x=k*(gap+.5f*span);
            bar(x,level+.5f*h,z-.09f,span,h,.18f,finish,masonry);
            bar(x,level+.042f,z+.058f,span+.037f,.087f,.21f,granite,Rock);
            g.barrier({x,level+.5f*h,z-.065f},{span+.105f,h,.29f});
            bar(k*(gap-.035f),level+top*.5f,z-.074f,.105f,top,.276f,wood);
            Frame folded(g,{k*(gap-.032f),level,z-.188f},1.402f*k);
            bar(.194f*k,1.117f,0,.388f,2.234f,.053f,wood);
            g.barrier({.194f*k,1.117f,0},{.388f,2.234f,.067f});
            for(int i=0;i<2;i++){
                float y=.601f+1.052f*i;
                for(float side:{-1.f,1.f})fillet(.194f*k,y,.031f*side,.314f,.938f,.021f,brass*.72f,Metal);
            }
        }
        // Outer rim and fascia. Across the opening the walking surface is flush.
        bar(0,level-.116f,z+.008f,2*w+.031f,.207f,.016f,molding,Plaster);
        for(float k:{-1.f,1.f})
            bar(k*(w+.009f),level-.111f,(z-d)*.5f,.037f,.222f,z+d+.074f,molding,Plaster);
        bar(0,level-.111f,-d,2*w+.038f,.222f,.064f,molding,Plaster);
    }

    void floorBoards(float a,float b,float back,float front,float y,const char* label){
        // Split at the stairwell, never lay a full slab behind an apparent opening.
        float width=b-a,depth=front-back,x=(a+b)*.5f,z=(back+front)*.5f;
        bool upstairs=y>sill;
        float thick=upstairs?.222f:sill;
        g.deck({x,y,z},width,depth,label);
        bar(x,y-(thick+.03f)*.5f,z,width,thick-.03f,depth,rosewood);
        int count=std::max(1,int(roundf(depth/.227f)));
        float pitch=depth/count;
        vec3 tone=upstairs?rgb(0xaa7750):rgb(0x906042);
        for(int i=0;i<count;i++)
            bar(x,y-.015f,back+(i+.5f)*pitch,width,.03f,pitch-.003f,tone*(.92f+.13f*g.rnd()));
    }

    void roomShell(float z){
        g.shelter({0,height-.01f,-.5f*d},2*w-.22f,d-.2f);
        float west=-w+wallDepth,rearEdge=-d+wallDepth;
        float x=west+flight,end=x+upperCount*tread,edge=rearEdge+flight;
        float start=edge+lowerCount*tread;
        // Masonry skin with a warmer lime wash on the occupied side.
        bar(0,height*.5f,-d+.09f,2*w,height,.18f,finish,masonry);
        g.barrier({0,height*.5f,-d+.022f},{2*w,height,.316f});
        g.stairs({0,0,-d-.434f},{0,.15f,-d},1.85f,1,"后巷",Rock);
        face(0,.5f*height,rearEdge+.005f,2*w-.354f,height,molding,Plaster);
        for(float k:{-1.f,1.f}){
            float side=(w-.09f)*k;
            bar(side,level*.5f,.5f*rearEdge,.18f,level,-rearEdge,finish,masonry);
            g.barrier({side,level*.5f,.5f*rearEdge},{.18f,level,-rearEdge});
            upperWall(k,z,rearEdge);
            Frame inside(g,{k*(w-wallDepth-.004f),0,rearEdge},-k*PI*.5f);
            face(-k*.5f*rearEdge,level*.5f,0,-rearEdge,level,molding,Plaster);
            if(k!=passageSide)
                face(k*.5f*(z-rearEdge),(height+level)*.5f,0,z-rearEdge,height-level,molding,Plaster);
        }
        floorBoards(west,-west,rearEdge,0,sill,shopName());
        floorBoards(end,-west,rearEdge,edge,level,loftName());
        floorBoards(x,-west,edge,start,level,loftName());
        floorBoards(west,-west,start,z,level,loftName());
        ledge(0,height-.087f,(z+rearEdge)*.5f,-2*west,.117f,z-rearEdge,molding,Plaster);
    }

    void galleryRail(vec3 a,vec3 b){
        // Level guard around the cutout. Keep the corners clear of the
        // sloping handrail so the turn onto the upper landing stays open.
        const float length=glm::distance(a,b);
        const int count=std::max(2,int(ceilf(length/.188f)));
        g.beam(a+up(.923f),b+up(.923f),.051f,wood,Wood,true);
        g.beam(a+up(.114f),b+up(.114f),.031f,wood,Wood,true);
        g.beam(a+up(.804f),b+up(.804f),.022f,lacquer,Wood,true);
        for(int i=0;i<=count;i++){
            vec3 p=glm::mix(a,b,float(i)/count);
            bool post=i==0||i==count||i%6==0;
            g.beam(p+up(post?0.f:.144f),p+up(post?1.f:.807f),post?.047f:.021f,wood*1.27f,Wood,true);
            if(post)g.box(p+up(1.002f),{.118f,.042f,.118f},brass,Metal);
        }
        // The exposed end caps on a narrow footbridge are a little wider
        // than the top rail. Include a hand's clearance on the outer face.
        float extent=throughHouse()?.13f:.107f,top=throughHouse()?1.026f:1.f;
        g.barrier(.5f*(a+b)+up(.5f*top),glm::abs(b-a)+vec3(extent,top,extent));
    }
    void stairRail(vec3 from,vec3 to,int count,vec3 side,float span=flight){
        vec3 a=from+side*(span*.5f-.028f),b=to+side*(span*.5f-.028f);
        vec3 start{a.x,sill,a.z},end{b.x,sill,b.z};
        // Paneled spandrel below the stringer. The tread top sets the pitch
        // of the hand rail and the bottom of each individual spindle.
        g.panel(start,end,b+up(.035f),a+up(.035f),wood*1.28f,Wood);
        g.beam(a+up(.066f),b+up(.066f),.088f,wood,Wood,true);
        g.beam(a+up(.206f),b+up(.206f),.027f,lacquer,Wood,true);
        g.beam(a+up(.983f),b+up(.983f),.049f,rgb(0x995b35),Wood,true);
        for(int i=0;i<=count;i++){
            bool post=i%3==0||i==count;
            vec3 p=glm::mix(a,b,float(i)/count);
            g.beam(p+up(.101f),p+up(post?1.047f:.986f),post?.039f:.024f,wood*1.37f,Wood,true);
            if(post)g.box(p+up(1.038f),{.093f,.037f,.093f},brass,Metal);
            if(i<count){
                vec3 u=glm::mix(a,b,(i+.5f)/count);
                g.beam(u+up(.229f),u+up(.972f),.015f,wood,Wood,true);
            }
            if((i&1)||i==count)continue;
            vec3 q=glm::mix(a,b,float(std::min(i+2,count))/count);
            vec3 bottom{p.x,sill,p.z},top=q+up(1.06f);
            g.barrier((bottom+top)*.5f,glm::abs(top-bottom)+vec3(.125f,0,.125f));
        }
    }
    void staircase(){
        float left=-w+wallDepth,back=-d+wallDepth;
        float x=left+flight,edge=back+flight,start=edge+tread*lowerCount,end=x+tread*upperCount;
        float turnHeight=sill+(level-sill)*lowerCount/(lowerCount+upperCount);
        const char* label=design==1?"桂花酿 · 木梯":"锦绣坊 · 木梯";
        vec3 landing{left+flight*.5f,turnHeight,back+flight*.5f};
        bar(landing.x,turnHeight-.046f,landing.z,flight,.092f,flight,rgb(0x9d643c));
        bar(landing.x,(turnHeight+sill-.091f)*.5f,landing.z,flight,turnHeight-sill-.091f,flight,wood);
        g.deck(landing,flight,flight,label);
        // Keep the landing support below the cap so the body radius can
        // overlap the last tread before the eye reaches the landing height.
        float supportHeight=turnHeight-sill-.092f;
        g.barrier({landing.x,sill+.5f*supportHeight,landing.z},{flight,supportHeight,flight});
        vec3 low{landing.x,sill,start},corner{landing.x,turnHeight,edge};
        vec3 departure{x,turnHeight,landing.z},high{end,level,landing.z};
        g.stairs(low,corner,flight,lowerCount,label);
        g.stairs(departure,high,flight,upperCount,label);
        stairRail(low,corner,lowerCount,dx(1));
        stairRail(departure,high,upperCount,dz(1));
        // Three sides of the L around the well. The landing is at the right.
        vec3 north{x+.068f,level,edge+.072f},south{x+.068f,level,start+.066f};
        galleryRail({left,level,south.z},south);
        galleryRail(south,north);
        galleryRail(north,{end,level,north.z});
    }

    // Occupied houses have timber roof trusses, framed interior reveals
    // and lattice on the room face of each window as well as the facade.
    void lattice(float x,float y,float width,float tall,vec3 tint){
        face(x,y,.011f,width,tall,tint,ArtGlass);
        frame(x,y,.035f,width+.127f,tall+.122f,.075f,.088f,wood);
        fillet(x,y,.031f,width-.123f,tall-.12f,.026f,lacquer);
        for(int j=-1;j<=1;j++)face(x+j*width*.213f,y,.037f,.029f,tall,wood);
        for(float sign:{-1.f,1.f}){
            face(x,y+tall*.281f*sign,.041f,width,.04f,wood);
            face(x,y+tall*.334f*sign,.041f,width,.019f,wood);
            for(float k:{-.34f,.34f}){
                vec3 p{x+width*k,y+tall*.358f*sign,.045f};
                medallion(p,.109f,wood,Wood,4);
                medallion(p+dz(.003f),.073f,brass,ArtGlass,4);
            }
        }
        bar(x,y-tall*.5f-.071f,.064f,width+.214f,.081f,.143f,rgb(0x9f653f));
    }
    void ceilingLight(vec3 p,float intensity){
        // A small silk box lantern hangs flush with the joist. Four raised
        // ribs, bronze bands and a recessed foot frame the paper on all sides.
        const vec3 paper=design==1?rgb(0xffcd83):rgb(0xffb972);
        g.box(p-up(.193f),{.331f,.284f,.331f},paper,Glow);
        g.faceBarrier(p-up(.195f),{.368f,.37f,.368f});
        for(float y:{.038f,.335f}){
            g.box(p-up(y),{.401f,.056f,.401f},rosewood,Wood);
            g.box(p-up(y+.023f),{.416f,.012f,.416f},brass,Metal);
        }
        for(float x:{-.167f,.167f})for(float z:{-.167f,.167f})
            g.box(p+vec3(x,-.187f,z),{.034f,.263f,.034f},wood,Wood);
        g.box(p-up(.369f),{.262f,.021f,.262f},ivory,Glow);
        g.light(p-up(.263f),intensity);
    }

    void trusses(float z){
        float east=w-wallDepth,back=-d+wallDepth,x=-east+flight,edge=back+flight;
        float ceiling=level-.222f;
        vec3 pine=rgb(0x996040);
        // Lime plaster between exposed beams lightens the underside of the floor.
        bar((east+x)*.5f,ceiling-.012f,edge*.5f,east-x,.022f,-edge,molding,Plaster);
        bar(x-flight*.5f,ceiling-.012f,(edge+tread*lowerCount)*.5f,
            flight,.022f,-edge-tread*lowerCount,molding,Plaster);
        for(float k:{-1.f,1.f}){
            Frame lining(g,{k*(east-.012f),0,0},-k*PI*.5f);
            float span=z-back;
            if(k!=passageSide){
                bar((z+back)*k*.5f,level+.349f,.003f,span,.692f,.045f,wood);
                bar((z+back)*k*.5f,level+.663f,.026f,span,.065f,.087f,pine);
            }
            bar((z+back)*k*.5f,height-.312f,.039f,span,.176f,.113f,wood);
            for(float side:{-1.f,1.f}){
                float at=k*d*(side*.215f-.5f);
                if(k==passageSide&&std::abs(k*at-passageZ)<1.56f)continue;
                lattice(at,level+1.483f,1.164f,1.19f,side<0?rgb(0x93b6ac):rgb(0xf7dba6));
            }
            if(k>0)lattice(-.708f*d,1.824f,1.132f,1.126f,rgb(0xf2d592));
            bar(-k*.5f*d,3.04f,.034f,d-.381f,.175f,.121f,pine);
        }
        {
            Frame lining(g,{0,level,z-wallDepth-.007f},PI);
            for(float k:{-1.f,1.f})
                lattice(k*w*.631f,1.44f,w*.414f,1.53f,design==1?rgb(0xd9bf87):rgb(0x85aba7));
        }
        for(float k:{-1.f,1.f}){
            bar(k*(east-.047f),.5f*height,back+.051f,.112f,height,.112f,pine);
            bar(k*(east-.055f),level+.5f*(height-level),z-.241f,.111f,height-level,.122f,pine);
            bar(k*(east-.054f),1.682f,-.789f,.116f,3.364f,.128f,pine);
        }
        float beam=-1.25f;
        ledge(0,ceiling-.108f,beam,2*east,.174f,.165f,pine,Wood);
        ledge((east+x)*.5f,ceiling-.108f,edge+.139f,east-x,.174f,.202f,pine,Wood);
        ledge(x+.082f,ceiling-.111f,(edge+beam)*.5f,.168f,.192f,beam-edge-.075f,pine,Wood);
        for(float at:{back+.722f,-1.298f}){
            ledge(0,height-.243f,at,2*east,.195f,.183f,pine,Wood);
            for(float side:{-1.f,1.f}){
                vec3 joint{side*(east-.061f),height-.307f,at};
                land::brace(g,joint-up(.428f),joint-dx(side*.454f),.051f,wood);
            }
        }

        // At the moon gate, the neighbouring curved eave ends inside this
        // party wall. Wrap it in an oak window seat and a matching cornice.
        if(design==5&&g.pos(vec3(0)).x>0){
            float at=g.pos(vec3(0)).x-10.15f;
            float x=east-.155f;
            bar(x,level+.161f,at,.36f,.322f,1.86f,wood);
            bar(x,level+.333f,at,.377f,.069f,1.936f,pine);
            bar(x,level+.394f,at,.342f,.055f,1.793f,rgb(0x47776f),Satin);
            g.barrier({x,level+.207f,at},{.377f,.414f,1.936f});
            bar(east-.218f,ceiling-.166f,at,.478f,.33f,1.88f,wood);
            bar(east-.222f,ceiling-.352f,at,.517f,.071f,1.981f,pine);
            bar(east-.037f,.368f,at,.109f,.736f,1.78f,pine);
        }
        // Lamps share the same local light volume as the exterior lanterns.
        ceilingLight({-.411f,ceiling-.186f,beam},.94f);
        ceilingLight({.615f,ceiling-.186f,edge+.139f},.86f);
        ceilingLight({.317f,height-.331f,-1.298f},.91f);
        ceilingLight({-.916f,height-.331f,back+.722f},.81f);
    }

    void clothStack(vec3 p,int index,float width=.477f){
        constexpr unsigned dye[]={0x48776f,0xa64136,0xbb8546,0x51668b,0xb45f6e,0xe3cc97};
        Frame stack(g,p);
        for(int i=0;i<3;i++){
            vec3 tint=rgb(dye[(index+5*i)%6]);
            float y=.039f+.078f*i;
            bar(0,y,.012f*i,width-.012f*i,.077f,.285f,tint,Satin);
            face(0,y,.144f+.012f*i,width-.012f*i,.011f,tint*.579f,Satin);
            for(float side:{-1.f,1.f})face(side*width*.378f,y,.146f+.012f*i,.023f,.074f,brass,Cloth);
        }
        bar(width*.16f,.118f,.022f,.046f,.241f,.323f,ivory,Cloth);
        g.sign({width*.16f,.126f,.186f},vec2(.042f),31,rosewood);
    }
    void wineJar(vec3 p,float scale,vec3 ceramic){
        Frame jar(g,p);
        g.frame=glm::scale(g.frame,vec3(scale));
        // Tapered earthenware with a folded red paper seal and a gilt stamp.
        g.branch(up(0),up(.174f),.084f,.136f,ceramic,Lacquer,10);
        g.branch(up(.174f),up(.247f),.136f,.068f,ceramic,Lacquer,10);
        g.branch(up(.247f),up(.279f),.068f,.085f,ceramic,Lacquer,10);
        auto edge=[](int i){
            float a=i*PI*.125f;
            return radial(a)*(.112f+.011f*sinf(a*4.f))+up(.225f+.018f*cosf(4.f*a));
        };
        const vec3 seal=rgb(0xc13a29);
        for(int i=0;i<16;i++)
            g.panel(up(.302f),edge(i+1),edge(i),up(.302f),seal,Cloth);
        g.branch(up(.277f),up(.291f),.092f,.091f,brass,Metal,10);
        medallion({0,.147f,.135f},.078f,seal,Cloth,4);
        g.sign({0,.147f,.138f},vec2(.091f),0,ivory);
    }
    void shopShelves(float front,bool west){
        // Increasing niche heights follow the closed spandrel of the staircase.
        Frame shelves(g,{-.052f,sill,front+.067f});
        const vec3 oak=rgb(0xa46a41);
        bar(0,.091f,.18f,2.763f,.182f,.375f,wood);
        g.barrier({0,.927f,.18f},{2.773f,1.854f,.411f});
        for(int i=0;i<=4;i++){
            float h=1.387f+.368f*std::min(2,i);
            bar((i-2)*.673f,h*.5f,.181f,.072f,h,.377f,oak);
        }
        for(int i=0;i<4;i++){
            int count=3+std::min(2,i);
            float x=(i-1.5f)*.673f;
            for(int j=0;j<=count;j++){
                float y=.225f+j*.368f;
                bar(x,y,.174f,.608f,.046f,.404f,oak);
                if(j==count)continue;
                vec3 p{x,y+.024f,.178f};
                int slot=i*count+j+(west?1:0);
                if(design==5)clothStack(p,slot);
                else{
                    constexpr unsigned ceramic[]={0x526252,0x875131,0xb6b596,0x3b514f};
                    for(int k:{-1,1})wineJar(p+dx(.145f*k),.854f+.093f*((slot+k+2)%3),
                                            rgb(ceramic[(slot+2+k)%4]));
                }
            }
        }
    }

    void teaTray(vec3 p){
        Frame tray(g,p);
        bar(0,.018f,0,.641f,.036f,.391f,rosewood,Lacquer);
        for(float side:{-1.f,1.f}){
            bar(0,.043f,side*.186f,.608f,.029f,.016f,brass,Metal);
            vec3 cup{.163f*side,.036f,.079f};
            g.branch(cup,cup+up(.073f),.032f,.058f,ivory,Lacquer,10);
            g.beam(cup+up(.063f),cup+up(.066f),.053f,rgb(0xb76f28),Lacquer);
            g.branch(cup+up(.066f),cup+up(.073f),.058f,.06f,jade,Lacquer,10);
        }
        vec3 clay=rgb(0xb56034);
        vec3 c{-.037f,.137f,-.051f};
        g.oval(c,{.134f,.104f,.119f},clay,Lacquer);
        g.beam(c+up(.091f),c+up(.106f),.085f,clay*.81f,Lacquer);
        g.oval(c+up(.125f),vec3(.024f),rosewood,Lacquer);
        g.branch(c+dx(.083f),c+dx(.157f)+up(.032f),.041f,.022f,clay,Lacquer,8);
        g.branch(c+dx(.157f)+up(.032f),c+dx(.214f)+up(.094f),.023f,.017f,clay,Lacquer,8);
        auto handle=[&](int i){return c+dx(-.1f-.085f*sinf(i*PI/8))+up(.017f+.075f*cosf(i*PI/8));};
        for(int j=0;j<8;j++)g.branch(handle(j),handle(j+1),.011f,.011f,clay,Lacquer,6);
    }

    void counter(float front,bool west){
        Frame shop(g,{west?.301f:.526f,sill,front+1.353f});
        vec3 maple=rgb(0xb57950);
        bar(0,.422f,0,1.973f,.844f,.543f,wood);
        bar(0,.843f,0,2.117f,.1f,.675f,maple);
        bar(0,.114f,0,2.009f,.194f,.586f,rosewood);
        bar(0,.791f,.289f,2.034f,.037f,.047f,brass,Metal);
        for(int i=-1;i<=1;i++){
            float x=i*.625f;
            face(x,.483f,.273f,.570f,.504f,maple);
            fillet(x,.483f,.278f,.493f,.437f,.029f,wood);
            medallion({x,.487f,.281f},.162f,wood,Wood);
            medallion({x,.487f,.284f},.131f,rgb(0x983a31),Lacquer);
            g.sign({x,.487f,.287f},vec2(.192f),16+3*design+1-i,ivory);
        }
        if(design==1){
            wineJar({-.749f,.894f,-.034f},1.54f,west?jade:rgb(0x703b2c));
            teaTray({.612f,.894f,-.040f});
        }else{
            clothStack({-.708f,.894f,-.028f},west?1:4,.546f);
            for(int i=-1;i<=1;i++){
                vec3 p{.454f+.155f*i,.896f,-.116f};
                vec3 thread=i==0?jade:i<0?brass:rgb(0xb54835);
                g.beam(p,p+up(.26f),.026f,maple);
                g.beam(p+up(.022f),p+up(.208f),.061f,thread,Satin);
                for(float t:{.018f,.218f})g.beam(p+up(t-.009f),p+up(t+.009f),.069f,rosewood);
            }
        }
        // Open ledger, ruled leaves, spine and an ink brush.
        for(float k:{-1.f,1.f}){
            float x=-.156f+.11f*k;
            bar(x,.91f,.067f,.217f,.032f,.306f,ivory,Cloth);
            for(int j=-2;j<=2;j++)
                bar(x+.035f*j,.928f,.071f,.003f,.002f,.261f,lacquer,Cloth);
        }
        g.beam({.135f,.903f,.253f},{.421f,.903f,.187f},.008f,maple,Bamboo);
        g.barrier(up(.446f),{2.117f,.892f,.675f});
    }

    void riverScroll(vec3 center,bool west){
        // Small hanging scroll, mounted in silk. The motif is a few layered
        // silhouettes made here in the shop's frame using the existing atlas.
        Frame scroll(g,center);
        vec3 textile=design==1?rgb(0x486862):rgb(0x9f5546);
        face(0,0,0,2.116f,1.246f,textile,Satin);
        fillet(0,0,.002f,2.025f,1.153f,.016f,brass,Gold);
        face(0,0,.005f,1.916f,1.072f,ivory,Cloth);
        for(float k:{-1.f,1.f}){
            g.beam({-1.163f,k*.608f,.012f},{1.163f,k*.608f,.012f},.029f,rosewood);
            g.beam({1.073f*k,.606f,.012f},{0,.817f,0},.007f,lacquer,Cloth,true);
        }
        float sign=west?-1.f:1.f;
        medallion({.451f*sign,.254f,.012f},.112f,rgb(0xd96a42),Cloth,16);
        for(int layer=0;layer<3;layer++){
            vec3 pigment=glm::mix(rgb(0x9aada2),rgb(0x335454),layer*.5f);
            float z=.016f+.004f*layer,line=-.106f-.083f*layer;
            auto peak=[&](int j){
                float x=1.916f*(j/20.f-.5f);
                float tone=cosf(x*7.3f+layer*.9f)+.32f*sinf(x*12.5f+layer*2.7f);
                return vec3{x,line+.08f+.168f*std::abs(tone)*(.388f+.731f*std::abs(x)),z};
            };
            for(int i=0;i<20;i++){
                vec3 a=peak(i),b=peak(i+1);
                g.panel({a.x,line,z},{b.x,line,z},b,a,pigment,Cloth);
            }
        }
        vec3 boat{-.385f*sign,-.401f,.018f};
        g.panel(boat-dx(.224f),boat+dx(.213f),boat+dx(.13f)-up(.042f),boat-dx(.143f)-up(.039f),rosewood,Cloth);
        g.panel(boat-up(.012f),boat+up(.201f),boat+dx(.146f*sign)+up(.041f),boat,rosewood,Cloth);
        for(int i=0;i<2;i++)g.sign({-.831f*sign,.389f-i*.149f,.036f},vec2(.124f),8+i,rosewood);
        face(-.831f*sign,.099f,.039f,.078f,.079f,rgb(0xb83d28),Lacquer);
    }

    void adorn(bool west){
        float east=w-wallDepth,back=-d+wallDepth;
        riverScroll({-.086f,level+.981f,back+.031f},west);
        // A hanging pennant at the foot of the stairs helps the player
        // recognize the route from the threshold. Read the lettering top down.
        {
            Frame sign(g,{-east+.078f,1.707f,back+flight+lowerCount*tread+.213f},PI*.5f);
            vec3 tone=design==1?rgb(0x9f3727):rgb(0x26635b);
            bar(0,0,0,.533f,1.217f,.018f,tone,Satin);
            fillet(0,0,.016f,.478f,1.146f,.021f,brass,Gold);
            for(float y:{-.603f,.603f})bar(0,y,.011f,.641f,.046f,.056f,rosewood);
            for(int j=0;j<3;j++)g.sign({0,.334f*(1-j),.019f},vec2(.281f),16+3*design+j,ivory);
        }
        // A paneled cabinet supporting the far end of the staircase closes
        // the stringer's exposed end without blocking the upper landing.
        float side=-east+flight+upperCount*tread;
        float front=back+flight;
        vec3 timber=rgb(0x8d5437);
        g.barrier({(side+east)*.5f,(sill+level-.222f)*.5f,back+.595f},
                  {east-side,level-sill-.222f,1.19f});
        bar((side+east)*.5f,1.747f,back+.528f,east-side,3.178f,1.056f,timber);
        bar((side+east)*.5f,level-.291f,front-.061f,east-side,.145f,.143f,timber);
        for(float k:{-1.f,1.f}){
            float wide=(east-side)*.5f-.065f;
            float x=.5f*(side+east)+.25f*k*(east-side);
            bar(x,1.533f,front-.122f,wide,2.605f,.09f,wood);
            for(float y:{.893f,2.171f}){
                fillet(x,y,front-.074f,wide-.083f,1.131f,.031f,timber);
                fillet(x,y,front-.069f,wide-.155f,1.064f,.009f,brass,Gold);
            }
            medallion({x-.359f*k*wide,1.538f,front-.065f},.076f,brass,Gold,10);
            bar(x-.359f*k*wide,1.478f,front-.047f,.028f,.124f,.027f,brass,Metal);
        }
    }

    void table(bool stool){
        const vec3 cherry=rgb(0xb16c43);
        bar(0,.706f,0,1.529f,.079f,.704f,cherry);
        bar(0,.644f,0,1.421f,.067f,.643f,wood);
        bar(0,.167f,0,1.341f,.052f,.048f,wood);
        for(float k:{-1.f,1.f}){
            float x=.649f*k;
            bar(x,.163f,0,.067f,.055f,.566f,wood);
            for(float side:{-1.f,1.f}){
                float z=side*.255f;
                g.beam({x,.67f,z},{1.047f*x,0,z*1.084f},.044f,wood,Wood,true);
                g.beam({x,.436f,z},{x*.617f,.621f,z},.018f,cherry,Wood,true);
            }
        }
        g.barrier(up(.378f),{1.535f,.756f,.716f});
        if(stool){
            Frame chair(g,{.235f,0,.652f},-.168f);
            bar(0,.419f,0,.496f,.069f,.429f,cherry);
            bar(0,.475f,0,.438f,.055f,.372f,design==5?jade:lacquer,Satin);
            for(float x:{-.176f,.176f})for(float z:{-.151f,.151f})
                bar(x,.196f,z,.067f,.392f,.063f,wood);
            g.barrier(up(.251f),{.499f,.502f,.438f});
        }
    }
    void weaver(){
        // A small table loom. The warp travels over the far roller, through
        // the raised heddle, past the shuttle and down the cloth beam.
        vec3 oak=rgb(0xc28748),blue=rgb(0x316a78),red=rgb(0xb64e42);
        for(float k:{-1.f,1.f}){
            float x=k*.548f;
            bar(x,.117f,0,.087f,.234f,.617f,oak);
            bar(x,.347f,-.179f,.082f,.694f,.093f,wood);
            g.beam({x,.142f,.222f},{x,.524f,-.18f},.036f,oak,Wood,true);
            g.beam({x*.893f,.643f,-.165f},{x*.893f,.397f,.021f},.009f,ivory,Cloth,true);
        }
        for(int i=0;i<2;i++){
            vec3 p=i?vec3(0,.54f,-.18f):vec3(0,.176f,.251f);
            g.beam(p-dx(.657f),p+dx(.657f),.063f,oak);
            for(float k:{-1.f,1.f})g.beam(p+dx(.647f*k),p+dx(.683f*k),.083f,brass,Metal);
        }
        g.beam({-.597f,.643f,-.165f},{.597f,.643f,-.165f},.027f,wood,Wood,true);
        bar(0,.393f,.022f,1.017f,.052f,.058f,oak);
        for(int i=0;i<33;i++){
            float x=(i-16)*.027f;
            vec3 a{x,.588f,-.15f},b{x,.253f,.253f};
            g.panel(a-dx(.006f),a+dx(.006f),b+dx(.006f),b-dx(.006f),i%3==0?red:ivory,Satin);
        }
        g.beam({-.251f,.289f,.107f},{.294f,.315f,.142f},.028f,lacquer,Wood,true);
        for(int j=0;j<15;j++){
            auto cloth=[&](int k){
                float t=k/15.f;
                return vec3{(t-.5f)*.906f,.237f,.317f+.013f*sinf(t*8*PI)};
            };
            vec3 a=cloth(j),b=cloth(j+1);
            g.panel(a,b,b-up(.632f),a-up(.632f),j%7==0?red:j%7==6?brass:blue,Satin);
            for(float y:{.449f,.508f,.534f})
                g.panel(a-up(y)+dz(.007f),b-up(y)+dz(.007f),b-up(y+.014f)+dz(.007f),
                        a-up(y+.014f)+dz(.007f),ivory,Satin);
        }
    }
    void embroidery(){
        vec3 center{-.166f,.456f,.012f};
        for(float sign:{-1.f,1.f}){
            float x=center.x+sign*.414f;
            bar(x,.239f,.015f,.041f,.478f,.051f,wood);
            bar(x,.022f,.015f,.066f,.043f,.367f,wood);
            g.beam({x,.46f,.033f},{x,.46f,.086f},.037f,brass,Metal);
        }
        medallion(center,.411f,lacquer,Wood,28);
        medallion(center+dz(.013f),.381f,brass,Gold,28);
        medallion(center+dz(.018f),.367f,ivory,Satin,28);
        // Silk flowering branch. Offset each raised group of stitches
        // slightly from the taut linen to keep the leaf tips legible.
        auto stem=[&](vec2 a,vec2 b){
            vec3 s=center+vec3(a,.023f),e=center+vec3(b,.023f);
            vec3 n=glm::normalize(glm::cross(e-s,dz(1)))*.012f;
            g.panel(s+n,s-n,e-.32f*n,e+.32f*n,rosewood,Cloth);
        };
        stem({-.243f,-.266f},{.157f,.144f});
        stem({-.127f,-.144f},{.211f,-.091f});
        stem({.018f,.016f},{-.084f,.196f});
        for(vec2 tip:{vec2(.159f,.146f),vec2(.205f,-.094f),vec2(-.088f,.199f)}){
            vec3 v=center+vec3(tip,.03f);
            for(int i=0;i<5;i++){
                float a=i*2.f*PI/5;
                medallion(v+vec3(.044f*cosf(a),.044f*sinf(a),.001f*i),.043f,
                          i%2?rgb(0xbb4250):rgb(0xe67b75),Satin,8);
            }
            medallion(v+dz(.007f),.023f,brass,Gold,8);
        }
        clothStack({.517f,0,-.013f},3,.342f);
    }
    void zither(){
        // Lacquered soundboard, raised bridges, seven strings and thirteen hui.
        const vec3 body=rgb(0x632d22);
        bar(0,.087f,0,1.231f,.105f,.229f,body,Lacquer);
        for(float side:{-1.f,1.f}){
            bar(side*.485f,.023f,0,.075f,.047f,.173f,rosewood);
            bar(side*.571f,.148f,0,.026f,.031f,.189f,ivory,Lacquer);
            bar(.625f*side,.085f,0,.041f,.08f,.171f,brass,Metal);
        }
        for(int i=-3;i<=3;i++)g.beam({-.598f,.163f,.015f*i},{.598f,.163f,.023f*i},.0017f,ivory,Satin,true);
        for(int i=-6;i<=6;i++)bar(.084f*i,.141f,-.088f,.009f,.004f,.009f,ivory,Lacquer);
    }
    void loft(bool west){
        for(float k:{-1.f,1.f}){
            bool special=(k>0)==west;
            Frame studio(g,{(w-1.31f)*k,level,-.432f},PI);
            table(special||design==1);
            Frame top(g,up(.746f));
            if(design==5){
                if(special&&west)weaver();
                else if(special)embroidery();
                else{
                    clothStack({-.321f,0,-.051f},3,.563f);
                    clothStack({.363f,0,.021f},1,.549f);
                    clothStack({.372f,.238f,.018f},4,.491f);
                }
            }else if(special)zither();
            else{
                teaTray({.167f,0,.094f});
                wineJar({-.497f,0,-.086f},1.269f,west?jade:rgb(0x754837));
            }
        }
    }
    void interior(float z){
        roomShell(z);
        staircase();
        trusses(z);
        bool west=g.pos(vec3(0)).x<0;
        float front=-d+wallDepth+flight;
        shopShelves(front,west);
        counter(front,west);
        adorn(west);
        loft(west);
    }
