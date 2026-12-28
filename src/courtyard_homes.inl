    // The residential bays retain their granite jambs, blue street numbers
    // and horizontal timber screens. Parts follow the same two tracks as
    // the shop shutters, including the front and back finger pulls.
    void houseSign(){
        for(float k:{-1.f,1.f}){
            bar(k*1.008f,1.31f,-.171f,.195f,2.62f,.449f,granite,Rock);
            bar(k*1.014f,.241f,-.154f,.253f,.482f,.424f,granite*.81f,Rock);
        }
        bar(0,2.592f,-.122f,2.235f,.124f,.472f,granite,Rock);
        bar(0,2.826f,.059f,1.268f,.378f,.143f,wood);
        fillet(0,2.826f,.133f,1.21f,.315f,.014f,brass,Gold);
        for(int i=0;i<3;i++)g.sign({.359f*(1-i),2.826f,.136f},vec2(.238f),letter(i),ivory);
    }
    void homeScreen(Door& door){
        auto& parts=door.leaves;
        parts.clear();
        const float span=door.width*.5f,h=door.height;
        for(float k:{-1.f,1.f}){
            vec3 center{k*span*.5f,sill,.15f};
            auto part=[&](float x,float y,float z,float u,float v,float t,vec3 color,Surface s=Wood){
                auto m=g.frame*translate(center+vec3(x,y,z));
                parts.push_back({glm::scale(m,{u,v,t}),vec4(color,float(s)),{}});
            };
            for(float s:{-1.f,1.f}){
                part(s*(span-.064f)*.5f,h*.5f,0,.064f,h-.009f,.082f,wood);
                float x=-k*(span*.5f-.032f);
                part(x,.948f,s*.048f,.056f,.206f,.014f,brass,Metal);
                part(x,.948f,s*.064f,.022f,.142f,.023f,wood,Wood);
            }
            float width=span-.128f;
            part(0,.472f,0,width,.909f,.04f,wood*1.32f);
            for(float y:{.082f,.959f,h-.055f})part(0,y,0,width,.086f,.08f,wood);
            for(int i=0;i<7;i++)part(0,1.091f+i*.169f,0,width,.041f,.047f,wood*1.24f);
            for(int i=0;i<2;i++){
                float x=.25f*width*(i?1:-1);
                part(x,.52f,.025f,width*.42f,.709f,.011f,wood*.73f);
                part(x,.52f,.034f,width*.36f,.643f,.007f,wood);
            }
        }
    }

    void supper(){
        // Lacquer tray, porcelain rice bowls, chopsticks and a woven
        // bamboo steamer. All the dishes rest on the real tray surface.
        bar(0,.019f,0,1.288f,.038f,.571f,lacquer,Lacquer);
        for(float k:{-1.f,1.f}){
            vec3 a{.42f*k,.038f,-.043f};
            g.branch(a,a+up(.112f),.067f,.139f,ivory,Porcelain,12);
            g.branch(a+up(.105f),a+up(.119f),.139f,.142f,rgb(0x485779),Porcelain,12);
            g.oval(a+up(.115f),{.128f,.051f,.128f},ivory,Porcelain);
            bar(.413f*k,.054f,.166f,.054f,.032f,.097f,jade,Porcelain);
            for(float z:{.146f,.184f})bar(.413f*k,.076f,z,.342f,.012f,.013f,wood,Bamboo);
        }
        g.beam(up(.038f),up(.144f),.232f,rgb(0xcb975f),Bamboo);
        for(float y:{.042f,.132f})g.beam(up(y),up(y+.017f),.236f,wood);
        for(int i=0;i<6;i++)g.oval(up(.184f)+radial(i*PI/3)*.139f,{.064f,.054f,.064f},ivory,Cloth);
        g.oval(up(.194f),{.066f,.061f,.066f},rgb(0xe3ac80),Cloth);
    }
    void furnishHome(float east,float back){
        float side=resident==Brewer||resident==Fan||resident==Chess?1.f:-1.f;
        float mid=back*.5f-.387f;
        {
            Frame studio(g,{side*(east-.683f),sill,mid},-side*PI*.5f);
            table(true);
            Frame top(g,up(.746f));
            switch(resident){
                case Weaver:weaver();break;
                case Brewer:
                    wineJar({-.427f,0,-.037f},1.568f,jade);
                    wineJar({.047f,0,.085f},1.243f,rgb(0x854d38));
                    wineJar({.423f,0,-.018f},1.306f,rgb(0x404e57));break;
                case Scholar:writingDesk();break;
                case Chess:stoneBoard();break;
                case Fan:foldingFan(false);break;
                case Kitchen:supper();break;
                case Music:zither();break;
                default:break;
            }
        }
        // A low bench and storage chest leave a straight passage from
        // the quay to the back lane, even beside the pulled-out stool.
        Frame wall(g,{-side*(east-.413f),sill,mid},side*PI*.5f);
        bar(0,.217f,0,2.373f,.434f,.522f,wood);
        bar(0,.455f,0,2.448f,.059f,.578f,wood*1.392f);
        for(int i=-1;i<=1;i++){
            float x=i*.774f;
            fillet(x,.24f,.264f,.681f,.277f,.024f,wood*1.513f);
            medallion({x,.241f,.267f},.043f,brass,Metal);
        }
        bar(.384f,.522f,0,1.475f,.076f,.481f,design==6?jade:lacquer,Satin);
        g.barrier(up(.279f),{2.448f,.558f,.578f});
        if(resident==Scholar||resident==Music)folios({-.707f,.485f,-.036f},design);
        else if(resident==Weaver||resident==Fan)clothStack({-.708f,.485f,0},resident==Fan?4:1);
        else{
            Frame tray(g,{-.686f,.485f,0});
            teaTray({});
        }
    }

    void roofGarden(){
        // The single-storey west bay faces the stone bridge. A low tiled
        // parapet replaces its gable, with a rain hood over the stairwell.
        float east=w-wallDepth,back=-d+wallDepth,side=w-wallDepth*.5f;
        float cut=east-2.096f,start=back+1.048f+.273f*9;
        const vec3 pale=rgb(0xd7d2bf);
        for(float k:{-1.f,1.f}){
            float x=k*side,z=k>0?-.058f:back-.09f;
            bar(x,level+.043f,-.5f*d,.18f,.53f,d,pale,Plaster);
            bar(0,level+.043f,z,2*east,.53f,.18f,pale,Plaster);
            bar(x,level+.31f,-.5f*d,.275f,.094f,d,greenTile,Trim);
            bar(0,level+.31f,z,2*east,.094f,.275f,greenTile,Trim);
            for(float s:{-1.f,1.f}){
                vec3 p{side*s,level,z};
                g.box(p+up(.512f),{.229f,1.024f,.229f},pale,Plaster);
                g.box(p+up(1.045f),{.304f,.092f,.304f},greenTile,Trim);
            }
            for(float y:{.448f,.867f,.96f}){
                float thickness=y>.938f?.083f:.041f;
                bar(0,level+y,z,2*side,thickness,thickness,wood);
                bar(x,level+y,-.5f*d,thickness,thickness,d-.111f,wood);
            }
            for(int i=1;i<25;i++)bar((i/12.f-1)*side,level+.649f,z,.039f,.594f,.044f,wood);
            for(int i=1;i<22;i++)bar(x,level+.649f,(-d+.148f)*i/22.f-.058f,.044f,.594f,.039f,wood);
            g.barrier({0,level+.512f,z},{2*w,1.024f,.238f});
            g.barrier({x,level+.512f,-.5f*d},{.238f,1.024f,d});
        }
        float left=cut-.044f,right=east+.066f,mid=(left+right)*.5f;
        float front=start+.097f,rear=back-.039f;
        float span=right-left,depth=front-rear;
        g.shelter({mid,level+2.393f,.5f*(front+rear)},span+.345f,depth+.34f);
        for(float x:{left,right}){
            for(float z:{rear,front}){
                vec3 p{x,level,z};
                g.box(p+up(1.17f),{.118f,2.34f,.118f},wood);
                g.barrier(p+up(1.17f),{.146f,2.34f,.146f});
                g.box(p+up(2.12f),{.172f,.112f,.17f},brass,Metal);
                g.beam(p+up(1.926f),p+up(2.266f)+dx(x<mid?.428f:-.428f),.048f,wood,Wood,true);
            }
            float outer=x+(x<mid?-.243f:.243f);
            vec3 a{outer,level+2.284f,rear-.23f},b{mid,level+2.746f,a.z};
            vec3 v=dz(depth+.46f);
            if(x<mid)g.panel(a,a+v,b+v,b,greenTile,Tile,{depth+.46f,1.49f});
            else g.panel(a,b,b+v,a+v,greenTile,Tile,{1.49f,depth+.46f});
            bar(x,level+2.301f,.5f*(front+rear),.143f,.154f,depth+.384f,wood);
            bar(outer,level+2.266f,.5f*(front+rear),.114f,.084f,depth+.477f,greenTile,Trim);
        }
        for(float z:{front,rear}){
            bar(mid,level+2.296f,z,span+.328f,.144f,.133f,wood);
            for(float k:{-1.f,1.f})
                g.beam({mid,level+2.709f,z},{mid+k*(span*.5f+.234f),level+2.246f,z},.064f,wood,Wood,true);
        }
        bar(mid,level+2.735f,.5f*(front+rear),.173f,.144f,depth+.58f,greenTile,Trim);
        ceilingLight({mid,level+2.232f,front},.77f);
        // A shaded flower trellis along one edge leaves the two views
        // towards the ridge and the canal open.
        float edge=-east+.391f,at=back*.5f;
        Frame arbor(g,{edge,level,at},PI*.5f);
        bar(0,.192f,0,2.617f,.384f,.568f,granite,Rock);
        bar(0,.373f,0,2.734f,.096f,.621f,greenTile,Trim);
        bar(0,.423f,0,2.587f,.038f,.539f,wood);
        g.barrier(up(1.131f),{2.742f,2.262f,.642f});
        for(float k:{-1.f,1.f}){
            for(float z:{-.181f,.184f})bar(1.146f*k,1.289f,z,.093f,1.816f,.093f,wood);
            bar(1.146f*k,2.088f,.122f,.131f,.098f,.981f,wood);
            bar(0,2.201f,.17f+k*.399f,2.865f,.145f,.098f,wood);
            g.beam({k*1.146f,1.832f,.184f},{k*1.146f,2.046f,.458f},.027f,wood,Wood,true);
        }
        for(int i=-4;i<=4;i++){
            ledge(i*.311f,2.313f,.172f,.103f,.09f,1.19f,wood,Wood);
            if(i%2==0){
                g.oval({i*.283f,.577f,.025f},{.284f,.316f,.218f},rgb(0x6b974b),Leaves,i,Sprigs);
                g.oval({i*.289f,2.351f,.227f},{.405f,.187f,.583f},rgb(0x578343),Leaves,i,Sprigs);
                vec3 flower{i*.293f,.747f+.067f*sinf(i),.113f};
                g.beam({flower.x,.442f,.026f},flower,.012f,rgb(0x48693e),Bamboo);
                mat4 bloom=glm::rotate(translate(flower),1.004f,dx(1))*turn(i*.64f);
                g.add(FlowerHead,glm::scale(bloom,vec3(.137f)),i==0?ivory:rgb(0xd96074),Petal);
            }
        }
    }
