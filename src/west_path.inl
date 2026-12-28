// Included in scenery.cpp inside namespace zh. Keep the upper path and
// the lower path independent where the pavilion overhangs the tea walk.
namespace west {
using namespace ridge;
const vec3 pinewood=rgb(0x825638),railWood=rgb(0x6b4029),brass=rgb(0xb6874b);
const vec3 granite=rgb(0x9f9d8c),slate=rgb(0x676c62);
constexpr const char *trail="西山茶径",*poolBridge="听泉桥",*lookout="观澜亭";
constexpr float dryingX=-30.19f,dryingZ=-4.14f,dryingHalf=1.39f;
// Leave the rear doorway steps and their stone sills clear of the bank.
constexpr float wallFront=26.06f,wallBack=26.22f;

// A graded bank meets the two staircases and disappears into the existing
// hills behind them. Cut a shallow ravine beneath both bridges.
float slope(float x,float z){
    float terrace=glm::clamp(std::min(z-north.foot(),south.foot()-z)/4.32f,0.f,1.f);
    float shelf=glm::mix(first,tea,terrace);
    float upperGrade=glm::clamp(std::min(z-north.upperFoot(),south.upperFoot()-z)/4.9f,0.f,1.f);
    float descent=1.f-glm::smoothstep(1.42f,2.12f,std::abs(z-dryingZ));
    float climb=glm::clamp((x+inside)/2.16f,0.f,1.f);
    float y=shelf-.35f+climb*(bridge-tea+upperGrade*(top-bridge));
    if(x< -upper+.39f)y=glm::mix(y,tea-.43f,descent);
    float cut=1.f-glm::smoothstep(1.12f,1.64f,std::abs(z-stream));
    float bed=4.76f+1.49f*glm::smoothstep(29.1f,30.01f,x);
    y=glm::mix(y,bed,cut);
    y=glm::mix(y,11.65f+1.52f*sinf(.31f*z)+1.08f*cosf(.54f*x+.127f*z),
               glm::smoothstep(32.75f,38.5f,x));
    float ends=glm::smoothstep(0.f,6.4f,std::min(z+34.f,13.2f-z));
    float bank=.18f+ends*y*glm::smoothstep(wallFront,wallBack,x)*(1.f-glm::smoothstep(39.f,48.f,x));
    // A shallow cutting between tea bushes leads out of the pavilion.
    // Keep the sampled bank below the paving, including the triangles
    // interpolated across either edge of the cut.
    float trail=glm::smoothstep(32.42f,33.45f,x)*(1.f-glm::smoothstep(38.55f,40.f,x));
    trail*=1.f-glm::smoothstep(2.01f,3.15f,std::abs(z-summitZ));
    return glm::mix(bank,std::min(bank,top-.27f),trail);
}
// Render the bed of the ravine from the same cross-sections as its
// water. The profile reaches both lips, then falls away beneath the spray.
struct Section {float x,y,radius,speed;};
constexpr Section profile[]={
    {-35.32f,9.88f,.392f,.35f},{-34.79f,9.788f,.525f,.51f},{-34.44f,9.695f,.522f,.72f},
    {-34.26f,9.512f,.481f,1.07f},{-34.071f,9.095f,.453f,1.46f},{-33.88f,8.331f,.405f,2.20f},
    {-33.705f,7.426f,.357f,2.76f},{-33.59f,6.816f,.482f,3.17f},{-33.416f,6.809f,.681f,.98f},
    {-32.88f,6.772f,.85f,.561f},{-30.53f,6.722f,.756f,.46f},{-29.87f,6.68f,.592f,.563f},
    {-29.65f,6.603f,.523f,.79f},{-29.52f,6.426f,.494f,1.136f},{-29.35f,6.014f,.456f,1.68f},
    {-29.184f,5.322f,.402f,2.25f},{-28.981f,5.275f,.654f,.898f},{-28.39f,5.24f,.812f,.564f},
    {-27.14f,5.174f,.851f,.478f},{-26.61f,5.098f,.576f,.362f}
};
vec3 point(Section q){
    return {q.x,q.y,stream+.089f*sinf(1.73f*q.x)};
}
float bedHeight(float x,float z,float soil){
    unsigned i=1;
    while(i+1<std::size(profile)&&x>profile[i].x)++i;
    auto a=profile[i-1],b=profile[i];
    float t=glm::clamp((x-a.x)/(b.x-a.x),0.f,1.f);
    vec3 center=glm::mix(point(a),point(b),t);
    float width=glm::mix(a.radius,b.radius,t);
    float lateral=std::abs(z-center.z);
    float depth=.105f+.232f*glm::smoothstep(.43f,.78f,width);
    // The current scours a deeper groove through the two timber bays.
    // Include the cross-beams in the clearance and ease down before the
    // first shoulder reaches them. Both channels remain shallow enough
    // to keep a foot planted.
    constexpr float headroom=.334f+walkHeight+.121f;
    float bottom=glm::mix(center.y-depth,bridge-headroom,glm::smoothstep(-33.59f,brow-.27f,x));
    // A shallow ramp of gravel joins the two channels below the little
    // cascade. Keep its grade traversable in both directions.
    float high=upper+.84f,low=inside-.15f;
    bottom=glm::mix(bottom,tea-headroom,glm::clamp((x-high)/(low-high),0.f,1.f));
    float bed=glm::mix(bottom,center.y+.026f,glm::smoothstep(.52f,1.07f,lateral/width));
    float fade=std::max(glm::smoothstep(width+.05f,width+.53f,lateral),
                        glm::smoothstep(.02f,.32f,std::abs(x-center.x)));
    return glm::mix(bed,soil,fade);
}
// Subdivide only the gully. The outer edges still interpolate the original
// bank vertices so there is no lip where the grassy hillside resumes.
void bedPatch(World& w,const Vertex& a,const Vertex& b,const Vertex& c,const Vertex& d){
    auto sample=[&](float x,float z){
        float u=(x-a.p.x)/(b.p.x-a.p.x),v=(z-a.p.z)/(d.p.z-a.p.z);
        vec3 n=glm::mix(glm::mix(a.n,b.n,u),glm::mix(d.n,c.n,u),v);
        float y=glm::mix(glm::mix(a.p.y,b.p.y,u),glm::mix(d.p.y,c.p.y,u),v);
        constexpr float e=.046f;
        float dx=e*n.x/n.y,dz=e*n.z/n.y;
        vec3 normal{bedHeight(x-e,z,y+dx)-bedHeight(x+e,z,y-dx),2*e,
                    bedHeight(x,z-e,y+dz)-bedHeight(x,z+e,y-dz)};
        return Vertex{{x,bedHeight(x,z,y),z},glm::normalize(normal),{-x,z},a.tint};
    };
    auto strip=[&](float left,float right){
        int steps=std::max(1,int(std::ceil((left-right)/.26f)));
        for(int i=0;i<steps;i++){
            float x0=glm::mix(left,right,float(i)/steps),x1=glm::mix(left,right,float(i+1)/steps);
            for(int j=0;j<6;j++){
                float z0=glm::mix(a.p.z,d.p.z,j/6.f),z1=glm::mix(a.p.z,d.p.z,(j+1)/6.f);
                land::patch(w,sample(x0,z0),sample(x1,z0),sample(x1,z1),sample(x0,z1));
            }
        }
    };
    float x=a.p.x;
    for(int i=int(std::size(profile))-1;i>=0;i--){
        if(profile[i].x>=x||profile[i].x<=b.p.x)continue;
        strip(x,profile[i].x);
        x=profile[i].x;
    }
    strip(x,b.p.x);
}
void bank(World& w){
    constexpr float stations[]={wallFront,wallBack,28.41f,29.21f,30.57f,32.7f,34.1f,36.1f,38.5f,42.5f,48.f};
    auto pt=[](float x,float z){
        constexpr float k=.29f;
        float left=x==wallBack?x:x-k;
        vec3 n{(slope(x+k,z)-slope(left,z))*(2*k/(x+k-left)),2*k,slope(x,z-k)-slope(x,z+k)};
        return Vertex{{-x,slope(x,z),z},glm::normalize(n),{x,z},vec4(rgb(0x516a42),float(Hillside))};
    };
    // The grading changes abruptly behind the drying terrace. Include
    // both cuts as sample rows so the long triangle diagonal cannot fill
    // the corner of the terrace with a wedge of soil.
    std::vector<float> rows{dryingZ-dryingHalf-.02f,dryingZ+dryingHalf+.02f};
    for(int iz=0;iz<=61;iz++)rows.push_back(-34.f+.795f*iz);
    std::sort(rows.begin(),rows.end());
    for(size_t iz=1;iz<rows.size();iz++){
        float z=rows[iz-1],end=rows[iz];
        for(unsigned i=1;i<std::size(stations);i++){
            float x0=stations[i-1],x1=stations[i];
            auto a=pt(x0,z),b=pt(x1,z),c=pt(x1,end),d=pt(x0,end);
            if(i==1&&std::max(b.p.y,c.p.y)>lane+.06f){
                // At the outer edge the grass used to gain over six
                // metres in less than a step. Continue the staircase masonry down
                // to the soil, with a level coping at each change of grade.
                int count=std::max(1,int(ceilf(std::abs(b.p.y-c.p.y)/.145f)));
                float span=(end-z)/count;
                for(int k=0;k<count;k++){
                    float h=glm::mix(b.p.y,c.p.y,(k+.5f)/count);
                    vec3 pos{-.5f*(x0+x1),.5f*h,z+(k+.5f)*span};
                    vec3 size{x1-x0,h,span};
                    w.box(pos-up(.053f),size-up(.106f),slate,BlueBrick);
                    land::box(w,pos+up(.5f*h-.053f),{size.x,.106f,span},granite,Trim);
                    w.barrier(pos,size);
                }
            }else if(i>1&&x0<36.f&&z<stream+1.5f&&end>stream-1.5f){
                bedPatch(w,a,b,c,d);
            }else land::patch(w,a,b,c,d);
        }
    }
}

// One timber cap, a knee rail and a rhythm of mortised posts. Divide
// inclined guards into short height intervals so a hand sliding along the
// rail sees the same geometry as the eye and the character controller.
void guard(World& w,vec3 a,vec3 b){
    int n=std::max(1,int(ceilf(glm::length(b-a)/1.37f)));
    w.beam(a+up(.933f),b+up(.933f),.053f,pinewood,Wood,true);
    w.beam(a+up(.426f),b+up(.426f),.035f,railWood,Wood,true);
    for(int i=0;i<=n;i++){
        vec3 p=glm::mix(a,b,i/float(n));
        w.box(p+up(.423f),{.114f,1.177f,.114f},railWood,Wood);
        w.box(p+up(.992f),{.142f,.06f,.142f},brass,Metal);
        if(i==n)break;
        vec3 q=glm::mix(a,b,(i+1)/float(n));
        w.barrier(.5f*(p+q)+up(.48f),glm::abs(p-q)+vec3(.14f,1.096f,.14f));
    }
}

void lamp(World& w,vec3 p){
    w.box(p+up(.56f),{.166f,1.21f,.166f},railWood,Wood);
    w.box(p+up(1.145f),{.351f,.093f,.351f},dark,Wood);
    w.box(p+up(1.337f),{.256f,.318f,.256f},rgb(0xffc468),ArtGlass);
    for(float u:{-.128f,.128f})for(float v:{-.128f,.128f})
        w.box(p+vec3(u,1.332f,v),{.031f,.363f,.031f},dark,Wood);
    w.box(p+up(1.521f),{.422f,.06f,.422f},rgb(0x495551),Metal);
    w.box(p+up(1.582f),{.288f,.081f,.288f},rgb(0x586359),Metal);
    w.barrier(p+up(.796f),{.39f,1.66f,.39f});
    w.light(p+up(1.349f),.71f);
}

void steps(World& w,vec3 start,vec3 end,float width,int count){
    w.stairs(start,end,width,count,trail,Rock);
    vec3 edge=glm::normalize(glm::cross(end-start,up(1)))*(.5f*width-.025f);
    if(start.y>lane){
        // The retaining wall continues below the uphill flight. It is
        // particularly visible behind the cut-out for the drying rack.
        vec3 center=(start+end)*.5f;
        vec3 size=glm::abs(end-start)+glm::abs(edge*2.f);
        float bottom=start.y==bridge?tea-1.12f:lane-.1f;
        center.y=.5f*(start.y+bottom);
        size.y=start.y-bottom;
        w.box(center,size,slate,BlueBrick);
        w.barrier(center,size);
        w.box({center.x,start.y-.098f,center.z},size*vec3(1,0,1)+vec3(.067f,.193f,.069f),
              granite*.892f,Trim);
    }
    for(float side:{-1.f,1.f})guard(w,start+edge*side,end+edge*side);
}

void slab(World& w,float left,float right,float from,float to,float y,const char* label=trail){
    vec3 p{(left+right)*.5f,y,(from+to)*.5f};
    float width=right-left,depth=std::abs(to-from);
    w.deck(p,width,depth,label);
    w.box(p-up(.116f),{width,.232f,depth},granite,Paving);
    if(y==top)return;
    // Both first landings cantilever over the narrow footpath beside
    // the lower flight. Keep standing room below the projecting bricks.
    float masonry=y==first?.683f:.861f;
    vec3 center=p-up(.2065f+.5f*masonry),size(width-.064f,masonry,depth-.064f);
    w.box(center,size,slate,BlueBrick);
    w.barrier(center,size);
}

void bridgeWalk(World& w,float left,float right,float y){
    float x=(left+right)*.5f,width=right-left,depth=north.upperFoot()-north.exit();
    w.deck({x,y,stream},width,depth,poolBridge,true);
    for(int k=0;k<12;k++)
        w.box({x,y-.057f,north.exit()+depth*(k+.5f)/12.f},
              {width,.114f,depth/12.f-.005f},pinewood*(1.13f+.057f*sinf(2.45f*k)),Wood);
    for(float u:{left+.116f,right-.116f}){
        vec3 beam{u,y-.21f,stream},size{.16f,.247f,depth+.182f};
        w.box(beam,size,dark,Wood);
        w.faceBarrier(beam,size);
        for(float s:{-1.f,1.f})
            land::brace(w,{u,y-.33f,stream+s*.536f},{u,y-1.24f,stream+s*1.61f},.073f,railWood);
    }
}

void ascent(World& w,ridge::Approach a){
    const float outer=a.gate-a.dir*1.21f;
    // The paving in the rear alley already reaches the lower riser.
    w.deck({(startX-17.95f)*.5f,lane,a.gate},-17.95f-startX,1.96f,trail);
    steps(w,{startX,lane,a.gate},{firstEndX,first,a.gate},1.96f,16);
    slab(w,inside,firstEndX,outer,a.foot(),first);
    guard(w,{inside,first,outer},{firstEndX,first,outer});
    guard(w,{inside,first,outer+.08f*a.dir},{inside,first,a.foot()-.1f*a.dir});
    lamp(w,{firstEndX,first,outer+.087f*a.dir});
    steps(w,{valleyX,first,a.foot()},{valleyX,tea,a.head()},outside-inside,16);
    slab(w,inside,outside,a.head(),a.exit(),tea);
    steps(w,{inside,tea,a.turn()},{upper,bridge,a.turn()},2.06f,8);
    slab(w,brow,upper,a.head(),a.exit(),bridge);
    guard(w,{brow,bridge,a.head()},{upper,bridge,a.head()});
    guard(w,{brow,bridge,a.head()+.08f*a.dir},{brow,bridge,a.exit()-.098f*a.dir});
    lamp(w,{upper,bridge,a.head()});
    steps(w,{passX,bridge,a.upperFoot()},{passX,top,a.summit()},2.08f,18);
    guard(w,{upper,top,a.summit()},{outside,top,a.summit()});
}

void teaWalk(World& w){
    // A trail at the middle contour continues directly to the other
    // staircase. One short bay opens into the tea-drying terrace.
    bridgeWalk(w,inside,outside,tea);
    bridgeWalk(w,brow,upper,bridge);
    // Three bays leave the central sight line unobstructed at both falls.
    for(float x:{brow,upper})
        guard(w,{x,bridge,north.exit()},{x,bridge,north.upperFoot()-.088f});
    slab(w,inside,outside,north.upperFoot(),south.exit(),tea);
    slab(w,dryingX,inside,dryingZ-dryingHalf,dryingZ+dryingHalf,tea);
    guard(w,{outside,tea,north.head()+.09f},{outside,tea,south.head()-.09f});
    guard(w,{inside,tea,north.exit()},{inside,tea,north.upperFoot()});
    guard(w,{inside,tea,north.upperFoot()+.122f},{inside,tea,dryingZ-dryingHalf});
    guard(w,{inside,tea,dryingZ+dryingHalf},{inside,tea,south.exit()});
    for(float s:{-1.f,1.f}){
        float z=dryingZ+s*dryingHalf;
        guard(w,{dryingX,tea,z},{inside-.105f,tea,z});
    }
    guard(w,{dryingX,tea,dryingZ-dryingHalf+.116f},{dryingX,tea,dryingZ+dryingHalf-.116f});
    for(auto a:{north,south}){
        lamp(w,{outside,tea,a.exit()});
        lamp(w,{outside,top,a.summit()});
    }
    w.shelter({valleyX,top-.232f,summitZ},outside-inside,south.summit()-north.summit());
    for(float s:{-1.f,1.f}){
        float z=summitZ+s*1.963f;
        for(float x:{outside-.019f,inside+.026f}){
            vec3 p{x,.5f*(top+tea),z},size{.194f,top-tea,.196f};
            w.box(p,size,railWood,Wood);
            w.barrier(p,size);
            w.box({x,tea+.191f,z},{.285f,.392f,.284f},slate,Rock);
            w.beam({x,top-1.274f,z},{valleyX,top-.37f,z},.076f,pinewood,Wood,true);
        }
        w.box({valleyX,top-.32f,z},{2.571f,.218f,.251f},railWood,Wood);
    }
}

void pavilion(World& w){
    slab(w,brow,outside,north.summit(),south.summit(),top,lookout);
    guard(w,{outside,top,north.summit()+.103f},{outside,top,south.summit()-.103f});
    guard(w,{brow,top,north.summit()+.113f},{brow,top,summitZ-1.12f});
    guard(w,{brow,top,summitZ+1.12f},{brow,top,south.summit()-.113f});
    Frame center(w,{-30.49f,top,summitZ});
    constexpr float span=1.876f,eave=3.138f;
    const vec3 umber=rgb(0x772e20),bronze=rgb(0xd99a51),teal=rgb(0x376559);
    w.shelter(up(eave),5.36f,5.36f);
    for(int i=0;i<4;i++){
        Frame side(w,{},i*PI*.5f);
        vec3 foot{-span,0,span};
        w.beam(foot,foot+up(eave),.121f,umber,Lacquer);
        w.box(foot+up(.138f),{.354f,.276f,.354f},granite,Rock);
        w.barrier(foot+up(eave*.5f),{.348f,eave,.348f});
        for(float y:{.307f,2.465f})w.beam(foot+up(y),foot+up(y+.064f),.138f,bronze,Gold);
        w.box({0,2.879f,span},{4.675f,.262f,.212f},umber,Lacquer);
        w.box({0,2.878f,span+.107f},{3.623f,.171f,.019f},teal,Trim);
        w.box({0,2.738f,span},{4.183f,.054f,.241f},bronze,Gold);
        w.box(foot+up(3.053f),{.418f,.154f,.434f},teal,Wood);
        for(float u:{-1.f,1.f}){
            vec3 beamFoot{u*span,2.227f,span};
            w.beam(beamFoot,beamFoot+vec3(-u*.632f,.561f,0),.074f,pinewood,Wood,true);
            w.box(beamFoot+vec3(-u*.326f,.467f,0),{.328f,.126f,.135f},umber,Lacquer);
        }
        if(i==1||i==3)for(float u:{-1.f,1.f})
            w.lantern({u*1.596f,2.874f,span+.267f},.688f,i==1);
        if(i%2==0){
            // Side seats leave both stairways and the view towards the
            // river open. The lower rail continues behind the back rest.
            vec3 seat{i==0?.976f:-.976f,.446f,2.29f};
            w.box(seat,{1.826f,.112f,.462f},pinewood,Wood);
            w.barrier(seat-up(.088f),{1.852f,.774f,.495f});
            if(i==2)teapot(w,seat+vec3(-.357f,.057f,0),.12f);
            for(float u:{-.644f,.644f})
                w.box(seat+vec3(u,-.251f,0),{.149f,.404f,.364f},railWood,Wood);
        }
        w.beam(foot+up(2.98f),up(eave+1.286f),.117f,dark,Wood,true);
    }
    w.roof(up(eave),2.844f,2.825f,1.447f,2.749f,.759f);
    w.beam(up(eave+1.465f),up(eave+2.556f),.067f,brass,Metal);
    for(int n=0;n<3;n++){
        float r=.264f-.051f*n;
        w.oval(up(eave+1.73f+.196f*n),{r,.105f,r},bronze,Metal);
    }
    w.oval(up(eave+2.426f),{.118f,.212f,.118f},bronze,Gold);
}

// Bamboo sieves on a waist-high rack, with a few green shoots still
// spread out to wilt. Keep the working side of the table accessible.
void dryingRack(World& w){
    Frame local(w,{dryingX+.472f,tea,dryingZ});
    w.box({0,.793f,0},{.632f,.071f,2.131f},railWood,Wood);
    w.barrier({0,.474f,0},{.696f,.976f,2.144f});
    for(float u:{-1.f,1.f})for(float v:{-1.f,1.f})
        w.box({.24f*u,.401f,.899f*v},{.068f,.806f,.069f},pinewood,Wood);
    for(float z:{-.676f,0.f,.676f}){
        vec3 p{0,.836f,z};
        vec3 straw=rgb(0xc88a45);
        w.beam(p,p+up(.042f),.301f,straw,Wicker);
        for(int i=0;i<12;i++){
            vec3 a=p+radial(i*PI/6.f)*.304f,b=p+radial((i+1)*PI/6.f)*.304f;
            w.panel(a,b,b+up(.086f),a+up(.086f),straw*.861f,Wicker);
            w.beam(a+up(.086f),b+up(.086f),.011f,straw,Bamboo,true);
        }
        for(int i=0;i<43;i++){
            float t=2.39996f*i;
            vec3 a=p+up(.044f+w.rnd(.001f,.009f))+radial(t)*(.0376f*sqrtf(float(i)));
            vec3 u=radial(t+.74f)*.053f,v=radial(t+2.31f)*.021f;
            w.panel(a-u,a+v,a+u+up(.015f),a-v,reed*w.rnd(.52f,.932f),Bamboo);
        }
    }
}

// A broken rock skirt closes the bank beneath each curve of the water.
// Use a few broad facets, leaving the small-scale relief to the rock finish.
void boulder(World& w,vec3 p,vec3 scale,float phase){
    auto point=[&](int i,int level){
        float a=phase+i*(PI*.25f);
        float d=.99f+.175f*cosf(a*3.f+phase)+.081f*sinf(a+level*3.f);
        float r=level==0?.863f:level==1?1.02f:.669f;
        float tilt=level*.137f*sinf(phase*3.42f);
        float y=level==0?-1.18f:level==1?.232f+.241f*sinf(3*a):.817f+.162f*cosf(a);
        return p+scale*(radial(a)*r*d+dx(tilt)+up(y));
    };
    vec3 rock=glm::mix(rgb(0x424939),rgb(0x7c7464),w.rnd())*w.rnd(.71f,1.04f);
    vec4 tint(rock,float(Crag));
    auto vertex=[&](int i,int k,vec3 facet){
        vec3 a=point(i,k);
        vec3 n=(a-p)/scale;
        n.y=k==0?-.04f:k==1?.106f:.74f;
        n=glm::normalize(n/scale);
        return Vertex{a,glm::normalize(glm::mix(n,facet,.32f)),{0,0},tint};
    };
    auto& mesh=w.block(p).mesh;
    for(int i=0;i<8;i++){
        for(int k=0;k<2;k++){
            vec3 n=glm::normalize(glm::cross(point(i+1,k+1)-point(i,k),point(i+1,k)-point(i,k+1)));
            mesh.quad(vertex(i,k,n),vertex(i,k+1,n),vertex(i+1,k+1,n),vertex(i+1,k,n));
            land::quad(w,point(i,k),point(i,k+1),point(i+1,k+1),point(i+1,k));
        }
        vec3 tip=p+up(.986f*scale.y);
        vec3 n=glm::normalize(glm::cross(tip-point(i,2),point(i+1,2)-point(i,2)));
        mesh.tri(vertex(i,2,n),{tip,up(1),{0,0},tint},vertex(i+1,2,n));
        land::face(w,point(i,2),tip,point(i+1,2));
    }
}

void cascade(World& w){
    // Inset each hold by the shin clearance. Hands catch the exposed
    // rock on ascent, but the rear heel can clear it on the way down.
    float base=bridge-walkHeight-.455f;
    for(int i=7;i>=3;--i){
        auto lip=point(profile[i]);
        float top=bedHeight(lip.x,lip.z,lip.y)-.017f;
        w.faceBarrier({lip.x-shinRadius-.244f,.5f*(base+top),lip.z},
                      {.488f,top-base,1.42f*profile[i].radius});
        base=top-.021f;
    }
    // Distance in UV space is integrated travel time. The stream widens
    // and slows in its two pools, then narrows and gathers speed again.
    float time=0;
    // Three rails of whitewater break around the lip. Smooth normals
    // between sample stations prevent a fixed crease in the falling water.
    auto drop=[&](int i,float a,float clock){
        const auto& section=profile[i];
        vec3 across=dz(-section.radius);
        vec3 before=i?point(profile[i-1]):point(section);
        vec3 after=i+1<int(std::size(profile))?point(profile[i+1]):point(section);
        vec3 n=glm::normalize(glm::cross(after-before,across));
        float steep=1.f-n.y;
        float ridge=cosf(a*11.2f+.56f*clock)+.461f*cosf(a*18.21f+clock);
        float impact=i==7||i==15?1.f:i==8||i==16?.83f:i==6||i==14?.62f:i==9||i==17?.16f:0.f;
        float edge=1.f-a*a;
        vec3 p=point(section)+across*a+n*(.006f+.031f*steep)*(ridge+.431f*edge);
        n=glm::normalize(n+dz(-.15f*steep*sinf(11.2f*a+.56f*clock)));
        return Vertex{p,n,{clock,a},{impact,0,0,float(Spring)}};
    };
    for(unsigned i=1;i<std::size(profile);i++){
        auto p=profile[i-1],q=profile[i];
        vec3 a=point(p),b=point(q);
        float interval=glm::length(a-b)*2.f/(p.speed+q.speed);
        vec3 ua=dz(p.radius),ub=dz(q.radius);
        auto& sheet=w.block((a+b)*.5f).mesh;
        for(int k=-8;k<8;++k){
            float u=k*.125f,v=u+.125f;
            land::spring(w,sheet,drop(i-1,u,time),drop(i,u,time+interval),
                         drop(i,v,time+interval),drop(i-1,v,time),p.x>=upper||p.y-q.y<.6f*(q.x-p.x));
        }
        time+=interval;
        for(float side:{-1.f,1.f}){
            vec3 l=a+ua*side,r=b+ub*side;
            w.panel(l,r,r-up(1.28f),l-up(1.28f),slate*.771f,Rock);
            if(i%2==0&&i!=10&&i!=18){
                float h=.552f+.31f*(p.speed+q.speed);
                vec3 base=l+dz(w.rnd(.27f,.437f)*side)-up(h*w.rnd(.38f,.58f));
                boulder(w,base,{w.rnd(.511f,.693f),h*.737f,.587f},side+.861f*i);
                if(i%4==0)
                    w.oval(l+dz(.417f*side)+up(h*.386f),{.369f,.498f,.354f},moss,Grass,i,Tuft);
            }
        }
    }
    for(float side:{-1.f,1.f}){
        boulder(w,{-34.66f,8.16f,stream+side*.853f},{.88f,1.806f,.479f},side);
        for(int j=0;j<5;j++){
            float t=j+1.4f*side;
            vec3 p{-34.833f+.42f*cosf(t),8.27f+.984f*sinf(t),stream+side*(1.063f+.142f*j)};
            boulder(w,p,{.791f,1.106f,.566f},t);
            w.oval(p+up(.741f),{.508f,.412f,.478f},moss,Leaves,t,Sprigs);
            w.oval(p+up(.718f),{.412f,.542f,.505f},reed,Grass,t,Tuft);
        }
        boulder(w,{-26.51f,4.917f,stream+side*.461f},{.35f,.774f,.654f},side*.72f);
    }
    boulder(w,{-35.217f,8.722f,stream},{.869f,1.471f,.722f},1.07f);
    // Each glint leaves the plunge pool along a short parabola. Store
    // launch speed, negative lifetime and lateral velocity in the hook
    // (positive hook.y is reserved for hanging lanterns).
    for(int lip:{7,15})for(int i=0;i<47;i++){
        float a=i*2.39996f;
        float scale=lip==7?1.f:.741f;
        vec3 p=point(profile[lip])+vec3(.052f+.085f*sinf(a),-.019f,.354f*cosf(a));
        float span=(.247f+.099f*sinf(11.72f*a))*scale;
        vec3 arc{.71f+.37f*sinf(.62f*a),-span,.477f*cosf(a+.38f)};
        float size=(.009f+.0051f*cosf(4.36f*a))*scale;
        vec3 axis=radial(a)*size;
        vec2 uv{a,3};
        vec4 color{1,0,0,float(Spring)};
        auto dot=[&](vec3 d){return Vertex{p+d,up(1),uv,color,arc};};
        w.block(p).mesh.tri(dot(-axis),dot(up(size*2.12f)),dot(axis));
    }
    // Creeping ferns drape over the lip and soften the sharp silhouettes.
    for(int j=0;j<12;j++){
        vec3 p{-34.677f,9.978f,stream};
        float s=j<6?-1.f:1.f,t=.174f*(j%6);
        p+=vec3(.201f*sinf(5.3f*j),.348f*cosf(5.2f*j),s*(.64f+t));
        for(float tilt:{-.49f,.11f,.77f}){
            vec3 a=radial(tilt)*.056f,d=radial(tilt+PI*.5f)*.161f;
            vec3 b=p+a*6.f+up(.083f),c=b+a*3.37f-up(.393f+.237f*t);
            w.panel(p-d,p+d,b+d,b-d,reed*.783f,Foliage,{1,.446f});
            w.panel(b-d,b+d,c+d,c-d,reed*.816f,Foliage,{1,.554f},{0,.446f});
        }
    }
    // Roots in the damp cracks, at three different heights. Arc the
    // centre-line of each frond so its leaflets hang past the rock face.
    for(float sign:{-1.f,1.f})for(int i=0;i<6;i++){
        float a=i*2.399f+sign*.45f;
        float height=7.32f+.417f*i;
        vec3 root{-33.36f-.16f*i,height,stream+sign*(1.09f+.347f*cosf(a))};
        // Seat on the actual exposed facet, including the rocks that
        // overlap the first course. The small front cutout can be a gap.
        float best=-36.f;
        for(float side:{-1.f,1.f}){
            const auto& m=w.block({-34,0,stream+2*side}).mesh;
            for(size_t k=0;k+2<m.idx.size();k+=3){
                auto& va=m.v[m.idx[k]];
                if(int(va.tint.w)!=Crag)continue;
                vec3 ab=m.v[m.idx[k+1]].p-va.p,ac=m.v[m.idx[k+2]].p-va.p,delta=root-va.p;
                float det=ab.y*ac.z-ab.z*ac.y;
                if(std::abs(det)<.00001f)continue;
                float u=(delta.y*ac.z-delta.z*ac.y)/det,v=(delta.z*ab.y-delta.y*ab.z)/det;
                if(u>=0&&v>=0&&u+v<=1.f)best=std::max(best,va.p.x+u*ab.x+v*ac.x);
            }
        }
        if(best< -34.78f||best> -33.1f)continue;
        root.x=best-.024f;
        for(int j=0;j<5;j++){
            float angle=.77f*sinf(a+j*2.39f)+sign*.23f;
            float size=.82f+.21f*cosf(2*a+4*j);
            vec3 out=radial(angle)*size,side=radial(angle+PI*.5f)*(.079f*size);
            auto node=[&](float u){
                return root+out*(.464f*u)+up(u*size*(.813f-1.13f*u));
            };
            for(int k=0;k<3;k++){
                float u=k/3.f,v=(k+1)/3.f;
                vec3 b=node(u),c=node(v);
                w.panel(b-side,b+side,c+side,c-side,reed*(.709f+.159f*cosf(a+j)),Foliage,
                        {1,v-u},{0,u});
            }
        }
    }
    boulder(w,{-35.958f,8.372f,stream+1.025f},{1.071f,2.241f,1.061f},.74f);
}

// Hand-pruned camellia hedges have a dark woody skirt and an arched
// canopy. Follow the local contour, then break the silhouette with paired
// leaf tips instead of drawing identical round bushes at every station.
void hedge(World& w,float x,float start,float end,float phase){
    int n=int(ceilf((end-start)/.486f));
    std::array<vec3,7> prior{};
    vec3 previous{};
    for(int i=0;i<=n;i++){
        float z=glm::mix(start,end,i/float(n));
        float sx=x+.157f*sinf(phase+.746f*z);
        float height=slope(sx,z);
        vec3 p{-sx,height,z};
        std::array<vec3,7> rim{};
        float taper=(i==0||i==n)?.489f:1.f;
        for(int k=0;k<=6;k++){
            float angle=k*PI/6.f;
            float r=(.493f+.036f*cosf(phase+3.27f*i+k))*taper;
            rim[k]=p+dx(cosf(angle)*r)+up(.018f+sinf(angle)*(r+.131f)+w.rnd(-.043f,.041f));
        }
        if(i){
            vec3 a=previous+dx(.415f),b=p+dx(.415f);
            // Join the high planting bed to the back of the tea path
            // rail wherever less than a boot's width separates the two.
            // Draw the same closure that supports a stride across it.
            if(x<29.2f){
                for(auto* front:{&a,&b}){
                    constexpr float rail=inside-.061f;
                    if(std::abs(front->x-rail)<.127f)front->x=rail;
                }
            }
            float wall=x>32.f?.31f:1.26f;
            w.panel(a-up(wall),a+up(.072f),b+up(.072f),b-up(wall),slate*.76f,Crag);
            w.panel(a+up(.071f),a-dx(.94f),b-dx(.94f),b+up(.071f),rgb(0x644b38),Rock);
            // Near the tapered ends of a hedge the stone bed projects
            // past the leaves. It supports a boot along the entire row.
            land::quad(w,a+up(.071f),a-dx(.94f),b-dx(.94f),b+up(.071f));
            for(int k=0;k<6;k++){
                vec3 c=rgb(0x44662f)*w.rnd(.711f,1.043f);
                w.panel(prior[k],prior[k+1],rim[k+1],rim[k],c,Grass);
                land::quad(w,prior[k],prior[k+1],rim[k+1],rim[k]);
            }
            for(int j=0;j<3;j++){
                int k=j+1;
                vec3 anchor=glm::mix(prior[k],rim[k],w.rnd(.107f,.891f));
                for(float side:{-1.f,1.f}){
                    float angle=phase+i*1.681f+side*1.337f+j;
                    vec3 u=radial(angle)*.156f+up(w.rnd(.071f,.173f));
                    vec3 v=radial(angle+PI*.5f)*.041f;
                    w.panel(anchor,anchor+u*.57f+v,anchor+u,anchor+u*.441f-v,
                            reed*w.rnd(.494f,1.057f),Grass);
                }
            }
            if(i==1||i==n){
                auto& points=i==1?prior:rim;
                for(int k=1;k<6;k++)w.panel(points[k],points[k+1],points[0],points[k],moss*.796f,Grass);
            }
            if((i+int(x))%3==1||x<29.20f){
                vec3 p=glm::mix(prior[2],rim[3],w.rnd(.264f,.764f));
                w.oval(p-up(.049f),{.443f,.33f,.547f},moss*.841f,Grass,phase+i,Sprigs);
            }
            // Dark lower leaves and small new shoots on the sunny face.
            for(int k:{1,2,4}){
                float a=phase+i*2.399f+1.963f*k;
                vec3 tuft=glm::mix(prior[k],rim[k],.49f+.17f*sinf(a));
                vec3 shoot=up(.149f+.044f*cosf(a))+dx(k<3?.109f:-.092f);
                for(int leaf=0;leaf<12;leaf++){
                    float angle=a+2.4f*leaf;
                    float u=leaf/12.f;
                    vec3 root=tuft+shoot*(u-.19f);
                    vec3 tip=radial(angle)*(.141f+.037f*sinf(3*a+leaf))+up(.086f*u+.061f*sinf(angle+a));
                    vec3 side=radial(angle+PI*.5f)*(.044f-.014f*u);
                    vec3 mid=root+tip*.47f+up(.021f);
                    w.panel(root,mid+side,root+tip,mid-side,moss*(.621f+.467f*u+.077f*sinf(angle)),Grass);
                }
            }
        }
        prior=rim;
        previous=p;
    }
}

void teaGardens(World& w){
    for(int k=0;k<3;k++){
        float x=29.29f+1.437f*k;
        hedge(w,x,-27.84f+.341f*k,-22.17f-.628f*k,k);
        hedge(w,x,1.619f+.882f*k,6.946f+.364f*k,k+2.1f);
    }
    for(int k=0;k<2;k++){
        float x=33.579f+1.533f*k;
        hedge(w,x,-15.79f+.119f*k,summitZ-1.79f-.16f*k,3.4f+k);
        hedge(w,x,summitZ+1.82f+.09f*k,.768f+.26f*k,.87f-k);
    }
    hedge(w,29.127f,-15.774f,-11.973f,2.01f);
    for(int i=0;i<7;i++){
        float z=-15.96f+.532f*i;
        vec3 p{-29.548f,slope(29.548f,z),z};
        boulder(w,p,{.413f,.619f,.465f},i);
        if(i%2!=0)w.oval(p+up(.421f),{.299f,.357f,.371f},reed,Grass,i,Tuft);
    }
}

void build(World& w){
    bank(w);
    cascade(w);
    teaGardens(w);
    for(auto a:{north,south})ascent(w,a);
    teaWalk(w);
    dryingRack(w);
    pavilion(w);
}
} // namespace west
