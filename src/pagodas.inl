// Included in river_stage.cpp. Construction stays in the water gate's frame,
// so the upper street, archway and first stone steps have one common origin.
namespace tower {
using pagoda::Plan;
constexpr float bay=Plan::span, edge=Plan::turn, well=Plan::well;
constexpr float rise=Plan::storey, halfRise=.5f*rise;
const vec3 ink=rgb(0x312623), cinnabar=rgb(0x893225), darkTile=rgb(0x475c66),
    lightStone=rgb(0xa19f94), warm=rgb(0xf7ca70), azurite=rgb(0x297176);

// A continuous, polished grip with brass ferrules above the balusters.
// The wall below the grip is straight, even at the short corner returns.
void balustrade(World& w,vec3 a,vec3 b,float h=.858f){
    float length=glm::distance(a,b);
    if(length<.07f)return;
    int panels=std::max(1,int(std::round(length/.97f)));
    w.barrier((a+b)*.5f+up(.5f*h),glm::abs(b-a)+vec3(.128f,h+.18f,.128f));
    w.beam(a+up(h),b+up(h),.048f,cinnabar,Lacquer,true);
    w.beam(a+up(h-.065f),b+up(h-.065f),.015f,brass,Gold,true);
    w.beam(a+up(.141f),b+up(.141f),.034f,wood,Wood,true);
    for(int k=0;k<panels;k++){
        vec3 step=(b-a)/float(panels);
        vec3 p=a+float(k)*step;
        if(k){
            w.box(p+up(.46f*h),{.107f,h,.107f},cinnabar,Lacquer);
            w.box(p+up(h+.047f),{.127f,.049f,.127f},brass,Gold);
        }
        // Paired uprights enclose a little lozenge of brass.
        for(float t:{.225f,.775f})
            w.box(p+t*step+up(.461f*h),{.042f,h-.173f,.042f},wood,Wood);
        for(float t:{.225f,.775f}){
            vec3 corner=p+t*step+up(.486f*h);
            w.beam(corner,p+.5f*step+up(.15f),.016f,brass,Gold,true);
            w.beam(corner,p+.5f*step+up(h-.076f),.016f,brass,Gold,true);
        }
    }
}
void plaque(World& w,vec3 p){
    // Dark lacquer, gold key line, carved end tabs.
    w.box(p,{1.435f,.363f,.072f},ink,Wood);
    w.box(p+dz(.038f),{1.354f,.314f,.026f},jade,Lacquer);
    for(float d:{-1.f,1.f}){
        w.box(p+up(.144f*d)+dz(.054f),{1.325f,.013f,.023f},brass,Gold);
        w.box(p+dx(.658f*d)+dz(.054f),{.013f,.297f,.023f},brass,Gold);
        w.box(p+dx(.741f*d),{.092f,.228f,.059f},cinnabar,Lacquer);
    }
}
void stroke(World& w,vec3 p,vec2 a,vec2 b,float thickness,float taper=.8f,Surface material=Gold){
    vec3 from=p+vec3(a,0),to=p+vec3(b,0);
    vec3 side=glm::normalize(vec3(a.y-b.y,b.x-a.x,0))*thickness;
    w.panel(from-side,to-taper*side,to+taper*side,from+side,material==Glow?rgb(0xe7bb61):warm,material);
}
void gateTitle(World& w,const Plan& plan){
    vec3 p{Plan::gateX,5.726f,-1.547f};
    plaque(w,p);
    if(!plan.northward()){
        constexpr int name[]={34,35,18}; // 醉月阁
        for(int i=0;i<3;i++)w.sign(p+dx(.366f*(1-i))+dz(.062f),vec2(.249f),name[i],warm);
        return;
    }
    // Two gold characters in the same right-to-left order as the river
    // gate boards. 登 and 塔 aren't part of the shop calligraphy atlas.
    auto glyph=[&](float x,float a,float b,float c,float d,float taper=.85f){
        stroke(w,p+dx(x)+dz(.062f),.115f*vec2(a,b),.115f*vec2(c,d),.0107f,taper,Glow);
    };
    constexpr float a=.183f,b=-.183f;
    glyph(a,-.78f,.824f,-.12f,.877f);
    glyph(a,-.104f,.907f,-.398f,.481f);
    glyph(a,-.357f,.493f,-.93f,.096f,.35f);
    glyph(a,-.828f,.628f,-.589f,.464f);
    glyph(a,.032f,.954f,.35f,.472f);
    glyph(a,.331f,.521f,.935f,.158f,1.21f);
    glyph(a,.574f,.911f,.254f,.603f);
    glyph(a,.839f,.661f,.514f,.357f);
    glyph(a,-.397f,.224f,.394f,.257f);
    for(float y:{-.037f,-.437f})
        glyph(a,-.562f,y,.549f,y+.027f);
    for(float s:{-1.f,1.f}){
        glyph(a,s*.507f,-.039f,s*.477f,-.465f);
        glyph(a,s*.361f,-.558f,s*.196f,-.833f);
    }
    glyph(a,-.852f,-.869f,.889f,-.833f);
    glyph(b,-.707f,.823f,-.679f,-.529f);
    glyph(b,-.956f,.281f,-.375f,.316f);
    glyph(b,-.975f,-.696f,-.331f,-.438f);
    glyph(b,-.322f,.641f,.868f,.688f);
    glyph(b,.013f,.932f,.062f,.429f);
    glyph(b,.616f,.958f,.532f,.451f);
    glyph(b,.331f,.494f,-.417f,-.147f,.36f);
    glyph(b,.291f,.424f,.974f,-.092f,1.28f);
    glyph(b,-.056f,-.014f,.589f,.02f);
    for(float y:{-.279f,-.871f})
        glyph(b,-.17f,y,.753f,y+.029f);
    glyph(b,-.129f,-.225f,-.094f,-.94f);
    glyph(b,.693f,-.265f,.668f,-.922f);
    for(float s:{-1.f,1.f}){
        w.box(p+dx(.479f*s)+dz(.068f),{.168f,.011f,.014f},brass,Gold);
        w.box(p+dx(.578f*s)+dz(.068f),{.029f,.038f,.014f},brass,Gold);
    }
}
void approach(World& w,const Plan& plan){
    // The opening occupies a single bay between two genuine stretches of
    // wall. The jambs sit clear of the player's shoulders and the camera.
    constexpr float door=Plan::gateX;
    float outer=sideX+span*.5f+.11f;
    for(float k:{-1.f,1.f}){
        float a=door+k*.86f,b=k*outer;
        w.barrier({(a+b)*.5f,level+1.4f,back-.028f},{std::abs(a-b),2.86f,.136f});
        vec3 post{door+k*.816f,level,-1.826f};
        w.box(post+up(1.13f),{.142f,2.26f,.473f},cinnabar,Lacquer);
        w.barrier(post+up(1.13f),{.162f,2.26f,.503f});
        for(float h:{.162f,2.024f})
            w.box(post+up(h),{.16f,.076f,.5f},brass,Gold);
        vec3 hook{door+k*.971f,5.887f,-1.335f};
        w.beam(hook,hook-dz(.459f),.036f,wood,Wood,true);
        land::hangingLamp(w,hook,.482f,true,PlumSpray);
    }
    w.box({door,5.81f,-1.882f},{1.72f,.532f,.385f},shadowRed,Wood);
    w.box({door,5.568f,-1.862f},{1.963f,.087f,.54f},vermilion,Lacquer);
    gateTitle(w,plan);

    // The high approach gains 2.88 m; the south one crosses an elevated
    // stone causeway to the four steps at the foot of the shorter tower.
    const bool high=plan.northward();
    const float z0=-(high?2.80f:5.92f);
    const float z1=48.4f-std::abs(plan.center.y)+plan.width(0);
    const int n=high?16:4;
    vec3 a{door,level,z0},b{door,plan.base,z1};
    vec3 landing{door,level,(back+z0)*.5f};
    w.deck(landing,1.76f,back-z0,plan.entry());
    w.box(landing-up(.083f),{1.768f,.166f,back-z0},lightStone,Rock);
    w.stairs(a,b,1.76f,n,plan.entry(),Rock);
    float depth=back-z1;
    w.box({door,1.40f,back-.5f*depth},{1.748f,3.52f,depth},slate,Bricks);
    w.barrier({door,1.40f,back-.5f*depth},{1.748f,3.52f,depth});
    w.box({door,3.14f,back-.5f*depth},{1.791f,.17f,depth},lightStone,Trim);
    for(float k:{-1.f,1.f}){
        vec3 s=dx(.88f*k);
        balustrade(w,{door+s.x,level,-2.052f},a+s);
        rail(w,a+s+up(.098f),b+s,n,false);
        w.beam(a+s,b+s-up(.11f),.083f,slate,Rock,true);
        if(!high){
            vec3 pole{door+s.x,level,-4.14f};
            w.box(pole+up(.617f),{.147f,1.241f,.147f},cinnabar,Lacquer);
            w.box(pole+up(1.372f),{.24f,.276f,.24f},warm,Glow);
            w.box(pole+up(1.545f),{.308f,.073f,.308f},darkTile,Trim);
            w.barrier(pole+up(.778f),{.282f,1.583f,.282f});
            w.light(pole+up(1.373f),.517f);
        }
    }
}

// Each gallery has four structural slabs, with the joints inlaid on
// their upper faces. The shaft in the middle always stays open.
void slab(World& w,float x0,float x1,float z0,float z1,float y,const char* name){
    float width=x1-x0,depth=z1-z0;
    vec3 p{.5f*(x0+x1),y,.5f*(z0+z1)};
    w.deck(p,width,depth,name);
    w.box(p-up(.08f),{width,.16f,depth},rgb(0x985e3e),Wood);
    bool along=depth>width;
    int boards=int(std::round(std::min(width,depth)/.237f));
    for(int i=1;i<boards;i++){
        float t=float(i)/boards-.5f;
        vec3 c=p+(along?dx(width*t):dz(depth*t))+up(.001f);
        vec3 a=along?dz(depth*.5f):dx(width*.5f);
        vec3 b=along?dx(.0032f):dz(.0032f);
        w.panel(c-a-b,c+a-b,c+a+b,c-a+b,wood,Wood);
    }
}
void column(World& w,vec3 p,float head){
    w.barrier(p+up(head*.5f),{.287f,head,.287f});
    w.beam(p,p+up(head),.119f,cinnabar,Lacquer);
    w.box(p+up(.103f),{.289f,.207f,.289f},slate,Rock);
    w.box(p+up(.186f),{.274f,.069f,.274f},lightStone,Trim);
    for(float h:{.274f,head-.417f})
        w.beam(p+up(h),p+up(h+.055f),.124f,brass,Gold);
    w.box(p+up(head-.224f),{.318f,.133f,.318f},jade,Wood);
    w.box(p+up(head-.112f),{.493f,.104f,.493f},vermilion,Lacquer);
}
void outerGallery(World& w,const Plan& plan,int i){
    const float r=plan.width(i),back=plan.rear(i);
    const float x=r-.115f,z=-back+.115f,span=x-z;
    const bool top=i+1==plan.levels;
    const char* name=plan.name(i);
    slab(w,-r,-bay,-back,r,0,name);
    slab(w, bay, r,-back,r,0,name);
    slab(w,-bay,bay,-back,-well,0,name);
    slab(w,-bay,bay,edge,r,0,name);
    float topY=top?3.04f:rise-.262f;
    w.shelter({0,topY,(r-back)*.5f},2*r,r+back);
    for(float s:{-1.f,1.f}){
        // Four deep-red outer posts, stepped capitals, gold band below
        // the eaves and four small wind-swept silk lanterns.
        for(float v:{x,z}){
            vec3 p{x*s,0,v};
            column(w,p,topY);
            // Bracket arms spread the load of the upturned tile corners.
            for(vec3 inward:{dx(-s),dz(v==z?1.f:-1.f)}){
                vec3 q=p+up(topY-.842f);
                w.beam(q,q+inward*.683f+up(.568f),.081f,jade,Wood,true);
                w.beam(q+up(.389f)-inward*.284f,q+up(.389f)+inward*.573f,.072f,cinnabar,Lacquer,true);
                w.beam(q+up(.529f)-inward*.434f,q+up(.529f)+inward*.879f,.064f,azurite,Wood,true);
                w.box(q+up(.639f)+inward*.775f,{.177f,.141f,.177f},ochre,Gold);
            }
            vec3 tip=p+up(topY-.067f)+vec3(s*.423f,0,v==z?-.423f:.423f);
            w.beam(p+up(topY-.281f),tip,.064f,wood,Wood,true);
            land::hangingLamp(w,tip,.831f,top&&s<0,plan.northward()?LotusMark:MoonMark);
        }
        balustrade(w,{x*s,0,z},{x*s,0,x});
        vec3 low{x*s,topY-.074f,(x+z)*.5f};
        w.box(low,{.216f,.21f,span+.45f},cinnabar,Lacquer);
        w.box(low+dx(.108f*s),{.052f,.049f,span+.45f},brass,Gold);
        w.box({0,topY-.074f,s>0?x:z},{2*x+.45f,.21f,.216f},cinnabar,Lacquer);
        w.box({0,topY-.074f,s>0?x+.106f:z-.106f},{2*x+.45f,.049f,.051f},brass,Gold);
    }
    balustrade(w,{-x,0,z},{x,0,z});
    if(i){
        // Nothing tall obstructs the central view down the river.
        balustrade(w,{-x,0,x},{x,0,x},.812f);
    }else{
        // First floor only. The corresponding gap is exactly the width
        // of the approach, even for the offset south bridge.
        float entry=Plan::gateX+plan.sign*plan.center.x;
        for(float k:{-1.f,1.f}){
            vec3 post{entry+k*.88f,0,x};
            column(w,post,topY);
            balustrade(w,{x*k,0,x},post);
        }
    }
}
void window(World& w,vec3 p,float width,float h,bool paper=true){
    w.box(p,{width+.115f,h+.114f,.093f},ink,Wood);
    w.box(p,{width,h,.11f},paper?warm:rgb(0x75ba9a),paper?Window:ArtGlass);
    for(float s:{-1.f,1.f}){
        w.box(p+dx(.345f*s*width),{.044f,h+.064f,.154f},cinnabar,Lacquer);
        w.box(p+up(.329f*s*h),{width+.035f,.044f,.159f},cinnabar,Lacquer);
    }
}

// A small gilt numeral is visible on the newel at every landing, even
// with the HUD off. Strokes are in the plane of the plaque and do not
// require another label texture or a draw call per storey.
void numberedPost(World& w,int n,bool top){
    // At the lookout the two beams above the well run from post to
    // post. Ending the newel at rail height frees the over-shoulder view.
    float h=top?.963f:rise;
    vec3 foot{0,0,edge};
    w.box(foot+up(.5f*h),{.153f,h,.153f},cinnabar,Lacquer);
    w.barrier(foot+up(.5f*h),{.225f,h,.264f});
    vec3 p=foot+up(top?.633f:1.49f)+dz(.096f);
    w.box(p,{.222f,.312f,.058f},brass,Gold);
    w.box(p+dz(.021f),{.194f,.283f,.027f},jade,Lacquer);
    p+=dz(.036f);
    auto line=[&](float x,float y,float a,float b){
        stroke(w,p,{x*.071f,y*.071f},{a*.071f,b*.071f},.0079f);
    };
    if(n<=3){
        for(int k=0;k<n;k++){
            float y=.576f*(n-1-2*k);
            float half=k==n-1?1.f:k==1?.58f:.753f;
            line(-half,y,half,y+.067f);
        }
    }else if(n==4){
        for(float k:{-1.f,1.f}){
            line(k,-.853f,k,.822f);
            line(-1,.765f*k,1,.765f*k);
        }
        line(-.319f,.756f,-.391f,.1f);line(-.391f,.1f,-.817f,-.273f);
        line(.274f,.75f,.279f,-.109f);line(.279f,-.109f,.91f,-.083f);
    }else if(n==5){
        line(-.838f,.85f,.866f,.904f);line(-.716f,.124f,.568f,.18f);
        line(-.129f,.822f,-.4f,-.816f);line(.568f,.216f,.543f,-.823f);
        line(-1,-.88f,1,-.839f);
    }else{
        line(-.19f,1,.138f,.599f);line(-1,.288f,1,.356f);
        line(-.282f,-.159f,-.9f,-.882f);line(.283f,-.1f,.885f,-.953f);
    }
    for(float y:{.20f,1.12f,2.52f})
        if(y<h)w.box(foot+up(y),{.177f,.048f,.177f},brass,Gold);
    if(top)w.box(foot+up(h),{.188f,.069f,.188f},brass,Gold);
}
void incline(World& w,vec3 a,vec3 b,const char* name){
    w.stairs(a,b,bay,10,name);
    for(float sign:{-1.f,1.f}){
        vec3 side=dx(sign*(.5f*bay-.041f));
        vec3 bottom=a+side+up(.115f),top=b+side;
        w.beam(bottom-up(.187f),top-up(.187f),.083f,wood,Wood,true);
        w.beam(bottom+up(.86f),top+up(.86f),.042f,vermilion,Lacquer,true);
        w.beam(bottom+up(.797f),top+up(.797f),.013f,brass,Gold,true);
        for(int j=1;j<10;j++){
            vec3 point=glm::mix(bottom,top,j*.1f);
            w.box(point+up(.341f),{.042f,.968f,.042f},wood,Wood);
        }
    }
}
void hall(World& w,const Plan& plan,int i){
    const bool top=i+1==plan.levels;
    // A pierced timber screen on each side closes the stairwell without
    // hiding the lanterns or the coloured clerestory from the gallery.
    for(float d:{-1.f,1.f}){
        Frame side(w,dx(d*bay),d*PI*.5f);
        float center=d*(edge-well)*-.5f,extent=edge+well;
        w.barrier({center,.5f*rise,0},{extent+.16f,rise,.202f});
        for(float x:{-d*edge,0.f,d*edge,d*well})
            w.box({x,.5f*rise,0},{.156f,rise,.158f},cinnabar,Lacquer);
        w.box({center,.307f,0},{extent,.618f,.102f},rgb(0xccb494),Plaster);
        w.box({center,.637f,0},{extent,.087f,.152f},wood,Wood);
        w.box({center,2.736f,0},{extent,.108f,.188f},jade,Lacquer);
        for(float x:{-.701f,.701f,d*2.07f}){
            window(w,{x,1.647f,0},.92f,1.60f);
            window(w,{x,2.90f,0},1.065f,.199f,false);
        }
    }
    vec3 rail{0,0,-well};
    w.barrier(rail+up(.5f*rise),{2*bay,rise,.207f});
    w.box(rail+up(.372f),{2*bay,.754f,.112f},jade,Lacquer);
    w.box(rail+up(.764f),{2*bay,.118f,.198f},wood,Wood);
    w.box(rail+up(1.794f),{2*bay,.324f,.185f},cinnabar,Lacquer);
    w.box(rail+up(2.648f),{2*bay,.118f,.198f},wood,Wood);
    for(int k=-4;k<=4;k++)
        w.box(rail+dx(k*.31f)+up(1.749f),{.057f,2.112f,.092f},wood,Wood);
    numberedPost(w,i+1,top);
    if(!top){
        // Carved transoms enclose the underside of the following flight
        // but stop above even the first raised step and a tall headpiece.
        vec3 beam{0,2.532f,edge},size{2*bay+.19f,.111f,.192f};
        w.box(beam,size,cinnabar,Lacquer);
        w.faceBarrier(beam,size);
        // Only these transoms stand clear of the timber screen walls.
        for(float k:{-1.f,1.f}){
            vec3 centre{.5f*k*bay,2.927f,edge};
            window(w,centre,bay-.178f,.568f);
            w.faceBarrier(centre,{bay-.063f,.682f,.11f});
        }
    }
    if(!i){
        // A lit paper screen closes the dead space beneath the *return*
        // flight. One can see at a glance which side goes up.
        vec3 p{.5f*bay,1.244f,edge};
        w.barrier(p,{bay,2.488f,.179f});
        w.box(p,{bay,2.488f,.13f},wood,Wood);
        window(w,p+up(.181f)+dz(.047f),1.034f,1.71f);
    }
    if(top){
        // Leave an opening over the last two flights, where a thin floor
        // above the half landing would take away the visitor's headroom.
        balustrade(w,{-bay,0,edge},{0,0,edge});
        // Tie the top of the stair hall into the roof frame.
        for(float z:{-well,edge}){
            vec3 tie{0,2.806f,z},size{2*bay+.38f,.203f,.195f};
            w.box(tie,size,cinnabar,Lacquer);
            w.faceBarrier(tie,size);
        }
        return;
    }
    const char* label=plan.name(i+1);
    slab(w,-bay,bay,-well,-edge,halfRise,label);
    // The central divider is shared by the low and high handrails. It
    // ends where the visitor can step across at either end of the run.
    w.barrier(up(.5f*rise+.447f),{.172f,rise+.894f,edge*2.f+.16f});
    w.box({0,halfRise,-edge},{.15f,rise,.15f},cinnabar,Lacquer);
    incline(w,{-.5f*bay,0,edge},{-.5f*bay,halfRise,-edge},label);
    incline(w,{.5f*bay,halfRise,-edge},{.5f*bay,rise,edge},label);
    // A pierced screen follows the half landing at the correct height.
    // Its continuous upper frame also stops the camera peeking through
    // the rail into the outside gallery during the return turn.
    w.box(rail+up(3.163f),{2*bay,.712f,.102f},wood,Wood);
    vec3 lamp=rail+up(3.04f)+dz(.072f);
    w.box(lamp,{.496f,.353f,.072f},warm,Glow);
    w.sign(lamp+dz(.041f),vec2(.253f),plan.northward()?10:7,shadowRed);
    for(float d:{-1.f,1.f}){
        w.box(lamp+dx(.256f*d),{.048f,.38f,.106f},cinnabar,Lacquer);
        w.box(lamp+up(.184f*d),{.57f,.028f,.106f},brass,Gold);
        window(w,rail+up(3.118f)+dx(.795f*d),.84f,.453f,false);
    }
    w.light(lamp+dz(.11f),.62f);
}

// Ring roofs have a genuine central opening. Their four lifted ridges
// terminate below the gallery of the next storey instead of intersecting
// a hidden slab or cutting across the stairs.
void eaves(World& w,const Plan& p,int i){
    float width=p.width(i),rear=p.rear(i);
    if(i==p.levels-1){
        float depth=.5f*(rear+width),center=.5f*(width-rear);
        w.roof({0,3.084f,center},width+1.14f,depth+1.14f,2.299f,width+1.027f,.876f);
        vec3 peak{0,5.482f,center};
        w.beam(peak,peak+up(2.85f),.073f,brass,Gold);
        w.faceBarrier(peak+up(1.425f),{.146f,2.85f,.146f});
        for(int k=0;k<6;k++)
            land::finial(w,peak+up(.198f+k*.318f),.494f-.057f*k,.153f,brass);
        land::finial(w,peak+up(2.574f),.186f,.349f,warm);
        return;
    }
    auto corner=[](int j,float width,float rear,float reach){
        j%=4;
        return vec3((j==0||j==3)?-width-reach:width+reach,0,j<2?width+reach:-rear-reach);
    };
    constexpr int cuts=12,rows=4;
    for(int face=0;face<4;face++){
        auto point=[&](int k,int j){
            float u=float(k)/cuts,v=float(j)/rows;
            auto line=[&](int level,float reach){
                float a=p.width(level),b=p.rear(level);
                return glm::mix(corner(face,a,b,reach),corner(face+1,a,b,reach),u);
            };
            float curl=.741f*sq(sq(2*u-1.f))*(1.f-v);
            return glm::mix(line(i,1.16f),line(i+1,-.013f),v)
                 +up(rise-.806f+curl+.644f*v*(.52f+.48f*v));
        };
        float widthUV=glm::distance(point(0,0),point(cuts,0))/cuts;
        const vec2 uv(widthUV,.38f);
        for(int j=0;j<rows;j++){
            for(int k=0;k<cuts;k++){
                w.panel(point(k,j),point(k+1,j),point(k+1,j+1),point(k,j+1),
                        darkTile,Tile,uv,uv*vec2(k,j));
            }
            w.roofBeam(point(0,j),point(0,j+1),.079f,darkTile*1.12f);
        }
        for(int k=0;k<cuts;k++){
            vec3 a=point(k,0),b=point(k+1,0);
            w.panel(a-up(.169f),b-up(.169f),b,a,shadowRed,Wood);
            w.beam(a-up(.153f),b-up(.153f),.024f,ochre,Wood,true);
            w.roofBeam(a,b,.051f,darkTile*1.19f);
        }
        vec3 tip=point(0,0),outward=glm::sign(vec3(tip.x,0,tip.z));
        w.roofBeam(tip,tip+outward*.174f+up(.235f),.083f,darkTile);
        w.oval(tip+outward*.17f+up(.26f),{.072f,.107f,.072f},brass,Gold);
    }
}
// Qixia's east lookout. Bronze body, crown, tongue and the braided tail
// form one pendulum. The log hangs on a separate pair of cords. Both
// centres sit outside the guard, keeping the complete gallery passable.
void lookoutBell(World& w){
    constexpr float base=2.66f;
    Frame bell(w,{3.28f,base,.12f});
    const vec3 bronze=rgb(0x9f7840),patina=rgb(0x467164),gold=rgb(0xddb060);
    for(float z:{0.f,1.02f}){
        w.box({-.243f,.201f,z},{1.049f,.166f,.207f},cinnabar,Lacquer);
        w.box({-.037f,.113f,z},{.406f,.048f,.243f},brass,Gold);
        w.box({-.013f,.057f,z},{.208f,.092f,.236f},ink,Metal);
    }
    w.box({-.058f,.295f,.484f},{.202f,.104f,2.188f},wood,Wood);
    w.box({-.592f,.011f,.516f},{.117f,.452f,1.948f},jade,Lacquer);
    w.box({-.586f,-.227f,.516f},{.142f,.079f,1.963f},gold,Gold);
    const int fixed=w.motion;
    w.motion=200;
    w.beam(up(.018f),up(-.252f),.046f,ink,Metal);
    for(float d:{-1.f,1.f}){
        w.beam(up(-.145f),{.147f*d,-.232f,0},.042f,bronze,Metal);
        w.beam({.147f*d,-.232f,0},{.099f*d,-.419f,0},.037f,bronze,Metal);
    }
    // Turn the outside and return up the hollow inside. The slight
    // scallop of the lip carries through to the inner rim.
    struct Ring {float y,r;vec3 hue;};
    const Ring rings[]={
        {-.371f,.001f,bronze},{-.386f,.169f,bronze},{-.453f,.263f,patina},
        {-.567f,.318f,bronze},{-.629f,.331f,bronze},{-.638f,.344f,gold},
        {-.663f,.344f,gold},{-.677f,.333f,bronze},{-.824f,.337f,patina},
        {-.836f,.347f,gold},{-.86f,.347f,gold},{-.869f,.338f,bronze},
        {-1.103f,.36f,patina},{-1.12f,.374f,bronze},{-1.139f,.374f,gold},
        {-1.155f,.367f,bronze},{-1.238f,.392f,bronze},{-1.312f,.438f,bronze},
        {-1.341f,.442f,gold},{-1.367f,.425f,bronze},{-1.356f,.391f,ink},
        {-1.201f,.343f,ink},{-.754f,.302f,ink},{-.501f,.201f,ink},
        {-.458f,.001f,ink}
    };
    constexpr int sides=32;
    for(unsigned i=1;i<std::size(rings);i++){
        auto at=[](Ring row,float a){
            float ripple=.018f*glm::smoothstep(1.22f,1.35f,-row.y)*cosf(6*a);
            return radial(a)*row.r+up(row.y+ripple);
        };
        for(int k=0;k<sides;k++){
            float a=k*2*PI/sides,b=(k+1)*2*PI/sides;
            w.panel(at(rings[i-1],a),at(rings[i-1],b),at(rings[i],b),at(rings[i],a),
                    rings[i].hue,rings[i].hue==gold?Gold:Metal);
        }
    }
    const int seals[]={2,3,4,5}; // Spring, summer, autumn and winter.
    for(int i=0;i<4;i++){
        Frame seal(w,vec3(0),i*.5f*PI);
        vec3 p{0,-.985f,.35f};
        w.beam(p-dz(.029f),p+dz(.014f),.114f,bronze,Gold);
        w.beam(p+dz(.014f),p+dz(.017f),.093f,patina,Metal);
        w.sign(p+dz(.019f),vec2(.156f),seals[i],warm);
        for(int k=-2;k<=2;k++)
            w.oval(up(-.755f)+radial(PI*.5f+k*.309f)*.332f,vec3(.029f),gold,Gold);
    }
    w.beam(up(-.556f),up(-1.448f),.027f,ink,Metal);
    w.oval(up(-1.414f),vec3(.078f),bronze,Metal);
    w.beam(up(-1.462f),up(-1.726f),.014f,vermilion,Cloth);
    w.box(up(-1.762f),{.124f,.201f,.032f},gold,Metal);

    w.motion=300;
    Frame strike(w,dz(1.02f));
    vec3 mallet=up(-1.22f);
    w.beam(mallet-dz(.48f),mallet+dz(.48f),.078f,ochre,Wood);
    for(float d:{-1.f,1.f}){
        vec3 anchor=dz(.313f*d);
        w.beam(anchor+up(.308f),anchor+mallet,.017f,vermilion,Cloth);
        w.beam(anchor+mallet-dz(.056f),anchor+mallet+dz(.056f),.087f,shadowRed,Cloth);
        w.beam(mallet+dz(.409f*d),mallet+dz(.444f*d),.084f,brass,Gold);
    }
    // The red pull lies over the rail, below the sight line to the town.
    vec3 tail=mallet+dz(.299f),pull=tail+vec3(-.255f,-.388f,.094f);
    w.beam(tail,pull,.019f,vermilion,Cloth);
    w.oval(pull,vec3(.052f),gold,Gold);
    for(int k=0;k<6;k++)
        w.beam(pull,pull+radial(PI*k/3.f)*.031f-up(.167f),.012f,shadowRed,Cloth);
    w.motion=fixed;
}
void build(World& w,bool theatre){
    auto& plan=theatre?pagoda::south:pagoda::north;
    approach(w,plan);
    vec3 center{-plan.sign*plan.center.x,plan.base,48.4f-std::abs(plan.center.y)};
    Frame local(w,center);
    float width=plan.width(0),rear=plan.rear(0);
    float depth=width+rear,mid=(width-rear)*.5f;
    w.box({0,-plan.base*.5f-.26f,mid},{2*width-.146f,plan.base+.20f,depth-.116f},slate,Bricks);
    w.box({0,-.279f,mid},{2*width+.093f,.225f,depth+.095f},lightStone,Rock);
    w.barrier({0,-plan.base*.5f-.26f,mid},{2*width-.146f,plan.base+.20f,depth-.116f});
    w.barrier({0,-.279f,mid},{2*width+.093f,.225f,depth+.095f});
    for(int i=0;i<plan.levels;i++){
        Frame tier(w,up(rise*i));
        outerGallery(w,plan,i);
        hall(w,plan,i);
        eaves(w,plan,i);
        if(plan.northward()&&i==plan.levels-1)lookoutBell(w);
    }
}
} // namespace tower
