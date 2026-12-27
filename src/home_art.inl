    // Small, shop-specific still lifes. In this file +Z faces the aisle,
    // and the base plane is the real surface of the maple writing desk.
    void folios(vec3 p,int volume){
        Frame books(g,p,.085f);
        for(int n=0;n<3;n++){
            Frame book(g,up(.046f*n),-.087f*n);
            vec3 tint=n==1?jade:rgb(0x364158);
            bar(0,.023f,0,.245f,.037f,.317f,ivory,Cloth);
            for(float h:{.002f,.044f})bar(0,h,0,.252f,.004f,.321f,tint,Cloth);
            bar(.119f,.023f,0,.018f,.046f,.32f,tint,Satin);
            if(n==2){
                for(int i=-2;i<=2;i++)bar(.117f,.046f,.066f*i,.031f,.004f,.006f,brass,Cloth);
                Frame title(g,{-.073f,.047f,-.057f});
                g.frame=glm::rotate(g.frame,-.5f*PI,dx(1));
                face(0,0,0,.044f,.133f,ivory,Cloth);
                for(int i=0;i<3;i++)g.sign({0,.04f*(1-i),.001f},vec2(.036f),resident==None?16+volume*3+i:letter(i),rosewood);
            }
        }
    }
    void writingDesk(){
        vec3 stone=rgb(0x34383a),red=rgb(0x8f3425);
        folios({-.494f,0,-.053f},design);
        {
            Frame sheet(g,{-.079f,.006f,0},-.071f);
            g.frame=glm::rotate(g.frame,-.5f*PI,dx(1));
            face(0,0,0,.449f,.585f,ivory,Cloth);
            fillet(0,0,.001f,.402f,.546f,.004f,brass,Cloth);
            for(int i=0;i<2;i++)g.sign({.055f,.137f-.231f*i,.002f},vec2(.202f),8+i,stone);
            for(int i=0;i<3;i++)g.sign({-.133f,.018f-.067f*i,.002f},vec2(.06f),letter(i),stone);
            face(-.133f,-.195f,.003f,.053f,.051f,red,Lacquer);
        }
        bar(.301f,.022f,.113f,.172f,.044f,.217f,stone,Rock);
        bar(.301f,.045f,.112f,.128f,.006f,.17f,rosewood,Lacquer);
        vec3 holder{.518f,0,-.117f};
        g.beam(holder,holder+up(.241f),.102f,rgb(0xae753a),Bamboo);
        for(float y:{.027f,.211f})g.beam(holder+up(y),holder+up(y+.014f),.104f,rosewood);
        for(int i=-1;i<=1;i++){
            vec3 a=holder+up(.235f)+dx(.043f*i),b=a+vec3(.061f*i,.303f-.041f*i,.016f);
            g.beam(a,b,.012f,i==1?jade:brass,Bamboo);
            g.beam(b,b+up(.046f),.014f,red,Lacquer);
        }
        // Ink brush resting across the stone, down to the pointed tip.
        vec3 a{.542f,.061f,.151f},b{.225f,.061f,.106f};
        g.beam(a,b,.011f,brass,Bamboo);
        g.branch(b,{.151f,.051f,.096f},.018f,.002f,stone,Cloth,6);
    }
    void stoneBoard(){
        constexpr float pitch=.066f;
        bar(0,.038f,0,.609f,.076f,.609f,rgb(0xd39554));
        for(int i=-4;i<=4;i++){
            bar(i*pitch,.077f,0,.003f,.002f,8*pitch,rosewood);
            bar(0,.077f,i*pitch,8*pitch,.002f,.003f,rosewood);
        }
        // A nine-line board, with one stone per intersection.
        constexpr int play[][2]={{-2,2},{2,-2},{2,2},{-2,-2},{1,-2},{1,-1},{0,-1},
                                {1,0},{-3,-1},{-2,-1},{0,-2},{2,1},{1,2},{-2,-3}};
        const vec3 ink=rgb(0x343338);
        int n=0;
        for(const auto& p:play)
            g.oval({p[0]*pitch,.089f,p[1]*pitch},{.029f,.012f,.029f},(n++&1)?ivory:ink,Lacquer);
        for(float k:{-1.f,1.f}){
            vec3 a{k*.479f,0,.102f*k};
            g.branch(a,a+up(.09f),.072f,.118f,wood,Wood,10);
            g.beam(a+up(.075f),a+up(.084f),.115f,wood);
            for(int j=0;j<5;j++)
                g.oval(a+up(.088f)+radial(j*.4f*PI)*.056f,{.029f,.014f,.029f},k>0?ivory:ink,Lacquer);
        }
    }
    void foldingFan(bool warm){
        // Each alternate silk fold slopes back. Its gilt rim and bamboo
        // splint follow the same crease instead of hovering over the cloth.
        const vec3 silk=warm?rgb(0xcf6751):rgb(0x62928b);
        bar(0,.031f,0,.648f,.062f,.275f,wood);
        for(float k:{-1.f,1.f})bar(.191f*k,.131f,-.069f,.04f,.24f,.046f,brass,Metal);
        auto point=[](int k,float r){
            float angle=(k-9)*.132f;
            return vec3(r*sinf(angle),.067f+r*cosf(angle),r*(k%2?.013f:.071f));
        };
        for(int j=0;j<18;j++){
            auto strip=[&](float a,float b,vec3 color,Surface mat){
                g.panel(point(j,a),point(j+1,a),point(j+1,b),point(j,b),color,mat);
            };
            strip(.233f,.274f,wood,Bamboo);
            strip(.274f,.525f,silk*(j%2?.94f:1.1f),Satin);
            strip(.525f,.538f,brass,Gold);
            strip(.538f,.565f,silk*.63f,Satin);
        }
        for(int i=0;i<=18;i+=2)g.beam(point(i,0),point(i,.567f),.006f,brass,Bamboo,true);
        medallion({0,.067f,.026f},.027f,brass,Metal);
        for(int i=0;i<3;i++){
            vec3 p=point(11-i*2,.397f);p.z=.031f;
            g.sign(p,vec2(.09f),letter(i),ivory);
        }
        g.barrier({0,.322f,0},{1.045f,.644f,.136f});
    }
    void paintedVase(float x){
        Frame jar(g,{x,0,-.021f});
        const vec3 blue=rgb(0x425878);
        constexpr vec2 profile[]={{0,.089f},{.036f,.093f},{.156f,.148f},{.273f,.158f},
            {.319f,.148f},{.376f,.084f},{.446f,.064f},{.489f,.079f},{.496f,.064f},{.458f,.049f}};
        for(int i=0;i<9;i++)g.branch(up(profile[i].x),up(profile[i+1].x),
            profile[i].y,profile[i+1].y,i==0||i==4||i==7?blue:ivory,Porcelain,12);
        g.beam(up(.431f),up(.448f),.057f,blue*.46f,Porcelain);
        for(int j=0;j<6;j++){
            Frame stamp(g,{},j*PI/3);
            medallion({0,.215f,.154f},.072f,blue,Porcelain,8);
            g.sign({0,.215f,.156f},vec2(.095f),j%2?6:7,ivory);
        }
        g.barrier(up(.252f),{.314f,.504f,.314f});
    }
    void ledge(bool west,float side){
        // The sign, stock and tools can all be read from either entrance.
        if(design==4){
            teaTray({.179f,0,.059f});
            vec3 p{-.424f,0,-.018f};
            g.beam(p,p+up(.252f),.096f,jade,Lacquer);
            for(float y:{0.f,.223f})g.beam(p+up(y),p+up(y+.031f),.102f,brass,Gold);
            medallion(p+vec3(0,.133f,.097f),.073f,ivory,Cloth);
            g.sign(p+vec3(0,.133f,.099f),vec2(.102f),1,rosewood);
        }else if(design==2){
            if((side<0)==west){paintedVase(-.218f);paintedVase(.218f);}
            else foldingFan(west);
        }else if(design==0){
            if(west)writingDesk();
            else if(side<0)foldingFan(true);else stoneBoard();
        }else if(side<0){
            if(west)writingDesk();else zither();
        }else if(west)stoneBoard();
        else{
            folios({-.413f,0,-.034f},7);
            folios({-.061f,0,.076f},1);
            paintedVase(.394f);
        }
    }

    void dado(float x,float y,float length){
        if(length<.12f)return;
        face(x,y+.291f,.008f,length,.582f,wood);
        bar(x,y+.571f,.027f,length,.071f,.058f,wood*1.36f);
        bar(x,y+.068f,.026f,length,.132f,.055f,wood*.74f);
        int count=std::max(1,int(std::round(length/.813f)));
        float pitch=length/count;
        for(int i=0;i<count;i++){
            float u=x+(i+.5f-count*.5f)*pitch;
            fillet(u,y+.332f,.012f,pitch-.086f,.319f,.023f,wood*1.44f);
        }
    }
    void lightBox(float x,float y,float width,float tall){
        // A shallow inner frame fitted behind the exterior sash. On the
        // stair side it has no projecting sill to catch a moving shoulder.
        face(x,y,.014f,width,tall,rgb(0xd1c6a7),ArtGlass);
        fillet(x,y,.018f,width+.116f,tall+.124f,.081f,wood);
        float pitch=width/4;
        for(int i=-1;i<=1;i++)face(x+pitch*i,y,.022f,.031f,tall,wood);
        for(float k:{-1.f,1.f}){
            face(x,y+tall*.276f*k,.026f,width,.037f,wood);
            face(x,y+tall*.328f*k,.027f,width,.021f,wood);
            for(float s:{-1.f,1.f})
                medallion({x+s*pitch*1.42f,y+k*tall*.39f,.029f},.064f,jade,ArtGlass,4);
        }
    }
    void lineRoom(float east,float back,float front){
        bool west=g.pos(vec3(0)).x<0;
        for(float k:{-1.f,1.f}){
            Frame lining(g,{k*(east-.003f),0,0},-k*PI*.5f);
            float from=back+.079f,to=-.736f;
            if(!passageSide||k==passageSide){
                dado(k*.5f*(from+to),sill,to-from);
                bar(k*(to-.081f),1.669f,.062f,.119f,2.97f,.126f,wood);
                bar(k*.5f*(from+to),level-.438f,.054f,to-from,.127f,.109f,wood);
                if((design==0||resident==Scholar||resident==Music)&&k<0)
                    riverScroll({k*.5f*(from+to),1.657f,.012f},west);
                else lightBox(k*.5f*(from+to),1.668f,std::min(to-from-.32f,1.912f),1.341f);
            }
            if(!openLoft())continue;
            float length=front-back;
            bar(k*(back+front)*.5f,height-.284f,.044f,length,.164f,.093f,wood);
            if(k==passageSide){
                float lower=passageZ-.875f,upper=passageZ+.875f;
                dado(k*.5f*(lower+back),level,lower-back);
                dado(k*.5f*(upper+front),level,front-upper);
            }
            for(float u:{-.715f,-.285f}){
                float at=u*d;
                if(k==passageSide&&std::abs(at-passageZ)<1.544f)continue;
                lightBox(k*at,level+1.426f,1.139f,1.186f);
            }
        }
        if(!openLoft())return;
        {
            Frame reveal(g,{0,level,front-wallDepth-.007f},PI);
            for(float k:{-1.f,1.f}){
                float width=east-1.167f;
                dado(k*(east-.5f*width),0,width);
                lightBox(k*w*.631f,1.441f,w*.424f,1.455f);
            }
        }
        {
            Frame rearWall(g,{0,level,back+.004f});
            float x=passageSide*.997f;
            dado(0,0,2*east-.121f);
            riverScroll({x,1.558f,.035f},west);
            for(float k:{-1.f,1.f}){
                float u=k*w*.584f;
                if(std::abs(u-x)>1.79f)lightBox(u,1.432f,w*.367f,1.292f);
            }
        }
    }
