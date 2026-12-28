#include "world.hpp"
#include "terrain.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
// Local +Z points out of a shop. All openings, trim and recessed displays
// share one metric facade coordinate system, independent of the lot width.
const vec3 slate=rgb(0x45504f), iron=rgb(0x36413f), granite=rgb(0x9d998d),
    brass=rgb(0xc39b5c), lacquer=rgb(0x87482d), jade=rgb(0x38635a),
    rosewood=rgb(0x472e24), ivory=rgb(0xf0e6d0), greenTile=rgb(0x537571);

struct Frontage {
    World& g;
    float w,d,level,height;
    int design;
    bool rear,upper,arcade,gallery,shop,terrace;
    // House names, door prompts and lantern glyphs use the same lettering.
    // The literals outlive the transient facade builder.
    enum Resident { Weaver, Brewer, Scholar, Chess, Fan, Kitchen, Music, None };
    struct HouseSign {const char* title;int letters[3];};
    static constexpr HouseSign residents[]={
        {"锦绣居 · 织户",{31,32,24}}, {"醉月楼 · 酒坊",{34,35,36}},
        {"云舟阁 · 书斋",{22,15,18}}, {"松月堂 · 棋室",{37,7,39}},
        {"风荷居 · 扇坊",{10,11,24}}, {"暖香楼 · 家宴",{12,13,36}},
        {"听风阁 · 琴舍",{16,10,18}}
    };
    Resident resident=None;
    int letter(int i) const {return resident==None?16+design*3+i:residents[resident].letters[i];}
    // In the two linked pairs the adjoining shops share a level, even though
    // the crests, bay widths and front setbacks are different on each lot.
    float passageSide=0,passageZ=0;
    vec3 wood,finish,molding;
    Surface masonry;
    bool throughHouse() const {return !rear&&!gallery;}
    bool openLoft() const {return shop&&upper&&(gallery||passageSide!=0);}
    bool stairBay(float k) const {return throughHouse()&&design==4&&k>0;}
    Frontage(World& world,float width,float depth,int type,bool back)
        : g(world),w(width*.5f),d(depth),design(type),rear(back) {
        upper=rear||design!=2;
        arcade=design==1||design==4||design==5||design==7;
        gallery=arcade&&(design==1||design==5);
        shop=!rear&&(arcade||design==0||design==2);
        level=arcade?3.56f:3.32f;
        height=level+(upper?g.rnd(2.85f,3.35f):.56f);
        vec3 site=g.pos(vec3(0));
        float x=site.x;
        terrace=!rear&&design==2&&x<0;
        if(!rear&&!shop){
            if(x<0)resident=site.z<0?(design==3?Weaver:Brewer):(design==3?Scholar:Chess);
            else resident=site.z>0?Music:design==3?Fan:Kitchen;
        }else if(shop){
            if(terrace){
                level=3.56f;
                passageSide=-1.f;
            }else if(x>0&&(design==1||design==4)){
                passageSide=design==1?1.f:-1.f;
                passageZ=x-9.52f;
            }else if(x<0&&(design==5||design==0)){
                passageSide=design==5?-1.f:1.f;
                passageZ=-x-8.70f;
                level=3.56f;
            }
        }
        wood=(design==1||design==4?jade*.77f:design==3?lacquer*.79f:rosewood)*g.rnd(.84f,1.14f);
        masonry=(design==0||design==2||design==3||design==5||design==8)?BlueBrick:Plaster;
        finish=(masonry==BlueBrick?rgb(0x777879):design==6?rgb(0xeceae4):rgb(0xe6daca))*g.rnd(.89f,1.04f);
        molding=ivory*(design==7?.86f:.96f);
    }
    void face(float x,float y,float z,float width,float tall,vec3 color,Surface s=Wood){
        vec3 p{x,y,z},a=dx(width*.5f),b=up(tall*.5f);
        g.panel(p-a-b,p+a-b,p+a+b,p-a+b,color,s);
    }
    void bar(float x,float y,float z,float width,float tall,float relief,vec3 color,Surface s=Wood){
        g.box({x,y,z},{width,tall,relief},color,s);
    }
    void ledge(float x,float y,float z,float width,float tall,float depth,vec3 colour,Surface material){
        bar(x,y,z,width,tall,depth,colour,material);
        g.faceBarrier({x,y,z},{width,tall,depth});
    }
    void frame(float x,float y,float z,float width,float tall,float t,float relief,vec3 color,Surface s=Wood){
        float v=width*.5f-t*.5f,h=tall*.5f-t*.5f;
        for(float k:{-1.f,1.f}){
            bar(x+k*v,y,z,t,tall,relief,color,s);
            bar(x,y+k*h,z,width-2*t,t,relief,color,s);
        }
    }
    // Narrow decorative strips terminate against a flat backing. Inset glass
    // and painted fillets need one exposed face, unlike a freestanding post.
    void fillet(float x,float y,float z,float width,float tall,float t,vec3 color,Surface s=Wood){
        for(float k:{-1.f,1.f}){
            face(x+k*(width-t)*.5f,y,z,t,tall,color,s);
            face(x,y+k*(tall-t)*.5f,z,width-2*t,t,color,s);
        }
    }
    void medallion(vec3 p,float radius,vec3 fill,Surface s,int n=8){
        auto ring=[&](int i){float a=(i+(n==4?0.f:.5f))*2*PI/n;return p+vec3(cosf(a),sinf(a),0)*radius;};
        for(int i=1;i<n-1;i+=2){
            g.panel(ring(0),ring(i),ring(i+1),ring(std::min(i+2,n-1)),fill,s);
        }
    }
    // Manzhou windows: transparent-looking pale central panes, a narrow
    // border of coloured light, corner lozenges and separate wooden tracery.
    void colouredGlass(float x,float y,float z,float width,float tall,int ornament){
        static const vec3 glass[]={rgb(0x608c9a),rgb(0xbf7548),rgb(0x8b4a43),
                                  rgb(0x367666),rgb(0xbb9b50),rgb(0x526c8f)};
        vec3 primary=glass[ornament%6],secondary=glass[(ornament+2)%6];
        vec3 light=glm::mix(rgb(0xbbcec3),primary,.11f+.13f*(ornament%2));
        frame(x,y,z,width+.085f,tall+.085f,.071f,.092f,wood);
        int cols=width>1.68f?3:2;
        float pitch=width/cols;
        for(int col=0;col<cols;col++){
            float u=x+(col-(cols-1)*.5f)*pitch;
            float bw=pitch*.14f;
            face(u,y,z,pitch,tall,primary,ArtGlass);
            face(u,y,z+.006f,pitch-2*bw,tall-2*bw,light*g.rnd(.82f,1.f),ArtGlass);
            for(float a:{-1.f,1.f})for(float b:{-1.f,1.f})
                face(u+a*(pitch-bw)*.5f,y+b*(tall-bw)*.5f,z+.009f,bw,bw,secondary,ArtGlass);
            for(float k:{-1.f,1.f}){
                face(u+k*(pitch*.5f-bw),y,z+.014f,.019f,tall,wood);
                face(u,y+k*(tall*.5f-bw),z+.014f,pitch,.023f,wood);
                face(u,y+k*tall*.245f,z+.017f,pitch,.022f,wood);
            }
            // Fine tracery runs through the corners. The centres alternate
            // between octagonal and lozenge-shaped coloured glass.
            const float edge=pitch*.5f-bw;
            for(float k:{-1.f,1.f}){
                float h=tall*.338f;
                face(u,y+k*h,z+.021f,pitch-.039f,.016f,wood);
                for(float side:{-1.f,1.f}){
                    vec3 a{u+side*(edge-.145f*pitch),y+k*tall*.245f,z+.026f};
                    vec3 b{u+side*edge,y+k*(tall*.245f-.145f*pitch),z+.026f};
                    g.panel(a,b,b+up(.017f),a+up(.017f),wood,Wood);
                    face(u+side*pitch*.17f,y+k*(tall*.5f-.5f*bw),z+.024f,.021f,bw,wood);
                }
                medallion({u,y+k*h,z+.026f},.131f*pitch,wood,Wood,8);
                medallion({u,y+k*h,z+.03f},.098f*pitch,secondary,ArtGlass,8);
            }
            int sides=ornament%3==1?4:8;
            float size=pitch*.327f;
            face(u,y,z+.023f,.017f,tall*.49f,wood);
            face(u,y,z+.023f,2*edge,.019f,wood);
            medallion({u,y,z+.027f},size,wood,Wood,sides);
            medallion({u,y,z+.031f},size*.894f,secondary,ArtGlass,sides);
            medallion({u,y,z+.035f},size*.71f,wood,Wood,sides);
            medallion({u,y,z+.039f},size*.63f,light*1.06f,ArtGlass,sides);
            if(col){
                bar(u-pitch*.5f,y,z+.042f,.046f,tall,.058f,wood);
                bar(u-pitch*.5f,y-.136f,z+.073f,.069f,.092f,.019f,brass,Metal);
            }
        }
        bool track=!rear&&y<level;
        bar(x,y-tall*.5f-.082f,z+(track?-.058f:.041f),width+.27f,.105f,track?.194f:.27f,granite,Rock);
    }
    void sash(float x,float y,float z,float width,float tall,bool lit,bool shutter,bool flush=false){
        face(x,y,z,width,tall,lit?rgb(0xd2ab7b):rgb(0x756954),Window);
        frame(x,y,z+.028f,width+.11f,tall+.12f,.074f,.086f,wood);
        ledge(x,y-tall*.5f-.1f,z+(flush?-.062f:.045f),width+.32f,.102f,flush?.226f:.31f,granite,Rock);
        ledge(x,y+tall*.5f+.107f,z+(flush?-.062f:.06f),width+.26f,.139f,flush?.226f:.27f,slate,Trim);
        if(shutter){
            float u=x+width*.253f;
            float relief=flush?.049f:.095f;
            bar(u,y,z+relief,width*.49f,tall,.061f,wood*1.38f,Blind);
            frame(u,y,z+relief+.045f,width*.495f,tall,.053f,.061f,wood);
            face(u,y,z+relief+.08f,width*.49f,.061f,wood);
        }else bar(x,y,z+.051f,.063f,tall,.051f,wood);
    }
    void loadingDoor(){
        constexpr float width=1.83f;
        const vec3 stone=granite*1.09f;
        for(float k:{-1.f,1.f}){
            bar(k*1.008f,1.321f,-.15f,.197f,2.642f,.48f,stone,Rock);
            bar(k*1.012f,.243f,-.095f,.261f,.486f,.47f,granite*.82f,Rock);
            bar(k*.452f,1.3f,-.427f,.889f,2.35f,.106f,wood*.46f);
            for(float y:{.61f,1.633f})fillet(k*.452f,y,-.367f,.727f,.796f,.028f,wood*1.18f);
        }
        bar(0,2.564f,-.137f,2.21f,.196f,.49f,stone,Rock);
        bar(0,.082f,.012f,2.12f,.164f,.712f,stone,Rock);
        bar(0,.19f,-.17f,width,.078f,.294f,wood);
        // Horizontal roundwood sliding screen behind the folded waist doors.
        for(int i=0;i<13;i++)
            g.beam({-.861f,.313f+i*.161f,-.25f},{.861f,.313f+i*.161f,-.25f},.032f,wood*1.28f,Wood);
        for(float k:{-1.f,1.f}){
            bar(k*.842f,1.335f,-.234f,.122f,2.212f,.098f,wood);
            bar(k*.749f,1.322f,-.226f,.031f,2.157f,.039f,wood*1.56f);
            for(int j=0;j<2;j++){
                Frame folded(g,{k*(.722f-.225f*j),.777f,.035f},(j?-.79f:.79f)*k);
                bar(0,0,0,.31f,1.078f,.049f,wood*1.52f);
                fillet(0,-.165f,.029f,.242f,.623f,.018f,wood*.62f);
                fillet(0,-.165f,.036f,.192f,.565f,.008f,brass*.72f,Gold);
                face(0,.313f,.027f,.229f,.288f,wood*.56f);
                for(int i=-2;i<=2;i++)face(i*.041f,.313f,.036f,.017f,.284f,wood*1.48f);
                if(j==1)medallion({-k*.08f,.056f,.036f},.032f,brass,Gold);
            }
        }
    }
    void teaShop(float x,float width,int side){
        // The shelves have real parallax and receive light from under the cornice.
        vec3 amber=rgb(0xe4aa60);
        bar(x,.456f,-.262f,width,.87f,.706f,finish,masonry);
        // On a working frontage the door leaves slide past the stone sill.
        constexpr float setback=.047f;
        bar(x,.241f,.026f-setback,width,.466f,.15f,granite*.89f,Bricks);
        bar(x,.538f,.043f-setback,width,.078f,.152f,granite*.935f,Rock);
        bar(x,.903f,-.302f,width+.04f,.081f,.728f,wood);
        face(x,1.738f,-.548f,width,1.66f,amber*.48f,Window);
        frame(x,1.742f,-.154f,width+.116f,1.745f,.074f,.149f,wood);
        for(int j=0;j<3;j++){
            float y=.993f+.469f*j;
            if(j)bar(x,y-.044f,-.354f,width,.052f,.482f,wood);
            int goods=side>0?6:5;
            for(int i=0;i<goods;i++){
                float pitch=width/(goods+1),u=x+pitch*(i-(goods-1)*.5f);
                float h=g.rnd(.202f,.317f);
                const vec3 tints[]={jade,rgb(0xb6543a),rgb(0xb28a58),rgb(0x455561),ivory};
                vec3 col=tints[(3*i+j+design)%5];
                if(design==5){
                    // Stacks of folded brocade, labelled on the front fold.
                    for(int k=0;k<3;k++){
                        float across=pitch*(.704f+.041f*k);
                        vec3 silk=tints[(i+2*j+k)%5];
                        bar(u,y+.025f+k*.068f,-.203f,across,.063f,.234f,silk,Satin);
                        face(u,y+.025f+k*.068f,-.082f,across,.009f,silk*.61f,Satin);
                    }
                    face(u+.048f,y+.093f,-.078f,.041f,.202f,ivory,Cloth);
                }else if(side<0&&j<2){
                    // Round tea tins with crimped rims and lids.
                    float radius=pitch*.309f;
                    vec3 base{u,y-.013f,-.233f};
                    g.branch(base,base+up(h),radius,radius*.952f,col,Lacquer,10);
                    g.beam(base+up(h),base+up(h+.035f),radius*1.018f,brass,Metal);
                    g.branch(base,base+up(.019f),radius*1.021f,radius*1.021f,brass,Metal,10);
                    medallion({u,y+h*.486f,base.z+radius+.004f},radius*.581f,ivory,Cloth,10);
                    g.sign({u,y+h*.49f,base.z+radius+.008f},vec2(.063f),design==0?0:1,rosewood);
                }else{
                    bar(u,y+h*.5f-.013f,-.225f,pitch*.78f,h,.173f,col,Cloth);
                    face(u,y+h*.499f,-.134f,pitch*.36f,h*.687f,ivory,Cloth);
                    face(u,y+h*.84f,-.132f,pitch*.779f,.013f,brass,Metal);
                    g.sign({u,y+h*.587f,-.129f},vec2(.066f),j==0?13:1,rosewood);
                    for(int k:{-1,1})face(u+k*.007f,y+h*.303f,-.131f,.004f,h*.189f,rosewood);
                }
            }
        }
        for(float k:{-1.f,1.f})
            bar(x+k*width*.5f,1.711f,-.26f,.098f,1.668f,.614f,wood);
        for(int j=-1;j<=1;j++)bar(x+j*width*.245f,1.762f,.002f,.043f,1.723f,.071f,wood);
        bar(x,2.265f,.011f,width,.048f,.084f,wood);
        bar(x,2.489f,-.124f,width,.028f,.057f,amber,Glow);
        g.light({x,2.37f,-.101f},.51f);
    }
    void shopfront(){
        // A setback of 62 cm allows glass, door leaves and shop fittings to
        // occupy different planes. The masonry behind them is continuous.
        const float pier=.263f,limit=w-pier,inner=1.107f,bay=limit-inner;
        float xcenter=inner+bay*.5f;
        if(rear){
            bar(0,level*.5f,-(d+.62f)*.5f,2*w,level,d-.62f,finish,masonry);
            bar(0,.274f,(-d-.61f)*.5f,2*w+.035f,.548f,d-.57f,granite*.78f,Bricks);
        }
        float lintelTop=rear?level:level-.222f;
        ledge(0,2.55f+(lintelTop-2.55f)*.5f,-.33f,2*w,lintelTop-2.55f,.6f,finish,masonry);
        for(int k:{-1,1}){
            float x=k*xcenter;
            bar(k*(w-pier*.5f),1.28f,-.302f,pier,2.56f,.638f,finish,masonry);
            bar(k*(w-pier*.5f),.27f,-.27f,pier+.06f,.54f,.724f,granite*.78f,Rock);
            if(!rear){
                bool shallow=stairBay(float(k));
                bar(k*1.032f,1.281f,shallow?-.105f:-.31f,.15f,2.562f,shallow?.281f:.691f,wood);
            }
            if(shop&&(design==0||design==5||k==(design%2?1:-1))){
                teaShop(x,bay,k);
            }else{
                float depth=stairBay(float(k))?.186f:.664f;
                bar(x,1.285f,-depth*.5f,bay,2.57f,depth,finish,masonry);
                bar(x,.265f,-.034f,bay,.53f,.116f,granite*.89f,Bricks);
                if(rear)sash(x,1.662f,.019f,bay-.46f,1.43f,design%2==0,design==6);
                else if(design==6)sash(x,1.662f,.005f,bay-.46f,1.43f,true,false,true);
                else colouredGlass(x,1.661f,shop?.022f:.007f,bay-.363f,1.432f,design*2+k+1);
            }
            if(!arcade){
                bar(k*(w-.19f),1.732f,.062f,.129f,2.431f,.147f,wood);
                bar(k*(w-.19f),.349f,.089f,.227f,.39f,.148f,granite,Rock);
                bar(k*(w-.19f),2.702f,.082f,.242f,.158f,.2f,wood);
            }
        }
        if(rear)loadingDoor();
        else shopEntry();
        // Small fanlights across the head of a wide shopfront.
        bar(0,2.549f,.018f,2*w,.103f,.153f,arcade?wood:molding,arcade?Wood:Rock);
        if(!arcade){
            for(float k:{-1.f,1.f}){
                face(k*xcenter,2.752f,.012f,bay-.19f,.279f,wood*.68f);
                for(int j=0;j<8;j++){
                    float xx=k*xcenter+(j-3.5f)*(bay-.23f)/8;
                    face(xx,2.74f,.026f,(bay-.44f)/9,.156f,j%2?jade:rgb(0xab7f44),ArtGlass);
                }
            }
        }
    }
    void bicycle(float x){
        // A roadster leaning against the back of a shop. Wheels have a
        // hollow profile and individual spokes so light passes through them.
        Frame local(g,{x,0,.397f});
        const vec3 rubber=rgb(0x323331),spoke=rgb(0x979992),paint=design==2?jade:iron;
        g.wall(vec3(0),1.836f,.377f,0,1.06f);
        g.frame=glm::rotate(g.frame,-.067f,dx(1));
        for(float s:{-1.f,1.f}){
            vec3 hub{s*.542f,.341f,0};
            auto circle=[&](int i,float r){
                float t=2*PI*i/28;
                return hub+vec3(r*cosf(t),r*sinf(t),0);
            };
            for(int j=0;j<28;j++){
                vec3 a=circle(j,.321f),b=circle(j+1,.321f);
                g.branch(a,b,.022f,.022f,rubber,Metal,6);
                g.panel(a,b,circle(j+1,.293f),circle(j,.293f),spoke,Metal);
                if(j%2==0){
                    vec3 u=circle(j,.294f),v=circle(j+1,.294f);
                    g.panel(hub,u,glm::mix(u,v,.071f),hub,spoke,Metal);
                }
                if(j<13)g.panel(circle(j,.369f)-dz(.03f),circle(j+1,.369f)-dz(.03f),
                                circle(j+1,.369f)+dz(.03f),circle(j,.369f)+dz(.03f),paint,Metal);
            }
            g.beam(hub-dz(.065f),hub+dz(.065f),.026f,spoke,Metal);
        }
        vec3 chain{-.079f,.336f,0},saddle{-.221f,.846f,0},stem{.356f,.853f,0};
        g.beam(chain,saddle,.022f,paint,Metal);
        g.beam(chain,stem,.023f,paint,Metal);
        g.beam(saddle-up(.122f),stem-up(.045f),.021f,paint,Metal);
        for(float sign:{-1.f,1.f}){
            vec3 t=dz(.044f*sign);
            g.branch({-.542f,.341f,t.z},chain+t,.013f,.015f,paint,Metal);
            g.branch({-.542f,.341f,t.z},saddle-up(.084f)+t,.011f,.011f,paint,Metal);
            g.branch({.542f,.341f,t.z},stem+t,.012f,.018f,paint,Metal);
            g.branch(chain+t,chain+t+up(.137f*sign),.015f,.013f,spoke,Metal);
            bar(chain.x,chain.y+.137f*sign,.104f*sign,.081f,.028f,.096f,rubber,Metal);
        }
        g.beam(chain+dz(.054f),chain+dz(.078f),.088f,spoke,Metal);
        g.beam(chain+dz(.08f),chain+dz(.083f),.068f,paint,Metal);
        g.beam(saddle-up(.042f),saddle+up(.069f),.018f,spoke,Metal);
        g.oval(saddle+up(.077f),{.141f,.042f,.077f},rosewood,Lacquer);
        g.beam(stem,stem+up(.171f),.018f,spoke,Metal);
        g.beam(stem+up(.167f)-dz(.19f),stem+up(.167f)+dz(.19f),.014f,spoke,Metal);
        for(float k:{-1.f,1.f}){
            vec3 knob=stem+up(.167f)+dz(.19f*k);
            g.beam(knob,knob-dx(.127f)+dz(.034f*k),.021f,rubber,Metal);
            g.beam({-.542f,.341f,.056f*k},{-.582f,.733f,.093f*k},.009f,paint,Metal);
            g.beam({-.722f,.733f,.092f*k},{-.317f,.733f,.092f*k},.009f,paint,Metal);
        }
        for(int i=0;i<4;i++)bar(-.693f+.11f*i,.734f,0,.026f,.013f,.189f,spoke,Metal);
        bar(-.703f,.746f,.003f,.038f,.07f,.085f,rgb(0xaf3121),Lacquer);
        // Woven handlebar basket.
        g.branch({.559f,.755f,0},{.559f,.977f,0},.118f,.154f,rgb(0xaf8455),Blind,12);
        g.branch({.559f,.974f,0},{.559f,1.004f,0},.163f,.163f,rosewood,Wood,12);
        g.beam({.559f,.782f,0},{.559f,.793f,0},.119f,wood,Wood);
        g.beam({.412f,.923f,0},{.344f,.956f,0},.013f,iron,Metal);
    }
    void dryingRack(float x){
        float h=level-.361f;
        vec3 root{x,h,.678f};
        g.beam(root-dx(1.082f),root+dx(1.082f),.023f,rgb(0xb58a57),Bamboo);
        for(float s:{-1.f,1.f}){
            vec3 p=root+dx(.961f*s);
            g.beam(p,p-dz(.692f),.024f,iron,Metal,true);
            g.beam(p-dz(.071f),p-dz(.682f)-up(.292f),.018f,iron,Metal,true);
        }
        const vec3 cloths[]={rgb(0x60767e),rgb(0xebeadb),rgb(0xa36b5d)};
        for(int j=-1;j<=1;j++){
            vec3 a=root+dx((j-.019f)*.622f);
            vec3 tone=cloths[(j+design+1)%3];
            float width=j==0?.504f:.415f,len=.699f+.085f*j;
            // Use the same world-space wind pivot as the lanterns.
            g.hook=g.pos(a);
            auto sheet=[&](int i,float v){
                float u=i/9.f-.5f,f=cosf(18*u+j*.84f),wave=sinf(26*u);
                return a+vec3(u*width,-len*v+.019f*f*v,.028f+.034f*v*wave);
            };
            for(int i=0;i<9;i++){
                const float hems[]={0,.848f,.889f,1};
                for(int k=0;k<3;k++){
                    float u=hems[k],v=hems[k+1];
                    g.panel(sheet(i,u),sheet(i+1,u),sheet(i+1,v),sheet(i,v),
                            k==1?glm::mix(tone,wood,.412f):tone,Cloth);
                }
            }
            g.hook=vec3(0);
            for(float k:{-1.f,1.f})bar(a.x+k*width*.323f,h,.702f,.026f,.083f,.055f,wood);
        }
    }
    void sidewalls(){
        // The same recesses, sills and shutters face the explorable alleys.
        {
            Frame back(g,{0,0,-d},PI);
            if(!throughHouse()){
                bar(0,1.202f,.047f,1.564f,2.38f,.105f,wood);
                frame(0,1.229f,.077f,1.743f,2.447f,.11f,.211f,granite,Rock);
                for(float k:{-1.f,1.f}){
                    face(k*.362f,1.695f,.106f,.566f,.864f,rgb(0xae9e84),Window);
                    fillet(k*.362f,.67f,.109f,.568f,.908f,.021f,wood*1.64f);
                }
                if(!shop){
                    bar(0,.075f,.21f,1.85f,.15f,.447f,granite,Rock);
                    g.deck({0,.15f,.21f},1.85f,.447f,nullptr);
                }
                bar(0,1.19f,.137f,.068f,2.219f,.067f,wood*1.26f);
            }
            for(float k:{-1.f,1.f})
                sash(k*w*.61f,1.649f,.033f,throughHouse()?1.037f:1.156f,1.226f,k<0,design==3);
            ledge(0,2.47f,.19f,2.14f,.149f,.402f,slate,Trim);
            if(!rear){
                if((design==2||design==3||design==6)&&std::abs(g.pos(vec3(0)).x)<12.91f)
                    bicycle(-w*.624f);
                if(design==0||design==2||design==7)dryingRack(w*.616f);
            }
            if(upper){
                for(int j=-1;j<=1;j++){
                    float x=j*w*.584f;
                    sash(x,level+1.432f,.051f,w*.367f,1.334f,j%2==0,(j+design)%3==1);
                }
            }
        }
        for(float k:{-1.f,1.f}){
            Frame end(g,{k*w,0,-d*.5f},k*PI*.5f);
            // Two opposing stone sills need to leave a shoulder-width
            // passage through the narrow alleys between adjoining houses.
            if(!rear||design%2)sash(k*d*.208f,1.824f,.012f,1.139f,1.122f,false,design%3==0,true);
            if(upper)for(float j:{-1.f,1.f}){
                if(k==passageSide&&std::abs(-d*(.5f+k*j*.215f)-passageZ)<1.56f)continue;
                sash(j*d*.215f,level+1.5f,.012f,1.174f,1.188f,k*j>0,false,true);
            }
            // Round drainpipe bends into the downspout and is clamped to the wall.
            float a=k*(d*.5f-.375f);
            vec3 pipe=iron*1.26f;
            g.beam({a,.249f,.096f},{a,height,.096f},.065f,pipe,Metal);
            g.faceBarrier({a,(height+.249f)*.5f,.096f},{.13f,height-.249f,.13f});
            g.beam({a,.257f,.096f},{a,.11f,.239f},.063f,pipe,Metal);
            for(float y=.71f;y<height;y+=1.917f)bar(a,y,.085f,.164f,.056f,.182f,iron,Metal);
        }
    }
    void balcony(float z){
        float half=w-.46f;
        auto edge=[&](float t){return vec3(half*t,level,z+.543f+.376f*(1-t*t));};
        int count=int(half*4);
        float joint=shop?z:z-.02f;
        for(int j=0;j<count;j++){
            vec3 a=edge(2.f*j/count-1),b=edge(2.f*(j+1)/count-1);
            vec3 c{b.x,b.y,joint},d{a.x,a.y,joint};
            g.panel(a,b,c,d,granite,Rock);
            g.panel(a-up(.18f),d-up(.18f),c-up(.18f),b-up(.18f),molding,Plaster);
            g.panel(a-up(.18f),b-up(.18f),b,a,molding,Plaster);
            g.beam(a-up(.155f),b-up(.155f),.047f,granite,Rock,true);
            g.beam(a+up(.929f),b+up(.929f),.043f,iron,Metal,true);
            g.beam(a+up(.175f),b+up(.175f),.024f,iron,Metal,true);
            {
                // Upper balconies without shop entrances are reachable
                // from the roof too. Only shop balconies are map stops.
                float extent=std::max(a.z,b.z)-joint;
                g.deck({(a.x+b.x)*.5f,level,joint+.5f*extent},b.x-a.x,extent,shop?balconyName():nullptr);
                Frame edgeFrame(g,(a+b)*.5f,atan2f(a.z-b.z,b.x-a.x));
                g.barrier(up(.485f),{glm::length(b-a)+.012f,.97f,.087f});
            }
            for(int k=0;k<3;k++){
                vec3 u=glm::mix(a,b,k/3.f);
                g.beam(u,u+up(.895f),k?.016f:.025f,iron,Metal,true);
                if(k){
                    vec3 m=u+up(.52f);
                    for(float sign:{-1.f,1.f}){
                        vec3 tip=m+up(.183f*sign);
                        for(float side:{-1.f,1.f}){
                            vec3 x=m+(b-a)*(.142f*side);
                            g.panel(x-up(.011f),tip-up(.013f),tip+up(.013f),x+up(.011f),iron,Metal);
                        }
                    }
                }
            }
        }
        for(float k:{-1.f,1.f}){
            vec3 a=edge(k);
            bar(a.x,level-.09f,z+.262f,.061f,.181f,.598f,molding,Rock);
            bar(a.x,level+.928f,z+.27f,.077f,.085f,.575f,iron,Metal);
            for(int j=0;j<=3;j++)bar(a.x,level+.45f,a.z-j*.14f,.034f,.909f,.04f,iron,Metal);
            bar(a.x,level+.467f,a.z,.137f,.972f,.134f,molding,Rock);
            bar(a.x,level+.974f,a.z,.224f,.112f,.18f,granite,Rock);
            float x=(w-1.24f)*k;
            bar(x,level+.285f,z+.33f,.918f,.371f,.416f,rgb(0x935e47),Rock);
            bar(x,level+.438f,z+.33f,.995f,.099f,.472f,rgb(0xb9755c),Rock);
            g.barrier({a.x,level+.498f,z+.286f},{.125f,.996f,.625f});
            g.barrier({x,level+.267f,z+.33f},{1.01f,.534f,.49f});
            for(int j=-1;j<=1;j++){
                vec3 p{x+j*.312f,level+.617f,z+.353f};
                g.oval(p,{.383f,.311f,.467f},rgb(0x619048),Leaves,g.rnd(0,3),Sprigs);
                g.oval(p+dz(.417f)-up(.19f),{.192f,g.rnd(.228f,.617f),.138f},rgb(0x457341),Leaves,g.rnd(0,3),Sprigs);
            }
        }
    }
    void colonnade(float z){
        float h=level-.22f,span=w-.446f;
        for(float k:{-1.f,1.f}){
            float x=k*(w-.24f);
            bar(x,h*.5f,z-.141f,.374f,h,.374f,molding,Plaster);
            bar(x,.326f,z-.141f,.444f,.652f,.442f,granite*.79f,Rock);
            bar(x,.678f,z-.141f,.458f,.093f,.467f,granite,Rock);
            bar(x,2.57f,z-.141f,.427f,.263f,.427f,molding*.945f,Plaster);
            bar(x,2.72f,z-.141f,.529f,.127f,.53f,molding,Plaster);
            fillet(x,1.587f,z+.065f,.233f,1.567f,.017f,granite,Rock);
            bar(x,h-.305f,z*.462f,.345f,.579f,z,molding,Plaster);
            g.wall({x,0,z-.141f},.426f,.426f,0,level);
        }
        // A shallow masonry arch, including the inner reveal and moulded rim.
        constexpr int strips=20;
        auto curve=[&](int i){
            float t=i*2.f/strips-1;
            return vec3(span*t,2.718f+.439f*sqrtf(std::max(0.f,1-t*t)),z+.014f);
        };
        for(int i=0;i<strips;i++){
            vec3 a=curve(i),b=curve(i+1),u(a.x,h,a.z),v(b.x,h,b.z);
            g.panel(a,b,v,u,molding,Plaster);
            if(rear){
                float low=.5f*(a.y+b.y);
                g.faceBarrier({(a.x+b.x)*.5f,(low+h)*.5f,a.z-.156f},{b.x-a.x,h-low,.312f});
            }
            g.panel(a-dz(.312f),b-dz(.312f),b,a,molding*.927f,Plaster);
            g.panel(u-dz(.312f),v-dz(.312f),b-dz(.312f),a-dz(.312f),molding,Plaster);
            g.beam(a+up(.025f),b+up(.025f),.037f,molding*.846f,Rock,true);
        }
        bar(0,h-.108f,z+.051f,.163f,.27f,.142f,granite,Rock);
    }
    void upstairs(float z){
        // Back houses have a street-level wall. On arcades the upper
        // storey projects past it, with a solid soffit over the lane.
        auto block=[&](vec3 centre,vec3 size,vec3 colour,Surface material){
            g.box(centre,size,colour,material);
            if(rear&&arcade)g.faceBarrier(centre,size);
        };
        if(openLoft())galleryEntrance(z);
        else{
            block({0,(height+level)*.5f,(z-d)*.5f},{2*w,height-level,z+d},finish,masonry);
            block({0,level-.111f,(z-d)*.5f},{2*w+.064f,.222f,z+d+.074f},
                  arcade?molding:wood,arcade?Plaster:Wood);
            block({0,level+.042f,z+.058f},{2*w+.163f,.087f,.21f},granite,Rock);
        }
        for(int j=-1;j<=1;j++){
            if(openLoft()&&j==0){
                // Keep the pane tints and planting seeded as before even
                // though the former central window is now an open doorway.
                g.gen.discard(w*.44f>1.68f?3:2);
                continue;
            }
            float x=j*w*.631f;
            if(!rear&&(design==3||design==1||design==7||j==0))
                colouredGlass(x,level+1.441f,z+.025f,w*.44f,1.57f,design+2+j);
            else sash(x,level+1.424f,z+.023f,w*.446f,1.469f,j>=0&&design!=5,design==5||j==1);
            if(arcade){
                fillet(x,level+1.434f,z+.009f,w*.44f+.295f,1.832f,.128f,molding,Plaster);
                bar(x,level+2.374f,z+.072f,w*.44f+.47f,.133f,.211f,molding,Plaster);
                bar(x,level+2.469f,z+.106f,w*.44f+.6f,.054f,.258f,granite,Rock);
                fillet(x,level+.354f,z+.019f,w*.43f,.283f,.027f,molding,Plaster);
            }
        }
        if(arcade)for(float k:{-1.f,1.f}){
            block({k*(w-.185f),level+(height-level)*.5f,z+.027f},{.272f,height-level,.173f},molding,Plaster);
            block({k*(w-.185f),height-.33f,z+.071f},{.378f,.151f,.253f},molding,Plaster);
        }
        if(gallery)balcony(z);
        else if(openLoft())balustrade(z);
    }
    // Half-round glazed ridge tiles and visible eave ends. The pitched
    // surfaces carry fine overlapping pan tiles in the material shader.
    void eave(float z,float y,float out,bool small){
        vec3 tile=design==3||design==2?greenTile:slate;
        vec3 a{0,y,z+out},b{0,y+.39f*out,z-.073f};
        float width=2*w+.124f;
        g.panel(a-dx(width*.5f),a+dx(width*.5f),b+dx(width*.5f),b-dx(width*.5f),tile,Tile,{width,out});
        bar(0,y-.071f,z+out-.096f,width,.136f,.131f,wood);
        ledge(0,y-.023f,z+out-.017f,width+.055f,.047f,.139f,tile,Trim);
        if(!small){
            int count=int(width*5.47f);
            float pitch=width/count;
            for(int j=0;j<count;j++){
                vec3 base=a+dx((j+.5f-count*.5f)*pitch)+dz(.082f);
                auto profile=[&](int q){
                    float t=PI*q/4;
                    return base+vec3(.054f*cosf(t),.048f*sinf(t),0);
                };
                vec3 tail=b-a-dz(.059f);
                for(int i=0;i<4;i++){
                    vec3 p=profile(i),q=profile(i+1);
                    g.panel(p,q,q+tail,p+tail,tile*1.17f,Trim);
                    g.panel(base-up(.033f),p,q,base-up(.033f),tile*.64f,Trim);
                }
                if(j%2==0)g.beam(b+base-a-up(.084f),base-up(.092f)-dz(.154f),.049f,wood*1.21f,Wood,true);
            }
        }
        for(float k:{-1.f,1.f}){
            float x=k*(w-.187f);
            g.beam({x,y-.522f,z+.051f},{x,y-.068f,z+out-.049f},.058f,wood,Wood,true);
            g.roofBeam(a+dx(k*w)-up(.067f),b+dx(k*w)-up(.067f),.077f,wood,Wood);
            bar(x,y-.14f,z+.131f,.198f,.243f,.421f,wood);
        }
    }
    void roofline(float z){
        vec3 cap=design==2?greenTile:slate;
        float rise=arcade?.86f:1.348f;
        float ridge=(z-d)*.5f;
        float front=z+.356f,back=-d-.357f,half=(front-back)*.5f;
        // A covered tile is not a second ledge inside a gable. Register
        // only the exposed pitch and the top of each stone coping.
        auto strip=[&](vec3 a,vec3 b,float span){
            vec3 u=dx(span);
            g.roofQuad(g.pos(a-u),g.pos(b-u),g.pos(b+u),g.pos(a+u));
        };
        auto coping=[&](vec3 a,vec3 b,float span,float base,float inset=0.f){
            // Match the width used by the supporting prisms below.
            // A sole overlapping the cap by a few millimetres must stay
            // on the slope instead of alternating with the lower bricks.
            strip(a,b,span+soleMargin);
            // Keep the vertical solids just below the continuous top.
            // Short sections prevent a tall end blocking the next step.
            int count=std::max(1,int(std::ceil(std::abs(a.y-b.y)/.145f)));
            for(int j=0;j<count;j++){
                vec3 p=glm::mix(a,b,float(j)/count),q=glm::mix(a,b,float(j+1)/count);
                float h=std::min(p.y,q.y)-base-.025f;
                g.faceBarrier({a.x,base+h*.5f,(p.z+q.z)*.5f},{span*2,h,q.z-p.z-inset*2});
            }
        };
        float pitch=w-.2795f;
        for(float k:{-1.f,1.f}){
            vec3 a{0,height-.135f,ridge+k*half},b{0,height+rise,ridge};
            g.panel(a-dx(k*w),a+dx(k*w),b+dx(k*w),b-dx(k*w),cap,Tile,{2*w,half},{},false);
            vec3 eave=a;
            if(arcade&&k>0){
                // The tile apron still projects in front of the parapet.
                strip(a,glm::mix(a,b,.161f/half),w);
                eave=glm::mix(a,b,.646f/half);
                g.faceBarrier({0,height-.221f,z+.082f},{2*w+.174f,.227f,.487f});
            }
            // The bed of lime mortar tapers from the ridge cap down to
            // the curved tiles. Use the actual bevel for support too. A
            // single vertical jump at this joint used to swallow a boot
            // whenever a long stride also climbed the approach slope.
            vec3 skirt=glm::mix(b,a,.384f/half);
            vec3 shoulder=b+up(.127f)+dz(k*.142f);
            vec3 width=dx(k*pitch);
            g.panel(skirt-width,skirt+width,shoulder+width,shoulder-width,cap*.96f,
                    Trim,{2*pitch,glm::length(shoulder-skirt)});
            strip(eave,skirt,pitch);
            strip(skirt,shoulder,pitch);
            g.faceBarrier({0,height-.184f,a.z-k*.116f},{2*w+.221f,.139f,.242f});
            vec3 peak=b+up(.1845f)+dz(k*.0865f);
            strip(b+up(.1845f),peak,pitch);
            strip(peak,shoulder,pitch);
            bar(0,height-.184f,a.z-k*.116f,2*w+.221f,.139f,.242f,cap,Trim);
            bar(0,height-.262f,a.z-k*.235f,2*w+.061f,.14f,.313f,wood);
        }
        bar(0,height+rise,ridge,2*w+.082f,.254f,.284f,cap,Trim);
        bar(0,height+rise+.138f,ridge,2*w+.145f,.093f,.173f,cap*1.265f,Trim);
        // Smooth paired "wok ear" gable walls alternate with stepped party
        // walls. The end caps have their own silhouette from the alleys.
        const bool wok=design==3||design==0||design==6;
        int divisions=wok?24:8;
        auto silhouette=[&](int i,float x){
            float t=i*2.f/divisions-1;
            float f=wok?.316f+rise*(1-t*t)+.732f*expf(-sq(t*3.819f))-.354f*expf(-sq((fabsf(t)-.539f)*6.53f))
                :.208f+rise*(1-std::abs(t));
            return vec3(x,height+f,ridge+t*half);
        };
        for(float k:{-1.f,1.f}){
            float x=(w-.054f)*k;
            // The horizontal ridge still projects beyond the gable.
            g.faceBarrier({k*(w+.0195f),height+rise+.138f,ridge},{.106f,.093f,.173f});
            g.faceBarrier({k*(w+.00375f),height+rise,ridge},{.0745f,.254f,.284f});
            bar(k*(w-.075f),height-.027f,ridge,.207f,.143f,half*2,cap,Trim);
            g.faceBarrier({k*(w-.075f),height-.027f,ridge},{.207f,.143f,half*2});
            vec3 offset=dx(.205f*k),lip=dx(.123f);
            // Join the curved stone caps at shared cross-sections. The
            // previous isolated beams left a notch at every change of slope.
            auto capOffset=[&](int j){
                vec3 v=silhouette(std::min(j+1,divisions),x)-silhouette(std::max(0,j-1),x);
                return up(.123f*std::sqrt(1.f+sq(v.y/v.z)));
            };
            for(int j=0;j<divisions;j++){
                vec3 a=silhouette(j,x),b=silhouette(j+1,x);
                vec3 u{x,height,a.z},v{x,height,b.z};
                g.panel(u,a,b,v,finish,masonry);
                g.panel(u-offset,v-offset,b-offset,a-offset,finish,masonry);
                vec3 p=a-offset*.5f,q=b-offset*.5f;
                vec3 top=p+capOffset(j),end=q+capOffset(j+1);
                vec3 lower=p*2.f-top,last=q*2.f-end;
                g.panel(top-lip,end-lip,end+lip,top+lip,cap,Trim);
                g.panel(lower+lip,last+lip,last-lip,lower-lip,cap,Trim);
                g.panel(lower-lip,last-lip,end-lip,top-lip,cap,Trim);
                g.panel(lower+lip,top+lip,end+lip,last+lip,cap,Trim);
                if(j==0)g.panel(lower-lip,top-lip,top+lip,lower+lip,cap,Trim);
                if(j+1==divisions)g.panel(last+lip,end+lip,end-lip,last-lip,cap,Trim);
                coping(top,end,.123f,height-.042f);
                vec3 drop=up(wok?.118f:.076f);
                g.panel(a-drop+dx(.027f*k),a+dx(.027f*k),b+dx(.027f*k),b-drop+dx(.027f*k),cap,Trim);
                if(wok){
                    vec3 band=dx(.016f*k)-up(.223f);
                    g.panel(a+band,b+band,b+band+up(.088f),a+band+up(.088f),molding,Plaster);
                }
            }
            for(int j:{0,divisions}){
                vec3 a=silhouette(j,x),b{x,height,a.z};
                g.panel(a,b,b-offset,a-offset,finish,masonry);
            }
        }
        if(arcade){
            bar(0,height+.125f,z-.048f,2*w,.821f,.331f,molding,Plaster);
            bar(0,height-.221f,z+.082f,2*w+.174f,.227f,.487f,molding,Plaster);
            bar(0,height+.503f,z-.048f,2*w+.172f,.12f,.485f,slate,Trim);
            bar(0,height+.616f,z-.018f,w*.822f,.564f,.411f,molding,Plaster);
            bar(0,height+.904f,z-.009f,w*.918f,.135f,.541f,slate,Trim);
            float shoulder=w*.459f;
            coping({0,height+.9715f,z-.2795f},{0,height+.9715f,z+.2615f},shoulder,height-.22f,.066f);
            for(float k:{-1.f,1.f}){
                float x=k*(w+.086f+shoulder)*.5f;
                coping({x,height+.563f,z-.2905f},{x,height+.563f,z+.1945f},
                       (w+.086f-shoulder)*.5f,height-.22f,.077f);
            }
            for(int j=-3;j<=3;j++){
                face(j*w*.26f,height+.159f,z+.13f,w*.193f,.328f,granite*.81f,Rock);
                fillet(j*w*.26f,height+.159f,z+.147f,w*.148f,.217f,.022f,molding,Plaster);
            }
            medallion({0,height+.591f,z+.198f},.204f,slate,Trim,12);
            medallion({0,height+.591f,z+.205f},.15f,brass,Gold,12);
        }
    }
    void numberPlate(){
        constexpr int segments[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        const float x=resident==None?1.01f:w-.465f,y=2.198f;
        bar(x,y,.067f,.206f,.151f,.058f,rgb(0x234878),Metal);
        fillet(x,y,.102f,.185f,.131f,.007f,ivory,Metal);
        int number=int(g.pos(vec3(0)).z+50);
        for(int i=0;i<2;i++){
            int mask=segments[i?number%10:number/10];
            float u=x+(i?1.f:-1.f)*.033f;
            for(int j=0;j<7;j++){
                if(!(mask&(1<<j)))continue;
                bool flat=j==0||j==3||j==6;
                float xx=flat?0.f:j<3?.021f:-.021f;
                float yy=j==0?.043f:j==3?-.043f:j==6?0.f:j==1||j==5?.022f:-.022f;
                face(u+xx,y+yy,.105f,flat?.046f:.008f,flat?.008f:.044f,ivory,Metal);
            }
        }
    }
    void identity(float z){
        int word=16+3*(design%8);
        vec3 gold=rgb(0xe5c387),board=design==2||design==7?jade*.69f:wood*.83f;
        if(shop){
            float y=arcade?2.878f:2.762f;
            float depth=arcade?.154f:.181f;
            bar(0,y,depth-.075f,2.183f,.537f,.147f,board);
            fillet(0,y,depth+.01f,2.088f,.466f,.017f,gold,Gold);
            for(int j=0;j<3;j++)g.sign({.553f*(1-j),y,depth+.017f},vec2(.396f),word+j,gold);
            if(design!=4&&design!=0&&design!=5){
                float x=(design==7?-1.f:1.f)*(w-.984f);
                float h=arcade?3.322f:3.043f;
                float end=arcade?z+1.081f:1.637f;
                ledge(x,h,end*.5f,.066f,.069f,end,iron,Metal);
                bar(x,h,end,.09f,.09f,.078f,brass,Gold);
                Frame local(g,{x,h-.513f,end-.37f},PI*.5f);
                g.frame=glm::scale(g.frame,vec3(.92f,.883f,1));
                bool fabric=design==2||design==5;
                vec3 color=fabric?rgb(0x963d2b):ivory*.873f;
                vec3 ink=fabric?ivory:wood;
                bar(0,0,0,.554f,1.023f,.046f,color,fabric?Cloth:Wood);
                for(float k:{-1.f,1.f}){
                    bar(k*.233f,.573f,0,.024f,.144f,.026f,iron,Metal);
                    fillet(0,0,.029f*k,.498f,.945f,.014f,ink,Wood);
                    for(int j=0;j<3;j++)g.sign({0,.303f*(1-j),k*.032f},vec2(.269f),word+j,ink,k<0?PI:0);
                }
            }
        }else {
            if(rear){
                bar(0,2.59f,.128f,.596f,.257f,.059f,wood);
                g.sign({0,2.587f,.169f},vec2(.22f),6,gold);
            }else houseSign();
            numberPlate();
        }
        for(float k:{-1.f,1.f}){
            float x=k*(w-(arcade?.738f:.438f));
            if(rear&&k<0)continue;
            // Centre the shop hooks under the stone arch. Their shades
            // sit behind the outward faces of the two climbable posts.
            float hookZ=arcade?z-(rear?.053f:.142f):.911f;
            if(arcade)bar(x,2.974f,hookZ,.062f,.258f,.071f,iron,Metal);
            // A house lamp bears a blessing. A shop uses a character from
            // its own lintel, e.g. 云 for 云水居 and 茶 for 兰亭茶.
            int emblem=shop?word+((design==1||design==4)?2:0):resident==None?FortuneMark:letter(0);
            land::hangingLamp(g,{x,arcade?2.928f:2.958f,hookZ},
                              rear?.612f:.794f,design==4||design==1,emblem);
        }
        if(gallery&&!rear){
            for(float k:{-1.f,1.f}){
                float x=k*(w-.514f);
                bar(x,height-.312f,z+.44f,.067f,.108f,.913f,wood);
                land::hangingLamp(g,{x,height-.327f,z+.787f},.643f,design==1,PlumSpray);
            }
        }
    }
#include "interiors.inl"
#include "home_art.inl"
#include "through_homes.inl"
#include "courtyard_homes.inl"

    void build(){
        if(rear)g.wall({0,0,-d*.5f+.06f},2*w,d+.23f,0,height);
        float z=arcade?.669f:0.f;
        shopfront();
        sidewalls();
        if(arcade)colonnade(z);
        else eave(0,3.094f,1.061f,rear);
        if(upper)upstairs(z);
        else if(!terrace)bar(0,(height+level)*.5f,-d*.5f,2*w,height-level,d,finish,masonry);
        if(!terrace)roofline(z);
        if(!rear){
            // The walking collision stops at the lintel. Above it the
            // eaves, upper storey and arcade can be reached from outside.
            float lip=level-.19f;
            g.faceBarrier({0,.5f*(lip+2.568f),.004f},{2*w,lip-2.568f,.205f});
            if(!terrace&&!openLoft())
                g.faceBarrier({0,.5f*(lip+height),.5f*(z-d)},{2*w,height-lip,d+z});
            else if(!terrace)
                g.faceBarrier({0,.5f*(level+height),-d+.079f},{2*w,height-level,.173f});
            if(arcade)g.faceBarrier({0,level-.348f,z-.13f},{2*w,.684f,.341f});
        }
        identity(z);
        if(throughHouse())walkThrough(z);
        else if(shop)interior(z);
        if(terrace)roofGarden();
    }
};
} // namespace

void World::house(vec3 front,float width,float depth,float angle,int style,bool rear){
    Frame local(*this,front,angle);
    // Details in one shop should not move any neighbouring lot.
    const auto sequence=gen;
    gen.seed(unsigned(front.z*100+6000)*101u+unsigned(front.x*100+3500));
    Frontage(*this,width,depth,style,rear).build();
    gen=sequence;
}
} // namespace zh
