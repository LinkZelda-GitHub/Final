    // A second route through shops and residences links the stone quay to
    // both back lanes. The rear shutters are folded back against the jambs.
    void backPassage(float east,float back) {
        constexpr float gap=.883f,head=2.394f;
        float y=openLoft()?height:level;
        float pos=.5f*(back-d);
        for(float k:{-1.f,1.f}){
            float span=w-gap,x=k*(gap+.5f*span);
            bar(x,y*.5f,pos,span,y,wallDepth,finish,masonry);
            g.barrier({x,y*.5f,pos},{span,y,wallDepth});
            bar(k*(gap+.017f),head*.5f,pos,.105f,head,.264f,wood);
            bar(k*(gap+.017f),.264f,pos,.146f,.528f,.289f,granite,Rock);
            bar(k*(gap+.178f),1.265f,back+.028f,.259f,2.212f,.056f,wood);
            for(float h:{.718f,1.761f})
                fillet(k*(gap+.178f),h,back+.06f,.209f,.905f,.021f,brass,Metal);
            bar(k*(east-.055f),.5f*y,back+.052f,.109f,y,.104f,wood);
            float glass=k*.61f*w;
            face(glass,1.649f,back+.006f,1.03f,1.226f,rgb(0xf4dfb9),ArtGlass);
            fillet(glass,1.649f,back+.014f,1.127f,1.316f,.074f,wood);
            for(int i=-1;i<=1;i++)face(glass+.231f*i,1.649f,back+.019f,.033f,1.195f,wood);
            for(float line:{1.276f,2.022f})face(glass,line,back+.024f,1.016f,.037f,wood);
        }
        bar(0,.5f*(head+y),pos,gap*2,y-head,wallDepth,finish,masonry);
        bar(0,head,pos,2*gap+.288f,.152f,.321f,wood);
        bar(0,.5f*sill,pos,2*gap,sill,wallDepth,granite,Rock);
        g.stairs({0,0,-d-.433f},{0,sill,-d},2.092f,1,"穿堂后门",Rock);
        g.deck({0,sill,pos},2*gap,wallDepth,"穿堂后门");
        // Reverse the lettering once, so the lintel reads right to left
        // from the back lane just as it does on the main street.
        Frame plaque(g,{0,2.828f,-d-.053f},PI);
        bar(0,0,0,1.353f,.429f,.081f,wood);
        fillet(0,0,.044f,1.277f,.365f,.019f,brass,Gold);
        for(int j=0;j<3;j++)g.sign({(1-j)*.389f,0,.046f},vec2(.264f),letter(j),ivory);
    }

    // Both ends author one threshold. The second building spans the true
    // gap between them, so changing either lot width keeps the deck flush.
    void upperWall(float k,float front,float back){
        float x=(w-.5f*wallDepth)*k,h=height-level;
        auto wall=[&](float a,float b){
            if(b<=a)return;
            vec3 p{x,level+.5f*h,.5f*(a+b)},size{wallDepth,h,b-a};
            g.box(p,size,finish,masonry);
            g.barrier(p,size);
        };
        if(k!=passageSide){wall(back,front);return;}
        constexpr float gap=.791f,top=2.311f;
        wall(back,passageZ-gap);
        wall(passageZ+gap,front);
        bar(x,level+.5f*(h+top),passageZ,wallDepth,h-top,2*gap,finish,masonry);
        bar(x,level+top,passageZ,.287f,.142f,2*gap+.267f,wood);
        bar(x,level-.109f,passageZ,wallDepth,.218f,2*gap,rgb(0xa87447));
        for(float side:{-1.f,1.f}){
            float at=passageZ+gap*side;
            bar(x,level+.5f*top,at,.267f,top,.127f,wood);
            g.barrier({x,level+.5f*top,at},{.267f,top,.127f});
            bar(x,level+.087f,at,.285f,.174f,.156f,granite,Rock);
            bar(x,level+2.187f,at,.303f,.042f,.184f,brass,Metal);
        }
        bool tea=g.pos({0,0,0}).x>0;
        // From inside either room, the name over the opening is the
        // destination. The shop's own name is on the street and rear lintels.
        {
            int other=tea?(design==4?1:4):(design==5?0:5);
            Frame plaque(g,{x-k*.168f,level+top,passageZ},-k*PI*.5f);
            bar(0,0,0,1.083f,.298f,.057f,tea?jade*.72f:rosewood,Lacquer);
            fillet(0,0,.032f,1.025f,.257f,.013f,brass,Gold);
            for(int i=0;i<3;i++)g.sign({(1-i)*.306f,0,.036f},vec2(.206f),16+3*other+i,ivory);
        }
        const char* name=tea?"茶香连廊":"绣桥连廊";
        float span=0;
        for(const auto& link:g.decks){
            if(!link.label||std::string(link.label)!=name)continue;
            vec2 p=link.area.center;
            vec3 q=vec3(glm::inverse(g.frame)*vec4(p.x,link.height,p.y,1));
            if(std::abs(q.z-passageZ)<.002f&&std::abs(q.y-level)<.002f)
                span=k*(q.x-x)-wallDepth;
            break;
        }
        g.deck({x,level,passageZ},wallDepth,2*gap,name);
        if(span<=0)return;
        Frame bridge(g,{k*(w+span*.5f),level,passageZ});
        float r=span*.5f;
        floorBoards(-r,r,-gap,gap,0,name);
        // Tiled canopy, open timber supports and low side rails keep the
        // view down the slot to the river clear from both directions.
        // Continue the rain mask across both jambs to the interior faces.
        g.shelter({0,2.41f,0},span+2*wallDepth,2*gap);
        for(float side:{-1.f,1.f}){
            float z=side*(gap-.045f);
            galleryRail({-r,0,z},{r,0,z});
            bar(0,-.174f,z,span,.177f,.145f,wood);
            bar(0,2.256f,z,span,.192f,.137f,wood);
            bar(0,2.282f,z+side*.071f,span,.029f,.022f,brass,Metal);
            for(float edge:{-1.f,1.f}){
                bar((r-.043f)*edge,1.135f,z,.117f,2.27f,.118f,wood);
                g.beam({edge*r,1.858f,z},{edge*(r-.396f),2.192f,z},.051f,wood,Wood,true);
                g.beam({edge*r,-.812f,z},{edge*(r-.531f),-.195f,z},.066f,wood,Wood,true);
            }
            vec3 a{0,2.327f,side*1.053f},b{0,2.69f,0};
            g.panel(a-dx(side*r),a+dx(side*r),b+dx(side*r),b-dx(side*r),slate,Tile,{span,1.117f});
            bar(0,2.294f,side*1.029f,span,.086f,.113f,slate,Trim);
        }
        bar(0,2.688f,0,span,.112f,.144f,slate,Trim);
        bar(0,2.364f,0,span,.111f,.134f,wood);
        ceilingLight({0,2.315f,0},.63f);
    }

    // Cantilevered bays on the tea room and the music room. The limits
    // leave the overhead wires and lamps outside the reach of a sleeve.
    void balustrade(float z){
        constexpr float width=2.37f;
        float depth=design==4?1.017f:1.231f;
        float half=width*.5f-.046f,lip=z+depth-.051f;
        g.deck({0,level,z+.5f*depth},width,depth,balconyName());
        bar(0,level-.104f,z+.5f*depth,width,.208f,depth,granite,Rock);
        bar(0,level-.148f,lip+.067f,width+.047f,.109f,.071f,wood);
        galleryRail({-half,level,lip},{half,level,lip});
        for(float k:{-1.f,1.f}){
            galleryRail({k*half,level,z},{k*half,level,lip});
            g.beam({k*half,level-.549f,z},{k*half,level-.21f,lip-.091f},.061f,wood,Wood,true);
        }
    }

    void passageStair(float front,float east,float back){
        // Paired flights turn at the rear, away from the passage. The top
        // and bottom arrive beside one another in front of the display.
        constexpr int count=9;
        constexpr float span=1.048f;
        float k=-passageSide,cut=east-2*span,edge=back+span;
        float start=edge+(design==4?.257f:.273f)*count;
        float inner=k*(cut+.5f*span),outer=k*(east-.5f*span),middle=k*(east-span);
        float half=(level+sill)*.5f;
        const char* label=terrace?"云水居 · 木梯":design==4?"兰亭茶 · 木梯":"听雨阁 · 木梯";
        vec3 low{inner,sill,start},one{inner,half,edge},two{outer,half,edge},top{outer,level,start};
        g.stairs(low,one,span,count,label);
        g.stairs(two,top,span,count,label);
        vec3 turn{middle,half,back+.5f*span};
        g.deck(turn,2*span,span,label);
        bar(middle,half-.056f,turn.z,2*span,.112f,span,rgb(0xab7041));
        bar(middle,.5f*(half+sill-.112f),turn.z,2*span,half-sill-.112f,span,wood);
        g.barrier({middle,.5f*(half+sill-.112f),turn.z},{2*span,half-sill-.112f,span});
        stairRail(low,one,count,dx(-k),span);
        stairRail(two,top,count,dx(-k),span);
        // The high stringer descends to a closed cabinet at its lower face.
        bar(outer,.5f*(sill+level-.222f),start-.091f,span,level-.222f-sill,.178f,wood);
        g.barrier({outer,.5f*(sill+level-.222f),start-.091f},{span,level-.222f-sill,.178f});
        for(float y:{.962f,2.491f}){
            fillet(outer,y,start+.002f,span-.126f,1.39f,.036f,lacquer);
            fillet(outer,y,start+.004f,span-.212f,1.311f,.015f,brass,Metal);
        }
        g.sign({outer,1.686f,start+.008f},vec2(.34f),16+3*design,ivory);
        float lip=k*(cut-.039f);
        galleryRail({lip,level,back},{lip,level,start+.048f});
        galleryRail({lip,level,start+.048f},{middle,level,start+.048f});
        float left=k>0?-east:-cut,right=k>0?cut:east;
        floorBoards(left,right,back,front,level,loftName());
        floorBoards(k>0?cut:-east,k>0?east:-cut,start,front,level,loftName());
        if(terrace)return;
        ledge(0,height-.093f,.5f*(front+back),2*east,.119f,front-back,molding,Plaster);
        for(float z:{back+.734f,-.649f})
            ledge(0,height-.227f,z,2*east,.171f,.181f,wood,Wood);
        ceilingLight({passageSide*.54f,height-.31f,-.649f},.92f);
        ceilingLight({passageSide*.997f,height-.31f,back+.734f},.74f);
        Frame studio(g,{passageSide*.997f,level,back+.735f});
        table(true);
        Frame desk(g,up(.746f));
        if(design==4)teaTray({0,0,0});
        else zither();
    }

    void walkThrough(float z){
        float east=w-wallDepth,back=-d+wallDepth;
        float front=openLoft()?z:0.f;
        g.shelter({0,openLoft()?height-.01f:level-.223f,(back+front)*.5f},2*east,front-back);
        for(float k:{-1.f,1.f}){
            vec3 p{k*(w-.5f*wallDepth),.5f*level,.5f*back},size{wallDepth,level,-back};
            g.box(p,size,finish,masonry);
            g.barrier(p,size);
            if(openLoft())upperWall(k,z,back);
        }
        backPassage(east,back);
        floorBoards(-east,east,back,0,sill,shopName());
        if(!upper&&!terrace)ledge(0,level-.111f,.5f*back,2*east,.222f,-back,wood,Wood);
        if(passageSide)passageStair(z,east,back);
        lineRoom(east,back,z);
        for(float at:{back+.744f,-1.145f}){
            float end=passageSide?east-2.096f:east;
            float x=passageSide*(east-end)*.5f;
            ledge(x,level-.318f,at,east+end,.189f,.171f,wood,Wood);
            if(resident==None||at< -2.f)ceilingLight({0,level-.411f,at},.93f);
        }
        if(resident!=None){furnishHome(east,back);return;}
        bool west=g.pos(vec3(0)).x<0;
        for(float k:{-1.f,1.f}){
            if(passageSide&&k!=passageSide)continue;
            Frame desk(g,{k*(east-.669f),sill,back*.5f-.367f},-k*PI*.5f);
            table(true);
            Frame top(g,up(.746f));
            ledge(west,k);
        }
    }
