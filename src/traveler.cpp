#include "traveler.hpp"
#include "canoe.hpp"
#include "traversal.hpp"
#include "waterway.hpp"
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace zh {
namespace {
using M3=glm::mat3;
constexpr float tau=2*PI;
constexpr float hipY=.956f,kneeY=.510f,ankleY=.078f;
constexpr float shoulderY=1.385f,elbowY=1.087f,wristY=.834f;
constexpr float hipX=.091f,armX=.169f;
constexpr vec3 hip{0,hipY,0},chest{0,1.089f,0},neck{0,1.467f,-.012f};
constexpr unsigned blue=0x165368,teal=0x207775,aqua=0x49a398,silk=0x97c8b8,
                   dark=0x182c41,indigo=0x283e59,ink=0x1c2437,
                   ivory=0xf5e7c3,cream=0xe4c593,gold=0xefbc66,
                   coral=0xdb5134,ruby=0x992d29,rose=0xf28755,
                   jade=0x58cba8,leather=0x965333,oak=0x603224,
                   skin=0xf0b692,blush=0xd88b74,ear=0xe99b7c,
                   ebony=0x32221d,hair=0x442923,lock=0x5c3a2a;
// River patrol gear. The same blue steel, horn inlay and vegetable-tanned
// leather are repeated at the neck, on the wrists, and down to the heel.
constexpr unsigned patina=0x457678,steel=0x52717b,blued=0x344d5b,scute=0x2e585f,
                   nickel=0xacbab3,brass=0xca934c,paleGold=0xe9c17d,
                   walnut=0x71422d,saddle=0xb36b3c,honey=0xd28d52,vachetta=0xcc914f,
                   rawhide=0xe0b178,lining=0xd9c08d,wool=0xe9d8b8,bone=0xf2d8a5,
                   garnet=0x813426,vermilion=0xb8472e,flame=0xda6435;
float ease(float a,float b,float x){
    float t=glm::clamp((x-a)/(b-a),0.f,1.f);
    return t*t*(3-2*t);
}
float frac(float t){return t-floorf(t);}
vec3 unit(vec3 x,vec3 fallback={0,1,0}){
    float d=glm::dot(x,x);
    return d>1.e-16f?x/std::sqrt(d):fallback;
}
M3 X(float a){return M3(glm::rotate(mat4(1),a,dx(1)));}
M3 Y(float a){return M3(turn(a));}
M3 Z(float a){return M3(glm::rotate(mat4(1),a,dz(1)));}
vec3 horizontal(vec3 x){x.y=0;return x;}
// Author the rig in its original bind units. Express *all* nearby terrain
// in that space as well, before solving contact. Scaling a finished pose
// about the pelvis would lift the supporting foot off a stair.
vec2 groundPoint(vec3 p){return travelerScale*vec2(p.x,p.z);}
float surfaceAt(vec3 p){return ground(groundPoint(p))/travelerScale;}

// Author in one bind space: a straight human facing -Z. Vertices stay in the
// same VBO slots throughout every animation. Adjacent joints share the seam.
enum Joint : unsigned char {
    Pelvis,Chest,Head,ThighL,ThighR,ShinL,ShinR,SoleL,SoleR,
    ArmL,ArmR,ForeL,ForeR,HandL,HandR,Purse,
    SashL,SashR,HairTie,Drop,CoatL,CoatR,HemL,HemR,JointCount,
    Trunk,Collar,LegL,LegR,SleeveL,SleeveR
};
static_assert(JointCount==std::tuple_size_v<decltype(Traveler::Palette::joints)>);
float blinkAt(float time){
    float phase=fmodf(time,11.9f);
    for(float at:{2.85f,6.41f,10.7f}){
        float t=phase-at;
        if(t>0&&t<.196f)return ease(0,.061f,t)*ease(.196f,.084f,t);
    }
    return 0;
}
struct Weight {
    Joint first,second;
    float mix;
};
Weight weights(Joint j,vec3 p){
    auto pair=[](Joint a,Joint b,float t){return Weight{a,b,t};};
    if(j==Trunk)return pair(Pelvis,Chest,ease(.986f,1.232f,p.y));
    if(j==Collar)return pair(Chest,Head,ease(1.431f,1.526f,p.y));
    if(j==LegL||j==LegR){
        bool r=j==LegR;
        Joint thigh=r?ThighR:ThighL,shin=r?ShinR:ShinL;
        if(p.y>.719f)return pair(Pelvis,thigh,ease(.968f,.797f,p.y));
        if(p.y>.230f)return pair(thigh,shin,ease(kneeY+.088f,kneeY-.09f,p.y));
        return pair(shin,r?SoleR:SoleL,ease(.17f,.06f,p.y));
    }
    if(j==SleeveL||j==SleeveR){
        bool r=j==SleeveR;
        Joint arm=r?ArmR:ArmL,fore=r?ForeR:ForeL;
        if(p.y>1.245f){
            float w=ease(.101f,.218f,std::abs(p.x))*.87f+ease(1.420f,1.290f,p.y)*.2f;
            return pair(Chest,arm,glm::mix(1.f,std::min(1.f,w),ease(1.251f,1.370f,p.y)));
        }
        if(p.y>.973f)return pair(arm,fore,ease(elbowY+.065f,elbowY-.078f,p.y));
        return pair(fore,r?HandR:HandL,ease(.89f,.81f,p.y));
    }
    if(j==SashL||j==SashR){
        float mid=j==SashL?.817f:.852f;
        if(p.y>mid)return pair(Pelvis,j,ease(.994f,mid,p.y));
        return pair(j,j==SashL?HemL:HemR,ease(mid,mid-.105f,p.y));
    }
    if(j==HairTie)return pair(Head,HairTie,ease(1.709f,1.503f,p.y));
    if(j==CoatL||j==CoatR)return pair(Pelvis,j,ease(.968f,.797f,p.y));
    return pair(j,j,0);
}
struct Transform {
    M3 r{1};
    vec3 d{};
    void bind(vec3 origin,vec3 destination,M3 rotation){
        r=rotation;d=destination-r*origin;
    }
    vec3 operator()(vec3 p)const{return r*p+d;}
};
struct Bound {
    vec3 p,n;
    Weight w;
};
struct Row {
    float y,w,d,z=0,x=0;
    vec3 at(float a,float factor=1)const{
        return {x+w*sinf(a)*factor,y,z-d*cosf(a)*factor};
    }
};
// Cubic tangents account for the very different sampling intervals of the
// jaw, shoulders and waist. This avoids a highlight break at each section.
template<size_t N>
Row profile(const std::array<Row,N>& rows,float y){
    int i=1;
    while(i<int(N)-1&&rows[i].y<y)i++;
    const auto &l=rows[i-1],&h=rows[i];
    float t=glm::clamp((y-l.y)/(h.y-l.y),0.f,1.f);
    auto shape=[](Row r){return vec4(r.w,r.d,r.z,r.x);};
    auto slope=[&](Row a,Row b){return (shape(b)-shape(a))/(b.y-a.y);};
    vec4 m0=slope(rows[std::max(0,i-2)],h);
    vec4 m1=slope(l,rows[std::min(int(N)-1,i+1)]);
    vec4 s=glm::mix(shape(l),shape(h),t*t*(3-2*t))+
           (h.y-l.y)*t*(1-t)*((1-t)*m0-t*m1);
    return {y,s.x,s.y,s.z,s.w};
}
struct Node {vec3 p; float r;};
using Warp=std::function<vec3(vec3,float,float)>;
struct Model {
    Mesh mesh;
    std::vector<uint32_t> proxy;
    int firstPersonCount=0;
    std::vector<Bound> bind;
    struct Lid {uint32_t vertex; vec3 delta;};
    std::vector<Lid> blink;
    struct Finger {uint32_t vertex; Joint hand; vec3 curled,normal;};
    std::vector<Finger> grip;
    // A parametric cloth patch or closed ring surface. Central differences
    // include the sculpted folds and continue across cylindrical seams.
    template<class F>
    void patch(Joint joint,Surface mat,unsigned tint,int nx,int ny,bool wrap,
               bool reverse,F sample){
        uint32_t at=uint32_t(mesh.v.size());
        auto index=[&](int x,int y){return at+uint32_t(y*(nx+1)+x);};
        auto pos=[&](int x,int y){return mesh.v[index(x,y)].p;};
        vec2 extent{};
        for(int y=0;y<=ny;y++)for(int x=0;x<=nx;x++){
            float u=float(x)/nx,v=float(y)/ny;
            vec3 p=sample(u,v,x,y);
            if(x>0)extent.x+=glm::distance(p,pos(x-1,y));
            if(y>0)extent.y+=glm::distance(p,pos(x,y-1));
            mesh.v.push_back({p,{},vec2(u,v),vec4(rgb(tint),float(mat)),{}});
        }
        // Material coordinates follow the seams in bind-space metres.
        // Quantize a closed cloth ring to whole 60 mm woven repeats.
        extent=glm::max(extent/vec2(ny+1,nx+1),vec2(.001f));
        if(wrap&&mat==ActorCloth&&extent.x>.09f)extent.x=.06f*roundf(extent.x/.06f);
        for(int y=0;y<=ny;y++)for(int x=0;x<=nx;x++){
            int east=x==nx?(wrap?1:x):x+1,west=x==0?(wrap?nx-1:0):x-1;
            auto& v=mesh.v[index(x,y)];
            v.uv*=extent;
            vec3 du=pos(east,y)-pos(west,y);
            vec3 dv=pos(x,std::min(ny,y+1))-pos(x,std::max(0,y-1));
            v.n=unit(glm::cross(dv,du))*(reverse?-1.f:1.f);
            bind.push_back({v.p,v.n,weights(joint,v.p)});
            if(x<nx&&y<ny){
                auto a=index(x,y),b=index(x+1,y),c=index(x,y+1),d=index(x+1,y+1);
                if(reverse)std::swap(b,c);
                mesh.idx.insert(mesh.idx.end(),{a,c,b,b,c,d});
            }
        }
        // Use an index-only proxy for the small reflection and shadow maps.
        // Sample the same parametric patch, including both ends and the same
        // skinned vertices at seams. Keep the exact support ring under each boot.
        bool support=joint==SoleL||joint==SoleR;
        bool fine=std::min(extent.x,extent.y)<.011f||std::max(extent.x,extent.y)<.034f;
        if(fine&&!support)return;
        int sx=nx>30?3:nx>=9?2:1,sy=ny>28?3:ny>=6?2:1;
        if(support){sx=1;sy=1;}
        int w=(nx+sx-1)/sx,h=(ny+sy-1)/sy;
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            int l=i*nx/w,r=(i+1)*nx/w,b=j*ny/h,t=(j+1)*ny/h;
            uint32_t a=index(l,b),c=index(l,t),d=index(r,t),e=index(r,b);
            if(reverse)std::swap(c,e);
            proxy.insert(proxy.end(),{a,c,e,e,c,d});
        }
    }
    void oval(Joint joint,Surface mat,unsigned tint,vec3 center,vec3 radii,int nx=10,int ny=6,
              M3 axes=M3(1)){
        patch(joint,mat,tint,nx,ny,true,false,[=](float u,float v,int,int){
            float a=u*tau,b=PI*(v-.5f),r=std::max(.002f,cosf(b));
            return center+axes*(radii*vec3(sinf(a)*r,sinf(b),-cosf(a)*r));
        });
    }
    void loft(Joint joint,Surface mat,unsigned tint,std::initializer_list<Row> rows,
              int n=22,Warp sculpt={}){
        patch(joint,mat,tint,n,int(rows.size()-1),true,false,[&](float u,float v,int,int y){
            float a=u*tau;
            vec3 p=rows.begin()[y].at(a);
            return sculpt?sculpt(p,a,v):p;
        });
    }
    // Tapered Catmull-Rom curves swept with a rotation-minimizing frame.
    // The same path primitive makes seams, fingers, hair locks and tassels.
    void sweep(Joint joint,Surface mat,unsigned tint,const std::vector<Node>& path,
               int n=6,int subdivisions=2,float flat=1,vec3 side={1,0,0}){
        int len=int(path.size())-1,count=len*subdivisions;
        std::vector<Node> spine(count+1);
        for(int j=0;j<=count;j++){
            float v=float(j)/subdivisions;
            int k=std::min(int(v),len-1);
            float t=v-k;
            const auto &a=path[std::max(0,k-1)],&b=path[k],&c=path[k+1],&d=path[std::min(k+2,len)];
            vec3 p=b.p+.5f*t*((c.p-a.p)+t*(2.f*a.p-5.f*b.p+4.f*c.p-d.p+
                                                t*(3.f*(b.p-c.p)+d.p-a.p)));
            spine[j]={p,std::max(.00012f,glm::mix(b.r,c.r,t))};
        }
        std::vector<vec3> across(count+1),depth(count+1);
        for(int j=0;j<=count;j++){
            vec3 t=unit(spine[std::min(j+1,count)].p-spine[std::max(0,j-1)].p);
            side-=t*glm::dot(side,t);
            side=unit(side,unit(glm::cross(t,std::abs(t.y)<.9f?up(1):dz(1)),dx(1)));
            across[j]=side;
            depth[j]=glm::cross(side,t)*flat;
        }
        bool strand=mat==ActorHair&&std::any_of(path.begin(),path.end(),
                                               [](Node k){return k.r>.009f;});
        if(strand)n=std::max(n,12);
        size_t first=mesh.v.size();
        patch(joint,mat,tint,n,count,true,false,[&](float u,float v,int,int y){
            float r=spine[y].r;
            if(strand)r*=1+.044f*sinf(5*tau*u+1.56f*v);
            return spine[y].p+r*(across[y]*sinf(tau*u)-depth[y]*cosf(tau*u));
        });
        if(strand)for(size_t i=first;i<mesh.v.size();i++){
            auto& v=mesh.v[i];
            float u=float((i-first)%(n+1))/n,t=float((i-first)/(n+1))/count;
            float strandTint=1.f+.123f*sinf(5*tau*u+1.56f*t)+.067f*sinf(3*tau*u);
            v.tint=vec4(rgb(tint)*strandTint,float(mat));
        }
    }
    void cord(Joint joint,Surface mat,unsigned tint,float r,const std::vector<vec3>& points,
              int n=5,int subdivisions=1){
        std::vector<Node> path;
        for(auto& p:points)path.push_back({p,r});
        sweep(joint,mat,tint,path,n,subdivisions);
    }
    void dress();
    void legs(float sign);
    using Relief=std::function<vec3(float,float,float)>;
    void plate(Joint j,Surface mat,unsigned enamel,Surface edge,unsigned rim,
               int nx,int ny,const Relief& point);
    void boots(float side);
    void greaves(float side);
    void armour(float side);
    void mantle();
    void cuirass();
    void fieldKit();
    void arms(float sign);
    void face();
    void headdress();
    void bag();
    void bakeOcclusion();
    void make(){
        mesh.v.reserve(88000);mesh.idx.reserve(400000);bind.reserve(88000);
        dress();
        for(float s:{-1.f,1.f}){legs(s);arms(s);}
        cuirass();
        bag();
        mantle();
        fieldKit();
        // The eye view needs clothes, hands, boots and the shoulder strap.
        // Shadows and water always see the complete figure, including hair.
        // Negative hook heights never participate in the wind animation.
        // Carry the collar weight in bind space so a low step or a crouch
        // cannot move the cut edge of the neck into the first-person lens.
        for(auto& v:mesh.v)v.hook.y=-ease(1.055f,1.355f,v.p.y);
        firstPersonCount=int(mesh.idx.size());
        face();
        headdress();
    }
    void pose(const std::array<Transform,JointCount>& joints,float time=0,float curl=0){
        for(size_t i=0;i<bind.size();i++){
            const Bound& b=bind[i];
            auto& v=mesh.v[i];
            const Transform& a=joints[b.w.first];
            const Transform& c=joints[b.w.second];
            if(b.w.mix<=0){v.p=a(b.p);v.n=a.r*b.n;}
            else if(b.w.mix>=1){v.p=c(b.p);v.n=c.r*b.n;}
            else{
                v.p=glm::mix(a(b.p),c(b.p),b.w.mix);
                v.n=unit(glm::mix(a.r*b.n,c.r*b.n,b.w.mix),a.r*b.n);
            }
            v.p*=travelerScale;
        }
        float amount=blinkAt(time);
        if(amount>0)for(const auto& m:blink)
            mesh.v[m.vertex].p+=joints[Head].r*(m.delta*(amount*travelerScale));
        if(curl>0)for(const auto& finger:grip){
            auto& v=mesh.v[finger.vertex];
            const auto& pose=joints[finger.hand];
            v.p=glm::mix(v.p,pose(finger.curled)*travelerScale,curl);
            v.n=unit(glm::mix(v.n,pose.r*finger.normal,curl),v.n);
        }
    }
};

// Local contact shading, evaluated once in the resting pose. Represent each
// triangle by a small disk with the same area. Only disks within a few cm
// matter for a seam or a lock of hair, so use a local grid instead of testing
// all triangle/vertex pairs. Larger moving shadows come from the scene.
void Model::bakeOcclusion(){
    struct Disk {vec3 p,n;float area;};
    constexpr float radius=.046f*travelerScale;
    vec3 lo=mesh.v.front().p,hi=lo;
    for(const auto& v:mesh.v){lo=glm::min(lo,v.p);hi=glm::max(hi,v.p);}
    glm::ivec3 size=glm::ivec3((hi-lo)/radius)+3;
    int stride=size.x*size.y;
    std::vector<std::vector<Disk>> grid(size.z*stride);
    auto cell=[=](vec3 p){
        auto q=glm::ivec3((p-lo)/radius)+1;
        return q.x+q.y*size.x+q.z*stride;
    };
    for(size_t i=0;i<mesh.idx.size();i+=3){
        vec3 a=mesh.v[mesh.idx[i]].p,b=mesh.v[mesh.idx[i+1]].p,c=mesh.v[mesh.idx[i+2]].p;
        vec3 cross=glm::cross(b-a,c-a);
        float scale=glm::length(cross);
        if(scale<.000002f*sq(travelerScale))continue;
        vec3 center=(a+b+c)/3.f;
        grid[cell(center)].push_back({center,cross/scale,scale/tau});
    }
    for(auto& vertex:mesh.v){
        vec3 p=vertex.p,n=vertex.n;
        float occlusion=0;
        int base=cell(p);
        for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
            for(const Disk& sample:grid[base+x+size.x*y+stride*z]){
                vec3 d=sample.p-p;
                float r2=glm::dot(d,d),h=glm::dot(d,n)-.00065f*travelerScale;
                if(r2>=radius*radius||h<=0)continue;
                float cover=sample.area/(r2+sample.area);
                float cosine=h*std::abs(glm::dot(sample.n,d))/(r2+.000003f*sq(travelerScale));
                occlusion+=cover*cosine*sq(1-r2/(radius*radius));
            }
        }
        int material=int(vertex.tint.a);
        float amount=1-1/(1+1.87f*occlusion);
        vec3 strength=material==ActorSkin?vec3(.165f,.236f,.265f):
                      material==Gold?vec3(.174f):material==ActorBoot?vec3(.203f):vec3(.318f);
        vertex.tint*=vec4(vec3(1)-amount*strength,1.f);
    }
}

// The same profile places the lapels, embroidery, seams and shoulder strap
// slightly above the folded outer surface. Bias is measured in metres.
constexpr std::array<Row,15> tunic{{
    {.933f,.166f,.114f,.002f},{.980f,.151f,.111f,.002f},{1.027f,.138f,.098f},
    {1.058f,.138f,.097f},{1.081f,.148f,.105f},{1.099f,.143f,.099f},
    {1.133f,.151f,.101f},{1.179f,.156f,.108f,-.004f},
    {1.230f,.161f,.119f,-.011f},{1.276f,.167f,.126f,-.020f},
    {1.313f,.167f,.122f,-.018f},{1.355f,.173f,.108f,-.009f},
    {1.392f,.168f,.090f,-.003f},{1.414f,.142f,.076f,-.002f},
    {1.438f,.065f,.063f,-.008f}
}};
vec3 jacket(float a,float y,float bias=0,float slack=1){
    // Gather the silk at the waist. Diagonal tension wrinkles sit on top
    // of the longer creases pulled taut between sash and shoulders.
    float gathering=ease(1.317f,1.132f,y)*ease(1.025f,1.082f,y);
    float t=y-.026f*sinf(a*2+.48f)-.011f*sinf(a*4+1.28f);
    float wave=.0038f*sinf(10*a+17*y+.44f*sinf(23*y))+.0016f*cosf(15*a-12*y);
    float ridge=.0057f*expf(-sq((t-1.096f)/.018f))-.0043f*expf(-sq((t-1.126f)/.014f));
    float pull=.0048f*sinf(56*y-6*a)*ease(1.255f,1.071f,y)*std::abs(sinf(a));
    float fold=gathering*(wave+ridge+pull)*slack;
    return profile(tunic,y).at(a)+(bias+fold)*vec3(sinf(a),0,-cosf(a));
}
void Model::dress(){
    // Fine silk underlayer, short standing collar and an asymmetrical wrap.
    loft(Collar,ActorSkin,skin,{{1.37f,.077f,.070f},{1.44f,.051f,.057f,-.003f},
        {1.482f,.045f,.051f,-.006f},{1.569f,.060f,.062f,-.013f}},18);
    patch(Trunk,ActorCloth,teal,56,32,true,false,
        [](float u,float v,int,int){return jacket(u*tau,glm::mix(.933f,1.438f,v));});
    // An inner linen collar under the red neck wrap.
    loft(Chest,ActorCloth,0x873420,{{1.376f,.101f,.088f,-.002f},
        {1.426f,.083f,.070f,-.005f},{1.455f,.066f,.064f,-.006f},
        {1.454f,.051f,.052f,-.008f}},24);
    // Shoulder cape and scalloped edge, cut away around the front.
    auto yoke=[](float u,float v,float offset){
        float a=.60f+u*(tau-1.20f);
        float y=1.33f-.112f*powf(std::max(0.f,-cosf(a)),2.8f)+.01f*cosf(a*8);
        y+=.085f*ease(.43f,.84f,cosf(a));
        return jacket(a,glm::mix(y,1.429f,v),.005f+offset);
    };
    patch(Chest,ActorCloth,blue,42,10,false,false,[&](float u,float v,int,int){return yoke(u,v,0);});
    for(float v:{0.f,.077f}){
        std::vector<Node> edge;
        for(int i=0;i<=42;i++){
            float t=i/42.f;
            float r=(v>0?.0024f:.0048f)*(.18f+.82f*ease(0,.15f,std::min(t,1-t)));
            edge.push_back({yoke(t,v,.0015f),r});
        }
        sweep(Chest,ActorCloth,v>0?gold:aqua,edge,5,1);
    }
    // A fan of embroidered ginkgo leaves above the back seam.
    for(int i=-2;i<=2;i++){
        float a=i*.485f;
        vec3 p=jacket(PI,1.27f,.012f);
        auto stitch=[&](float t,float h){
            float x=.103f*t*sinf(a)+h*cosf(a),y=p.y+.103f*t*cosf(a)-h*sinf(a);
            return jacket(PI-asinf(x/.18f),y,.010f+.0007f*std::abs(float(i)));
        };
        patch(Chest,ActorCloth,i==0?ivory:i%2?silk:aqua,4,8,false,true,
            [&](float u,float v,int,int){
                return stitch(v,.0175f*(u*2-1)*sinf(v*PI)*(.4f+v));
            });
        std::vector<vec3> spine;
        for(int j=0;j<=6;j++)spine.push_back(stitch(j/7.f,0)+dz(.002f));
        cord(Chest,ActorCloth,gold,.0015f,spine,4);
    }
    // Trousers meet underneath the split jacket. This short gusset stays
    // with the pelvis as the two legs swing apart in a long stride.
    loft(Pelvis,ActorCloth,indigo,{{.803f,.006f,.018f},{.811f,.031f,.040f},
        {.832f,.076f,.059f},{.870f,.119f,.071f},{.944f,.124f,.079f}},18);
    // Soft overlapping belt, piped seams and a knotted red cord.
    loft(Pelvis,ActorCloth,indigo,{{.951f,.181f,.130f},
        {.975f,.168f,.122f},{1.02f,.152f,.110f},{1.057f,.151f,.112f}},36);
    auto belt=[](vec3 p,float a,float v){
        p.y+=.011f*sinf(a+.22f)-.006f*sinf(3*a+2*v);
        p+=vec3(sinf(a),0,-cosf(a))*(.003f*sinf(3*a+v*7)*sinf(v*PI));
        return p;
    };
    loft(Pelvis,ActorCloth,coral,{{.968f,.183f,.135f},
        {.989f,.170f,.128f},{1.014f,.162f,.120f},{1.038f,.157f,.117f}},36,belt);
    loft(Pelvis,ActorCloth,ruby,{{.977f,.182f,.136f},
        {.991f,.174f,.132f},{.994f,.171f,.131f}},36,belt);
    for(float y:{.968f,1.035f}){
        std::vector<vec3> edge;
        for(int i=0;i<=36;i++){
            float a=tau*i/36.f;
            edge.push_back(belt(Row{y,y<1?.184f:.159f,y<1?.136f:.119f}.at(a),a,y<1?0:1));
        }
        cord(Pelvis,ActorCloth,gold,.0028f,edge);
    }
    for(float s:{-1.f,1.f}){
        Joint joint=s<0?CoatL:CoatR;
        // The knee-length sides follow their respective thighs. Vertical
        // fluting and a slit down both faces let the legs pass each other.
        auto panel=[s](float u,float v,float bias){
            float a=-.59f+(PI+1.18f)*u;
            float hem=.712f+.087f*cosf(PI*u)-.026f*sinf(PI*u);
            float y=glm::mix(hem,.962f,v);
            float pleat=(1-v)*(.0067f*sinf(10*a+.55f*v)+.0025f*cosf(19*a));
            float flare=.099f+.006f*(1-v)+pleat+bias;
            vec3 p={s*(.087f+flare*sinf(a)),y,-(.141f+pleat+bias)*cosf(a)};
            vec3 top=Row{y,.176f+bias,.122f+bias,.003f}.at(s*PI*u);
            return glm::mix(p,top,ease(.808f,.962f,y));
        };
        patch(joint,ActorCloth,teal,40,11,false,s<0,[&](float u,float v,int,int){return panel(u,v,0);});
        patch(joint,ActorCloth,blue,40,3,false,s<0,[&](float u,float v,int,int){return panel(u,v*.174f,.002f);});
        for(float v:{.02f,.143f}){
            std::vector<vec3> edge;
            for(int i=0;i<=40;i++)edge.push_back(panel(i/40.f,v,.004f));
            cord(joint,ActorCloth,v<.1f?gold:silk,.0029f,edge,4);
        }
        for(float u:{0.f,1.f}){
            std::vector<vec3> edge;
            for(int i=0;i<=8;i++)edge.push_back(panel(u,i/8.f,.002f));
            cord(joint,ActorCloth,aqua,.0045f,edge,5);
        }
        // Each tasset is part of the matching coat joint. The two overlapping
        // scales clear the knee on a high step and leave the side of the hip free.
        for(int i=0;i<2;i++){
            auto tasset=[&](float u,float v,float d){
                float along=.30f+.405f*i+.366f*v+.086f*sq(u);
                float angle=.24f+u*(.141f-.021f*v);
                float raise=.006f+d+.006f*(1-v)+.006f*sq(1-std::abs(u));
                return panel(angle,along,raise);
            };
            plate(joint,i?ActorLeather:ActorPlate,i?saddle:blued,
                  i?ActorLeather:Gold,i?rawhide:brass,11,6,tasset);
            for(float side:{-1.f,1.f})
                oval(joint,Gold,paleGold,tasset(.7f*side,.245f,.004f),{.005f,.005f,.004f},7,4);
        }
        // Two separate sash ends trail behind the left hip.
        Joint flap=s<0?SashL:SashR;
        auto ribbon=[s](float u,float t){
            return vec3(-.116f+s*(.012f+t*.042f)+.023f*u+.006f*sinf(8*t),
                .998f-(s<0?.369f:.276f)*t+t*.013f*u,
                .116f+.061f*ease(0,.35f,t)+.012f*sinf(8*t+s)+.006f*u*u
                     +.014f*t*u*sinf(5*t+1.61f*s));
        };
        patch(flap,ActorCloth,s<0?coral:ruby,4,12,false,false,
              [&](float u,float v,int,int){return ribbon(u*2-1,v);});
        for(float u:{-1.f,1.f}){
            std::vector<vec3> piping;
            for(int i=0;i<=12;i++)piping.push_back(ribbon(u,i/12.f));
            cord(flap,ActorCloth,gold,.0017f,piping,4);
        }
        cord(flap,ActorCloth,ivory,.0034f,{ribbon(-1,.91f),ribbon(0,.91f),ribbon(1,.91f)},5);
        vec3 knot(-.107f,.997f,.114f);
        sweep(Pelvis,ActorCloth,coral,{{knot,.011f},{knot+vec3(.043f*s,.04f,.016f),.016f},
              {knot+vec3(.062f*s,.025f,.012f),.019f},{knot+vec3(.037f*s,.004f,.008f),.012f},
              {knot,.014f}},7,3,.69f);
    }
    oval(Pelvis,ActorCloth,ruby,{-.107f,.998f,.127f},{.029f,.025f,.021f});
    oval(Pelvis,Gold,gold,{-.107f,.998f,.142f},{.013f,.014f,.009f});
}

// Curved armour panels and clothing attached to the shared articulated mesh.
#include "hunter_gear.inl"

void Model::legs(float s){
    Joint leg=s<0?LegL:LegR;
    auto legOffset=[=](vec3 p,float a,float v){
        float f=(.0026f*sinf(a*7+8*v)+.002f*sinf(a*12-v*9))*ease(.383f,.48f,p.y)*ease(.87f,.76f,p.y);
        p.x+=s*(hipX+.003f*sinf(4*v)-.026f*ease(.781f,.927f,p.y))+sinf(a)*f;
        p.z-=f*cosf(a);
        p.y+=.005f*sinf(3*a+v*10);
        return p;
    };
    loft(leg,ActorCloth,0x3a4850,{{.381f,.048f,.054f,.008f},{.425f,.059f,.066f,.008f},
        {.454f,.064f,.071f,.003f},{.478f,.066f,.072f,.001f},
        {.498f,.071f,.082f,-.006f},{.531f,.066f,.068f,-.005f},
        {.551f,.072f,.078f},{.572f,.068f,.073f,.005f},{.593f,.076f,.081f,.005f},
        {.632f,.076f,.082f,.008f},{.679f,.079f,.084f,.006f},
        {.739f,.086f,.093f},{.792f,.083f,.091f},{.839f,.078f,.083f},
        {.910f,.069f,.067f,.004f},{.952f,.066f,.063f,.004f}},22,legOffset);
    boots(s);
    greaves(s);
}

void Model::arms(float s){
    size_t start=mesh.v.size();
    Joint arm=s<0?SleeveL:SleeveR,hand=s<0?HandL:HandR;
    float x=s*armX;
    auto cloth=[=](vec3 p,float a,float v){
        float ripple=ease(1.372f,1.18f,p.y)*ease(.945f,.977f,p.y);
        float fold=(.0036f*sinf(a*6+3*v)+.0028f*cosf(a*9-v*5))*ripple;
        float tuck=p.y-.030f*cosf(a+.4f);
        fold+=.0056f*expf(-sq((tuck-1.116f)/.018f))-.0032f*expf(-sq((tuck-1.145f)/.014f));
        p.x+=x+sinf(a)*fold;
        p.y+=.0057f*sinf(a*3+11*v)*ripple;
        p.z-=fold*cosf(a);
        return p;
    };
    auto cuff=[=](vec3 p,float a,float){
        float pleat=.0015f*sinf(6*a)+.001f*sinf(9*a);
        return p+vec3(x+pleat*sinf(a),.002f*sinf(3*a),-pleat*cosf(a));
    };
    // Pleats bunch above the gathered elbow. A contrasting lining continues
    // underneath, tapering toward the narrow woven wrist cuff.
    const std::array<Row,15> sleeve{{
        {1.023f,.046f,.048f,.004f},{1.041f,.050f,.055f,.010f},
        {1.057f,.064f,.069f,.010f},{1.069f,.057f,.061f,.008f},{1.082f,.063f,.075f,.016f},
        {1.111f,.066f,.080f,.018f},{1.143f,.062f,.070f,.010f},
        {1.205f,.059f,.066f,.003f},{1.279f,.058f,.065f,-.002f},
        {1.335f,.062f,.074f},{1.370f,.059f,.070f},{1.389f,.052f,.063f,0,-.005f*s},
        {1.403f,.042f,.046f,0,-.015f*s},{1.412f,.027f,.032f,0,-.029f*s},
        {1.414f,.004f,.008f,0,-.05f*s}
    }};
    auto fabric=[&](float a,float y,float raised){
        vec3 p=cloth(profile(sleeve,y).at(a),a,(y-1.023f)/.391f);
        return p+raised*vec3(sinf(a),0,-cosf(a));
    };
    patch(arm,ActorCloth,0x255960,22,22,true,false,[&](float u,float v,int,int){
        return fabric(u*tau,1.023f+.391f*v,0);
    });
    // A bound seam, pleated linen and stitched leather sleeve bands.
    for(int band=0;band<2;band++){
        auto bind=[&](float a,float t,float b){
            float y=1.117f+band*.053f+.031f*t+.016f*sinf(a*s+.4f+band*.55f);
            return fabric(a,y,.0024f+b);
        };
        patch(arm,ActorLeather,band?walnut:0x745239,22,3,true,false,
            [&](float u,float v,int,int){return bind(u*tau,v,.0012f*sinf(PI*v));});
        std::vector<vec3> edge;
        for(int i=0;i<=22;i++)edge.push_back(bind(i*tau/22,.23f,.0016f));
        cord(arm,ActorLeather,rawhide,.0015f,edge,4);
        for(float sign:{-1.f,1.f})
            oval(arm,Gold,brass,bind(s*(1.67f+sign*.45f),.55f,.001f),{.005f,.005f,.005f},7,4);
    }
    loft(arm,ActorCloth,0x334650,{{1.002f,.045f,.048f,.002f},{1.006f,.054f,.058f,.003f},
        {1.026f,.060f,.065f,.007f},{1.044f,.063f,.069f,.01f},
        {1.046f,.053f,.053f,.01f}},20,cuff);
    loft(arm,ActorCloth,lining,{{1.012f,.060f,.063f,.004f},{1.018f,.062f,.066f,.005f}},20,cuff);
    loft(arm,ActorCloth,lining,{{.924f,.031f,.032f},{.956f,.036f,.041f},
        {.977f,.048f,.05f},{.988f,.045f,.049f},{1.016f,.05f,.051f},{1.036f,.038f,.041f}},16,cloth);
    armour(s);
    // A thin leather gusset joins the rigid bracer to the half glove.
    // Bury both hems under their neighbours and transfer the motion
    // across the wrist. The skin below ends inside the hand covering.
    size_t seam=bind.size();
    loft(arm,ActorLeather,0x482a20,{{.797f,.019f,.031f,-.004f,x},
        {.808f,.021f,.034f,-.002f,x},{.816f,.024f,.034f,-.001f,x},
        {.823f,.029f,.036f,0,x},{.83f,.034f,.038f,0,x},
        {.837f,.035f,.039f,0,x},{.847f,.034f,.038f,0,x},
        {.858f,.033f,.037f,0,x},{.869f,.03f,.034f,0,x}},18);
    for(size_t i=seam;i<bind.size();i++)
        bind[i].w={s<0?ForeL:ForeR,hand,ease(.855f,.813f,bind[i].p.y)};
    // Separate, gently curled fingers plus an opposing thumb.
    loft(hand,ActorSkin,skin,{{.746f,.006f,.030f,-.003f,x-.003f*s},
        {.757f,.016f,.037f,-.006f,x},{.781f,.021f,.036f,-.007f,x},
        {.805f,.018f,.029f,-.002f,x},{.817f,.013f,.018f,0,x},
        {.826f,.006f,.008f,0,x}},13);
    float lengths[]={.063f,.071f,.065f,.050f};
    for(int i=0;i<4;i++){
        float z=-.032f+i*.0174f,l=lengths[i],r=.0093f-i*.00055f;
        uint32_t first=uint32_t(mesh.v.size());
        sweep(hand,ActorSkin,skin,{{{x,.768f,z},r},
            {{x-.006f*s,.754f-l*.28f,z},r*.97f},
            {{x-.016f*s,.754f-l*.69f,z-.001f},r*.81f},
            {{x-.031f*s,.754f-l*.93f,z-.003f},r*.71f},
            {{x-.039f*s,.754f-l,z-.004f},.0016f}},7,2);
        oval(hand,ActorSkin,0xf5c5ae,{x-.026f*s,.754f-l*.951f,z-.003f},
            {.0012f,.0058f,.0046f},6,3,Z(-s*.69f));
        // Three hinges per finger, evaluated just once in bind space.
        // Blend toward a relaxed fist as the walk becomes a run.
        for(uint32_t j=first;j<mesh.v.size();j++){
            vec3 p=mesh.v[j].p,n=mesh.v[j].n;
            float t=(.754f-p.y)/l;
            auto flex=[&](float from,float angle,vec3 pivot){
                M3 r=Z(-s*angle*ease(from-.13f,from+.115f,t));
                p=pivot+r*(p-pivot);n=r*n;
            };
            flex(.76f,.30f,{x-.019f*s,.754f-.76f*l,z-.002f});
            flex(.46f,.65f,{x-.010f*s,.754f-.46f*l,z-.001f});
            flex(.00f,.638f+.029f*i,{x,.754f,z});
            grip.push_back({j,hand,p,n});
        }
    }
    uint32_t thumb=uint32_t(mesh.v.size());
    sweep(hand,ActorSkin,skin,{{{x-.005f*s,.801f,-.019f},.014f},
        {{x-.014f*s,.780f,-.035f},.013f},{{x-.021f*s,.754f,-.045f},.010f},
        {{x-.029f*s,.737f,-.045f},.008f},{{x-.031f*s,.734f,-.042f},.002f}},7,2);
    for(uint32_t j=thumb;j<mesh.v.size();j++){
        vec3 pivot(x-.005f*s,.792f,-.023f),p=mesh.v[j].p;
        float t=ease(.797f,.761f,p.y);
        M3 r=Z(-s*.41f*t)*X(-.30f*t);
        grip.push_back({j,hand,pivot+r*(p-pivot),r*mesh.v[j].n});
    }
    // Keep the pauldron with the mantle when looking down. Blend along
    // the forearm into the clearance reserved for the wrist and fingers.
    // hook.y is reserved for the collar setback applied after assembly.
    for(size_t j=start;j<mesh.v.size();j++){
        auto& v=mesh.v[j];
        v.hook[s<0?0:2]=ease(.996f,.816f,v.p.y);
    }
}

#include "traveler_head.inl"


void Model::bag(){
    // A continuous leather shoulder strap passes over the left shoulder.
    auto strap=[](float w,float t,float bias){
        float y=1.410f-.443f*t;
        float lift=.013f+.010f*ease(0,.19f,t)+.031f*ease(.61f,1.f,t);
        return jacket(PI+.789f-1.674f*t+w,y,lift+bias,.15f);
    };
    auto front=[](float w,float t,float bias){
        float y=1.412f-.385f*t;
        float lift=.018f+.014f*ease(0,.19f,t)+.006f*ease(.66f,1.f,t);
        return jacket(-.775f+2.405f*t+w,y,lift+bias,.15f);
    };
    for(int i=0;i<2;i++){
        auto path=[&](float w,float t,float b){return i?front(w,t,b):strap(w,t,b);};
        patch(Trunk,ActorLeather,leather,4,18,false,true,[&](float u,float v,int,int){
            return path((2*u-1)*.130f,v,.001f*sinf(u*PI));
        });
        for(float w:{-.13f,.13f}){
            std::vector<vec3> border,stitch;
            for(int j=0;j<=18;j++){
                border.push_back(path(w,j/18.f,0));
                stitch.push_back(path(w*.76f,j/18.f,.0012f));
            }
            cord(Trunk,ActorLeather,oak,.003f,border);
            cord(Trunk,ActorCloth,cream,.0012f,stitch,4);
        }
    }
    // Reverse the lateral coordinate at the back. Both stitched edges
    // then match the two ends of the strap, even in an oblique close-up.
    auto shoulder=[&](float w,float t,float bias){
        vec3 p=glm::mix(front(w,0,0),strap(-w,0,0),t);
        p.y+=(.0184f+.038f*w)*sinf(PI*t)+bias;
        return p;
    };
    patch(Chest,ActorLeather,leather,4,12,false,false,[&](float u,float v,int,int){
        return shoulder(.13f*(2*u-1),v,.001f*sinf(u*PI));
    });
    for(float w:{-.13f,.13f}){
        std::vector<vec3> border,thread;
        for(int j=0;j<=12;j++){
            border.push_back(shoulder(w,j/12.f,0));
            thread.push_back(shoulder(w*.76f,j/12.f,.0012f));
        }
        cord(Chest,ActorLeather,oak,.003f,border,5);
        cord(Chest,ActorCloth,cream,.0012f,thread,4);
    }
    for(float t:{.16f,.19f,.78f,.815f})
        cord(Trunk,Gold,gold,.0037f,{strap(-.14f,t,.002f),strap(0,t,.004f),strap(.14f,t,.002f)},6);
    sweep(Pelvis,ActorLeather,oak,{{front(0,1,0),.018f},{{.176f,.974f,.057f},.017f},
        {{.158f,.948f,.147f},.016f}},7,3,.5f,up(1));
    vec3 center(.077f,.893f,.187f);
    M3 axes=Y(.286f)*Z(-.117f);
    auto at=[=](float x,float y,float z){return center+axes*vec3(x,y,z);};
    auto base=[&](float a,float v){
        auto square=[](float q){return copysignf(powf(std::abs(q),.38f),q);};
        float f=1-.13f*sq(2*v-1);
        return at(.102f*f*square(sinf(a)),.151f*(v-.5f),-.039f*f*square(cosf(a)));
    };
    patch(Purse,ActorLeather,leather,26,7,true,false,[&](float u,float v,int,int){
        return base(u*tau,v);
    });
    for(float v:{0.f,1.f}){
        patch(Purse,ActorLeather,oak,26,1,true,v<.5f,[&](float u,float t,int,int){
            return glm::mix(base(u*tau,v),at(0,.151f*(v-.5f),0),t);
        });
        std::vector<vec3> edge;
        for(int i=0;i<=26;i++)edge.push_back(base(tau*i/26,v));
        cord(Purse,ActorLeather,oak,.005f,edge);
    }
    auto flap=[&](float x,float t){
        float top=std::max(0.f,t-.74f)/.26f;
        float y=glm::mix(-.012f+.040f*x*x,.079f,ease(0,.87f,t));
        return at(x*.094f*(1-.05f*t),y,.045f-.009f*x*x-.075f*top*top);
    };
    patch(Purse,ActorLeather,0xbb7041,16,12,false,true,[&](float u,float v,int,int){
        return flap(2*u-1,v);
    });
    for(float t:{0.f,.118f}){
        std::vector<vec3> edge;
        for(int i=0;i<=16;i++)edge.push_back(flap(i/8.f-1,t)+axes*dz(.002f));
        cord(Purse,ActorLeather,t>0?cream:oak,t>0?.0018f:.005f,edge);
    }
    for(float s:{-1.f,1.f}){
        std::vector<vec3> side;
        for(int i=0;i<=12;i++)side.push_back(flap(s,i/12.f));
        cord(Purse,ActorLeather,oak,.0035f,side);
        oval(Purse,Gold,gold,at(.079f*s,.046f,.042f),{.005f,.005f,.005f},7,5,axes);
        // A blind-tooled curl in each half of the leather flap.
        std::vector<vec3> tooling;
        for(int i=0;i<=13;i++){
            float t=i/13.f,a=5.68f*t;
            float q=.48f-.18f*(1.f-.78f*t)*cosf(a);
            float v=.432f+.126f*(1.f-.78f*t)*sinf(a);
            tooling.push_back(flap(s*q,v)+axes*dz(.001f));
        }
        cord(Purse,ActorLeather,0x8d482d,.0016f,tooling,4);
    }
    oval(Purse,ActorLeather,oak,at(0,.003f,.045f),{.024f,.035f,.007f},12,5,axes);
    oval(Purse,Gold,gold,at(0,-.004f,.049f),{.018f,.018f,.006f},12,6,axes);
    oval(Purse,ActorLeather,teal,at(0,-.004f,.055f),{.010f,.010f,.004f},9,5,axes);
}

float angleDiff(float to,float from){return std::remainder(to-from,tau);}
float approach(float x,float target,float rate,float dt){
    return glm::mix(x,target,1.f-expf(-rate*dt));
}
// Blend reach limits through a small band. At full extension a hard min
// changes velocity in a single frame and makes the shoulders visibly pop.
float softMin(float a,float b,float width){
    float d=std::max(0.f,width-std::abs(a-b));
    return std::min(a,b)-.25f*d*d/width;
}
M3 limbAxes(vec3 joint,vec3 end,vec3 right){
    vec3 y=unit(joint-end);
    vec3 z=unit(glm::cross(right,y),dz(1));
    return M3(glm::cross(y,z),y,z);
}
// The exact critically damped response to a held target gives secondary
// joints their own momentum, including at low or uneven frame rates.
template<class T=float>
struct Follower {
    T value{},velocity{};
    void follow(T goal,float omega,float dt){
        T x=value-goal,q=velocity+omega*x;
        float falloff=expf(-omega*dt);
        value=goal+(x+q*dt)*falloff;
        velocity=(velocity-omega*q*dt)*falloff;
    }
};
constexpr float noTread=-1.e6f;
// The camera follows a ramp. Plan boot contacts on the horizontal treads
// instead, including while approaching a flight from either landing.
struct Treads {
    std::optional<StairRun> run;
    vec3 axis{};
    void find(const World* world,vec3 p,vec3 travel){
        run.reset();
        if(!world||world->steps.empty())return;
        auto near=[&](vec3 q){return world->stepAt(groundPoint(q),p.y*travelerScale);};
        auto found=near(p);
        if(!found){
            found=near(p+travel*.53f);
            if(!found)found=near(p-travel*.43f);
            // Never anticipate steps through a side wall from the
            // adjacent room. Only approach through the end of a run.
            if(found&&std::abs(found->local(groundPoint(p)).x)>.5f*found->width+.02f)return;
        }
        if(!found)return;
        run=*found;
        run->lower/=travelerScale;
        run->rise/=travelerScale;
        run->run/=travelerScale;
        run->width/=travelerScale;
        axis={run->forward.x,0,run->forward.y};
    }
    float along(vec3 p)const{return glm::dot(p-run->lower,axis);}
    // Project the boot's oval welt onto the direction of ascent. On a
    // narrow tread the downhill end can overhang, the uphill end cannot.
    float span(float facing)const{
        return std::sqrt(sq(.058f)+(sq(.136f)-sq(.058f))*sq(facing));
    }
    vec3 plant(vec3 p,float yaw,float plantedLevel=noTread)const{
        if(!run)return p;
        float f=glm::dot(-Y(-yaw)[2],axis);
        float center=along(p)+.065f*f,depth=run->run;
        // Leave the shin guard room to lean over the toe before push-off.
        // On a steep, narrow tread it is the calf rather than the welt
        // that approaches the next vertical riser first.
        float shin=ease(.25f,.96f,f)*ease(.105f,.205f,run->rise);
        float inside=std::min(depth*.81f,span(f)+.024f+.055f*shin);
        // Turning the torso must not move a loaded boot to a different
        // board. The toes may swivel and the heel can overhang the edge.
        if(plantedLevel>=run->lower.y-.001f){
            float n=roundf((plantedLevel-run->lower.y)/run->rise);
            float fixed=center;
            if(n>0)fixed=std::max(fixed,(n-.85f)*depth);
            if(n<run->count)fixed=std::min(fixed,n*depth-inside);
            if(n<=run->count)return p+axis*(fixed-center);
        }
        float outside=std::min(glm::mix(inside,depth*.37f,ease(.10f,.86f,-f)),depth-inside);
        float edge=glm::clamp(roundf((center+.5f*(inside-outside))/depth),0.f,float(run->count-1))*depth;
        float back=edge-inside-center,forward=edge+outside-center;
        if(back>=0||forward<=0)return p;
        return p+axis*(-back<forward?back:forward);
    }
    float level(vec3 p,float angle)const{
        float f=glm::dot(-Y(-angle)[2],axis);
        return run->height(along(p)+.065f*f+span(f),false);
    }
    // Standing across a nosing, don't seek the lower board as a toe
    // sweeps downhill. It would pull the pelvis down through a turn.
    vec3 rest(vec3 p,float yaw,float y)const{
        if(!run)return p;
        p=plant(p,yaw);
        float h=(level(p,yaw)-y)/run->rise;
        return h<-.53f||h>.82f?plant(p,yaw,y):p;
    }
    // Ascending, take the weight off the toe and flex the knee first.
    // Descending, carry the heel past the edge before lowering the leg.
    // A foot passes its partner before climbing the second riser.
    float swing(vec3 from,float a,vec3 to,float b,float u,float& floor)const{
        if(!run)return u;
        float start=level(from,a),end=level(to,b);
        float rise=std::abs(end-start);
        if(rise<.001f){floor=start;return u;}
        bool climbing=end>start;
        float t=climbing?u:1-u,first=std::min(rise,run->rise);
        // From rest the moving foot often climbs just one board. Give
        // the knee time to fold, then move the boot over the nosing.
        bool single=rise<1.5f*run->rise;
        float clear=single?.58f:climbing?.406f:.38f;
        floor=std::min(start,end)+first*ease(0,clear,t)+(rise-first)*ease(.282f,.748f,t);
        float delay=single?.31f:climbing?.19f:.22f;
        float advance=glm::clamp((t-delay)/(1-delay),0.f,1.f);
        return climbing?advance:1-advance;
    }
};
#include "traveler_rails.inl"
struct Foot {
    // Planar sole reference in world space, held fixed from heel strike
    // until toe-off. During a swing it moves toward the predicted landing.
    vec3 anchor{},launch{},brake{},velocity{},brakeTarget{};
    float angle=0,takeoff=0,takeoffAngle=0,brakeAngle=0;
    float lift=0,pitch=0,brakeLift=0,brakePitch=0;
    float resumeLift=0,resumePitch=0,brakeFloor=noTread,resumeFloor=noTread;
    Follower<vec3> landing;
    bool planted=true;
    float treadFloor=noTread,plantedLevel=noTread,preload=0,landingY=noTread;
    // Broaden the middle of the swing without increasing peak speed.
    // The two end corrections cancel the first and last acceleration
    // impulses so that the sole joins stationary support with C2 continuity.
    static float transfer(float t){
        auto edge=[](float u){return u*u*sq(sq(sq(sq(1-u))));};
        return ease(0,1,t)+1.34f*sq(t*(1-t))*(1-2*t)+4.34f*(edge(1-t)-edge(t));
    }
    vec3 ankle{},support{},lastOrigin{};
    float soleY=0,clearance=0,kneeTurn=0;
    float slope=0,roll=0;
    M3 basis{1};
    // Reserve room for the width of the boot and the inward sweep of
    // its toe. A raised heel increases the distance the ankle can reach.
    // The same limits apply during a pivot that continues after braking.
    void fit(vec3 origin,M3 facing,float heading,float side,float sideCap,float narrow){
        vec3 q=glm::transpose(facing)*(anchor-origin);
        float toe=ease(.03f,.45f,-pitch);
        float bound=.396f+.128f*toe+.96f*lift;
        float inward=-side*sinf(angleDiff(angle,heading));
        float inner=.063f-.014f*narrow+std::max(-.018f*inward,.158f*inward);
        float x=glm::clamp(side*q.x,inner,sideCap);
        vec3 relative=vec3(side*(x-hipX),0,q.z);
        float length=glm::length(relative);
        float flex=planted?.034f:.119f;
        if(length>bound-flex || x!=side*q.x){
            if(length>bound-flex)
                relative*=softMin(length,bound,flex)/length;
            anchor=origin+facing*(dx(side*hipX)+relative);
        }
    }
    void lockGround(vec3 root,const World* world,const Treads& stairs,const RailContact& rails,
                    float speed,float dt,bool waitForLanding=false,bool submerged=false,bool settling=false){
        M3 facing=Y(-angle);
        vec3 right=facing[0],forward=-facing[2];
        float floor=surfaceAt(root);
        // The first two wet treads start below the regular flight.
        // Keep both soles on that same surface across the state change.
        bool quay=world&&root.y<.69f&&dockFloor(groundPoint(root))>=0;
        submerged=submerged||(quay&&root.y*travelerScale<.215f);
        bool stepped=stairs.run.has_value()&&!submerged;
        bool high=rails.perched&&!stepped;
        bool hillside=world&&!stepped&&!submerged&&!high&&std::abs(root.y-floor)>.001f;
        bool earth=hillside&&std::abs(world->terrainAt(groundPoint(root))-root.y*travelerScale)<.024f;
        auto sample=[&](vec3 p){
            // A stone bridge and its submerged sandbar share XZ. A shoe
            // below the waterline must sample the bed, never the bridge.
            if(rails.aboard)return rails.deck(p)/travelerScale;
            if(submerged){
                vec2 q=groundPoint(p);
                float y=waterBed(q)/travelerScale;
                // The granite nosing projects over the last gravel step.
                // The full stair run starts higher, beyond this tread.
                if(root.y>-.46f&&atWaterStair(q,.065f)&&dockFloor(q)>=0.f){
                    float x=std::abs(q.x);
                    float lip=.17f*(ease(2.116f,2.19f,x)+ease(2.268f,2.33f,x));
                    y=std::max(y,lip/travelerScale);
                }
                if(y< -999.f)return root.y;
                // The rear boot unweights first on a steep shelf. Never
                // drag the hips down to the bottom of the deep channel
                // or snap a foot to the other layer at a fixed threshold.
                return -softMin(-y,.174f-root.y,.067f);
            }
            if(world&&(stepped||std::abs(root.y-floor)>.001f)){
                if(rails.tiled){
                    vec2 q=groundPoint(p);
                    // At a seam the upper layer carries the tread. Do not
                    // seek a lower, overlapping roof under the eave, even
                    // when the boot belongs to the previous stride.
                    float down=std::min(.38f,.104f+.91f*glm::length(horizontal(p-root)));
                    float best=-1000.f;
                    for(const auto& tile:world->nearTiles(q)){
                        float y=tile.at(q)/travelerScale;
                        if(y>=root.y-down&&y<=root.y+.287f)best=std::max(best,y);
                    }
                    return best>-999.f?best:root.y;
                }
                auto contact=rails.coping.support(p,root);
                if(high&&rails.cap){
                    // Keep an overhanging sole on the same sill. Arched
                    // rails have a separate, sloping contact surface.
                    return barrierTop(*rails.cap,root.y*travelerScale,groundPoint(contact))/travelerScale;
                }
                vec2 q=groundPoint(contact);
                if(stepped&&stairs.run->build==StairRun::Dock&&inRiver(q)){
                    // A tread ends at open water. The street behind the
                    // stairs is not a metre-high step under an outer toe.
                    vec2 across(-stairs.axis.z,stairs.axis.x);
                    float d=glm::dot(across,q-groundPoint(stairs.run->lower));
                    float side=stairs.run->width*travelerScale*.5f-.001f;
                    q+=across*(glm::clamp(d,-side,side)-d);
                }
                float y=world->footing(q,root.y*travelerScale,rails.perched)/travelerScale;
                // A low rail is just as narrow as a high one. Do not
                // reach through the cap for the pavement under a heel.
                float reach=rails.coping.weight>0?.28f:high?.44f:.76f;
                if(rails.platform&&!stepped)y=std::max(y,root.y);
                return std::abs(y-root.y)<reach?y:root.y;
            }
            float maximum=glm::length(horizontal(p-root))*.78f+.012f;
            float y=root.y+glm::clamp(surfaceAt(p)-floor,-maximum,maximum);
            // A leading toe can already be up the slope while the weight
            // is still on the flat approach. Sample the actual triangles.
            return world?std::max(y,world->terrainAt(groundPoint(p))/travelerScale):y;
        };
        // Align the sole to the tangent plane, then roll about the heel or
        // forefoot. A final support scan keeps the boot above convex crests.
        // Near a gable a sole can straddle two very different normals.
        // Limit ankle rotation, then let the full footprint below supply
        // the hard height constraint. A toe cannot cut through a ridge
        // while the ankle catches up to the new slope.
        vec3 gradeSlope{};
        if(submerged||earth){
            auto bed=[&](vec3 q){
                float h=(submerged?waterBed(groundPoint(q)):world->terrainAt(groundPoint(q)))/travelerScale;
                return h< -999.f?root.y:h;
            };
            // Limit a step across a steep bank, leaving motion parallel
            // to the shoreline free. Use the centre of the welt here.
            vec3 normal(dx(bed(root+dx(.073f))-bed(root-dx(.073f)))+
                        dz(bed(root+dz(.073f))-bed(root-dz(.073f))));
            float grade=glm::length(normal)/.146f;
            if(earth&&grade<1.55f)gradeSlope=normal/.146f;
            if(grade>.39f){
                vec3 uphill=unit(normal);
                float offset=glm::dot(anchor+forward*.065f-root,uphill);
                float bound=submerged?glm::mix(.385f,.118f,ease(.39f,1.43f,grade)):
                                      glm::mix(.469f,.098f,ease(.57f,1.37f,grade));
                // Accommodate the rise of a shortened uphill step.
                // Pinching the stride further would drag the planted sole.
                if(earth)bound=std::max(bound,.259f/std::max(.69f,grade));
                float d=softMin(std::abs(offset),bound,.036f);
                anchor-=uphill*(offset-copysignf(d,offset));
            }
        }
        float a=stepped?0.f:atan2f(sample(anchor+forward*.125f)-sample(anchor-forward*.037f),.162f);
        float b=stepped?0.f:atan2f(sample(anchor+right*.036f)-sample(anchor-right*.036f),.072f);
        float limit=world&&!stepped&&dt>0?dt*(4.83f+.61f*speed):2.f;
        float pitchLimit=submerged?.82f:.63f;
        slope+=glm::clamp(glm::clamp(a,-pitchLimit,pitchLimit)-slope,-limit,limit);
        roll+=glm::clamp(glm::clamp(b,-.59f,.59f)-roll,-limit,limit);
        M3 plane=facing*Z(roll)*X(slope);
        // A loaded calf can raise the heel before leaving the tread.
        float rollScale=stepped?(pitch<0?.61f:.226f):1.f;
        if(earth)rollScale=1.f-.71f*ease(.18f,.68f,-slope);
        M3 orientation=plane*X(rollScale*pitch);
        vec3 pivot=dz(pitch>0?.042f:-.128f);
        vec3 origin=rails.roomForBoot(horizontal(anchor+(plane-orientation)*pivot),angle,false);
        // A wall corner changing sides, or a heel passing the end of
        // a beam, can change the unconstrained target by an entire stride.
        // Move the contact patch first, then sample its full footprint.
        if((world||settling)&&!stepped&&dt>0){
            vec3 move=origin-lastOrigin;
            float bound=dt*(3.82f+1.38f*speed);
            if(glm::dot(move,move)>sq(bound))origin=lastOrigin+unit(move)*bound;
        }
        float planned=noTread;
        if(stepped){
            // In a turn a boot may need to switch to the neighbouring
            // tread. Carry it to that tread rather than teleporting across
            // the riser as the horizontal projection of the toe rotates.
            if(planted){
                vec3 held=stairs.plant(origin,angle,plantedLevel);
                origin=std::abs(stairs.along(held)-stairs.along(root))<.427f?held:stairs.plant(origin,angle);
            }
            if(dt>0){
                vec3 shift=origin-lastOrigin;
                float limit=dt*(2.21f+3.16f*speed);
                if(glm::dot(shift,shift)>sq(limit))origin=lastOrigin+unit(shift)*limit;
            }
            origin=rails.roomForBoot(origin,angle,false);
            // The welt protrudes beyond the contact ring. If a change of
            // direction interrupts the swing, hold back the toe until the
            // calf has lifted the whole boot over the next nosing.
            float f=glm::dot(forward,stairs.axis);
            float leading=stairs.along(origin)+.065f*f+stairs.span(f)+.012f+
                          std::max(0.f,glm::dot(orientation[1],stairs.axis))*(f<0?.131f:.038f);
            const auto& stair=*stairs.run;
            float level=stair.height(leading,false);
            if(planted){
                float contact=stairs.level(origin,angle);
                if(level>contact+.001f){
                    float edge=roundf((contact-stair.lower.y)/stair.rise)*stair.run;
                    origin-=stairs.axis*(leading-edge+.001f);
                    leading=edge-.001f;
                    level=contact;
                }
            }
            // At toe-off the leading edge can be lower than the sole
            // origin. Clear the riser before the leather rolls over it.
            float drop=f>0?std::max(0.f,.156f*orientation[2].y):0.f;
            // Carry the roll about the forefoot through toe-off and
            // touchdown. Waiting for the arc to exceed the heel's
            // initial height locks the knee then snaps it into flexion.
            float toe=orientation[2].y;
            float rollLift=std::max({.127f*toe,.156f*toe-.003f*orientation[1].y,
                                     .174f*toe-.009f*orientation[1].y,-.042f*toe});
            planned=!planted&&treadFloor!=noTread?
                treadFloor+lift+std::max(drop,rollLift):level+std::max(drop,lift);
            if(dt>0){
                float limit=dt*(1.51f+1.78f*speed);
                planned=glm::clamp(planned,soleY-limit,soleY+limit);
                float clear=planned-drop+.001f;
                if(level>clear){
                    float n=glm::clamp(floorf((clear-stair.lower.y)/stair.rise),0.f,float(stair.count));
                    origin-=stairs.axis*std::max(0.f,leading-n*stair.run+.001f);
                }
            }
        }
        if(stepped&&dt>0){
            vec3 change=origin-lastOrigin;
            float bound=dt*(4.15f+1.45f*speed);
            if(glm::dot(change,change)>sq(bound))origin=lastOrigin+unit(change)*bound;
        }
        float height=-1.e6f;
        // Resolve the curved toe and heel separately, including both edges
        // of the wider boot when the street slopes across the walking line.
        constexpr vec3 sole[]={{0,.015f,-.194f},{-.027f,.009f,-.174f},{.027f,.009f,-.174f},
            {-.037f,.003f,-.156f},{.037f,.003f,-.156f},{-.044f,0,-.127f},{.044f,0,-.127f},
            {-.047f,0,-.107f},{.047f,0,-.107f},{-.049f,0,-.087f},{.049f,0,-.087f},
            {-.049f,0,-.067f},{.049f,0,-.067f},{-.048f,0,-.047f},{.048f,0,-.047f},
            {-.044f,0,-.027f},{.044f,0,-.027f},{-.040f,0,-.007f},{.040f,0,-.007f},
            {-.033f,0,.012f},{.033f,0,.012f},{-.027f,0,.029f},{.027f,0,.029f},
            {-.020f,0,.042f},{.020f,0,.042f},{0,.004f,.059f}};
        std::array<vec3,std::size(sole)> points;
        std::array<float,std::size(sole)> limits;
        int best=0;
        auto footprint=[&](){
            height=-1.e6f;
            for(int i=0;i<int(points.size());i++){
                vec3 p=points[i]=origin+orientation*sole[i];
                limits[i]=sample(p)-p.y;
                if(limits[i]>height){height=limits[i];best=i;}
            }
        };
        footprint();
        // Against a steep bank a single outer toe can meet a rock while
        // the ankle is still on the lower path. Shorten the step until
        // that toe has risen enough. Re-sample every point at the new
        // position, never clamp an embedded sole below the ground.
        // Limit the free swing relative to its support plane. A fixed
        // world-Y speed would leave a boot hanging in space on descent.
        float gradeTravel=glm::dot(gradeSlope,origin-lastOrigin);
        float rise=dt*(3.25f+.77f*speed)+std::max(0.f,gradeTravel);
        float ceiling=dt>0?std::max(soleY+rise,root.y+.042f):root.y+.37f;
        float hurdle=-1.e6f;
        if(world&&!stepped&&!submerged&&(!high||rails.tiled)&&height>ceiling){
            vec3 aim=origin;
            auto from=glm::quat_cast(basis),to=glm::quat_cast(orientation);
            for(int i=1;dt>0&&i<=4&&height>ceiling;++i){
                float fraction=.25f*(4-i);
                origin=glm::mix(lastOrigin,aim,fraction);
                orientation=glm::mat3_cast(glm::slerp(from,to,fraction));
                footprint();
            }
            // The previous airborne point can itself be in a cliff.
            // Move the high edge down the grade, re-checking the
            // other side of the boot after crossing a sharp seam.
            if(earth)for(int i=0;i<3&&height>ceiling;++i){
                vec3 shift=horizontal(root-points[best]);
                float distance=glm::length(shift);
                if(distance<.001f)break;
                origin+=shift*(std::min(distance+.012f,.097f)/distance);
                footprint();
            }
            if(dt>0&&height<=ceiling)hurdle=ceiling;
        }
        // Average the part of the footprint actually carrying weight. The
        // small contact shadow therefore rolls with the foot, including at
        // the transition from a level street to an arched bridge.
        float sum=0;
        vec3 contact(0);
        for(int i=0;i<int(points.size());i++){
            float w=ease(.014f,0,height-limits[i]);
            contact+=points[i]*w;
            sum+=w;
        }
        contact/=sum;
        contact=glm::mix(contact,points[best],ease(.010f,.018f,height+contact.y-sample(contact)));
        float y=stepped?std::max(height,planned):std::max(hurdle,height+lift);
        // The trailing heel can still be on the bank after the pelvis
        // has reached flat ground. Finish unloading it at the same speed
        // on either side of the seam.
        if(dt>0&&(settling||(world&&!stepped&&!high)))
            y=std::max(y,soleY-dt*(2.6f+.48f*speed)+std::min(0.f,gradeTravel));
        if(high){
            // Release a lower heel before the steep rear slope could
            // pull the hips down past the weight-bearing knee.
            if(rails.tiled){
                float offset=glm::length(horizontal(origin-root));
                float depth=.241f-.066f*ease(.19f,.461f,offset);
                y=-softMin(-y,depth-root.y,.09f);
            }
            if(dt>0)y=std::max(y,soleY-dt*(1.69f+.65f*speed));
        }
        // If a direction change delays the other boot reaching the board,
        // finish the transfer before releasing this contact. Do not keep an
        // old anchor after the pelvis has already moved beyond its reach.
        if(waitForLanding&&clearance<.012f&&y-height>.012f&&
           glm::length(horizontal(ankle-root))<.48f&&ankle.y>root.y-.31f&&ankle.y<root.y+.44f)return;
        // Start the next push where the tread actually held the sole.
        // Undo the toe pivot only; keeping the uncorrected ankle target
        // here would send it through the next riser on the first free frame.
        if(stepped&&planted)anchor=horizontal(origin-(plane-orientation)*pivot);
        lastOrigin=origin;
        soleY=y;
        clearance=y-height;
        basis=orientation;
        plantedLevel=stepped&&(planted||clearance<.012f)?stairs.level(origin,angle):noTread;
        vec3 shift=up(soleY+(stepped?.004f:.003f));
        support=contact+shift;
        ankle=origin+shift+orientation*up(ankleY);
    }
};
struct Gait {
    const World* world=nullptr;
    RailContact rails;
    Treads stairs;
    vec3 root{},bodyOffset{},momentum{};
    vec2 wind{},air{},drag{};
    float heading=0,phase=.25f,speed=0,weight=0,turning=0,time=0,stopped=1;
    float grade=0,running=0,forwardWeight=1;
    float trailGrade=0,crossGrade=0;
    float previousHeight=0,resumed=0,redirect=0,stopSpeed=0;
    Follower<> focus,lean,stepSize,balance,poise,stairLoad;
    float stairDrive=0,flightDirection=0;
    Follower<vec3> stairLean;
    Follower<> yawSpring,effort,shoulders,elbows,wrists,twist,trail,load,bob;
    int braking=0;
    Foot foot[2];
    std::array<Transform,JointCount> pose{};
    static float side(int i){return i?1.f:-1.f;}
    static vec3 idle(int i){return {side(i)*.095f,0,side(i)*.017f};}
    struct TurnStep {
        int leg=-1;
        float from=0,to=0,progress=0,duration=0;
        vec3 start{};
        float doubleSupport=0;
    } turnStep;
    // At a standstill, a small look around leaves both feet planted.
    // Beyond that range turn over the loaded foot, then bring it around
    // on the next beat. Limit the spread of the toes even at a half turn.
    float footHeading(int i)const{return foot[i].angle-side(i)*.075f;}
    float stanceHeading()const{
        return footHeading(0)+.5f*angleDiff(footHeading(1),footHeading(0));
    }
    void turnInPlace(float target,float dt){
        if(turnStep.leg<0){
            // Transfer the load before picking up the other heel. This
            // also gives slow frame rates a clear stationary contact.
            if(turnStep.doubleSupport>0){turnStep.doubleSupport-=dt;return;}
            float mid=stanceHeading(),gap=angleDiff(target,mid);
            float spread=angleDiff(footHeading(1),footHeading(0));
            if(std::abs(gap)<.235f&&std::abs(spread)<.065f)return;
            int i=std::abs(spread)<.015f?int(gap>0):int(spread*gap<0);
            float support=mid-.5f*side(i)*spread;
            float from=mid+.5f*side(i)*spread;
            // The front of the boot extends much farther than the heel.
            // Keep the toes apart when the trailing foot comes through.
            float turn=glm::clamp(side(i)*(mid+gap-support),-.54f,1.045f);
            float to=support+side(i)*turn;
            float duration=(stairs.run?.174f:.103f)+.021f*std::abs(to-from);
            turnStep={i,from,to,0.f,duration,foot[i].anchor};
            phase=i?.75f:.25f;
        }
        int i=turnStep.leg;
        auto& f=foot[i];
        float u=turnStep.progress=std::min(1.f,turnStep.progress+dt/turnStep.duration);
        vec3 origin=horizontal(root);
        auto rest=[&](float yaw){
            M3 facing=Y(-yaw);
            return rails.coping.rest(origin+rails.stance+facing*idle(i),facing,side(i));
        };
        float toe=side(i)*.075f;
        vec3 goal=rails.roomForBoot(rest(turnStep.to),turnStep.to+toe,true);
        goal=stairs.rest(goal,turnStep.to+toe,root.y);
        f.treadFloor=noTread;
        float v=stairs.swing(turnStep.start,turnStep.from+toe,goal,turnStep.to+toe,u,f.treadFloor);
        float t=ease(.055f,.945f,v);
        float yaw=glm::mix(turnStep.from,turnStep.to,t);
        float lift=sq(sinf(PI*u))*ease(.034f,.59f,std::abs(turnStep.to-turnStep.from));
        f.angle=yaw+toe;
        f.anchor=rest(yaw)+glm::mix(turnStep.start-rest(turnStep.from),goal-rest(turnStep.to),t)
                +Y(-yaw)[0]*(side(i)*.024f*lift);
        f.lift=.047f*lift;
        f.pitch=-.074f*lift;
        f.planted=u>=1;
        if(f.planted){turnStep.leg=-1;turnStep.doubleSupport=.029f;}
    }
    float incline()const{return ease(.08f,.59f,std::abs(grade));}
    float pace()const{return running;}
    float grip()const{
        if(change.stage!=Traverse::Walk)return change.curl;
        if(rowing>0.f)return glm::mix(.19f,.98f,rowing);
        // Even at rest the palm is cupped. The fingers close a little as
        // force goes into each swing, then release on the return.
        return glm::clamp(.135f+.015f*sinf(2.37f*time)+load.value*
                         (.174f+.059f*sinf(2*tau*phase-.92f)+.59f*pace()),0.f,1.f);
    }
    static void stanceFoot(Foot& f,int i,vec3 p,float heading,const RailContact& rails,
                           const Treads& stairs){
        M3 body=Y(-heading);
        f.angle=heading+side(i)*.075f;
        vec3 rest=rails.coping.rest(horizontal(p)+rails.stance+body*idle(i),body,side(i));
        f.anchor=stairs.rest(rails.roomForBoot(rest,f.angle,true),f.angle,p.y);
    }
    void reset(vec3 p,float yaw){
        vec2 currentWind=wind;
        auto terrain=world;
        *this=Gait{};
        world=terrain;
        wind=air=drag=currentWind;
        root=p;heading=std::remainder(glm::radians(yaw),tau);
        vec3 front=-Y(-heading)[2];
        rails.scan(world,p);
        poise.value=rails.coping.weight;
        rails.approachWall(front,{});
        if(!rails.cap&&!rails.tiled)stairs.find(world,p,front);
        readGround(front,front,Y(-heading)[0],0);
        for(int i=0;i<2;i++)stanceFoot(foot[i],i,p,heading,rails,stairs);
        solve();
    }
    // Separate the gradient in the direction of travel (foot spacing)
    // from the cross-slope seen by the belt and shoulders. A roof or a
    // wooden walkway on the mountainside has its own support underneath.
    vec3 bankGradient()const{
        if(!world||stairs.run||rails.perched||water.wading)return {};
        vec2 p=groundPoint(root),slope;
        if(std::abs(p.x)<=18.f&&std::abs(p.y)<=46.f)return {};
        float y=world->terrainAt(p,&slope);
        if(std::abs(y-root.y*travelerScale)>.024f)return {};
        return {slope.x,0,slope.y};
    }
    void readGround(vec3 front,vec3 travel,vec3 right,float dt){
        vec3 slope=bankGradient();
        auto project=[&](vec3 direction){return glm::clamp(glm::dot(slope,direction),-1.43f,1.43f);};
        float desired=glm::dot(slope,slope)>0?project(front):observeGrade(front);
        grade=dt>0?approach(grade,desired,13.f,dt):desired;
        trailGrade=dt>0?approach(trailGrade,project(travel),19.f,dt):project(travel);
        crossGrade=dt>0?approach(crossGrade,project(right),14.f,dt):project(right);
    }
    float observeGrade(vec3 front)const{
        if(stairs.run){
            float s=stairs.along(root),ds=glm::dot(front,stairs.axis)*.5f;
            return glm::clamp(stairs.run->height(s+ds,true)-stairs.run->height(s-ds,true),-.73f,.73f);
        }
        if(water.wading){
            auto bed=[&](float offset){
                float y=waterBed(groundPoint(root+front*offset))/travelerScale;
                return std::abs(y-root.y)<.38f?y:root.y;
            };
            return glm::clamp((bed(.224f)-bed(-.224f))/.448f,-.73f,.73f);
        }
        if(world&&std::abs(root.y-surfaceAt(root))>.21f){
            auto level=[&](float offset){
                vec3 p=rails.coping.support(root+front*offset,root);
                float h=world->footing(groundPoint(p),root.y*travelerScale,rails.perched)/travelerScale;
                return std::abs(h-root.y)<.38f?h:root.y;
            };
            float look=rails.tiled?.15f:.35f;
            return glm::clamp((level(look)-level(-look))/(2*look),-.73f,.73f);
        }
        float nearGrade=surfaceAt(root+front*.50f)-surfaceAt(root-front*.50f);
        float ahead=(surfaceAt(root+front*.95f)-surfaceAt(root+front*.40f))/.55f;
        if(std::abs(ahead)>std::abs(nearGrade))nearGrade=glm::mix(nearGrade,ahead,.68f);
        return glm::clamp(nearGrade,-.73f,.73f);
    }
    // Successive joints retain momentum. The forearm finishes its arc
    // after the upper arm has already started to reverse.
    void carry(float dt,float look){
        // Let the eyes lead a turn. Acceleration pitches the chest into a
        // push-off and braking takes it back over the supporting leg.
        focus.follow(glm::clamp(angleDiff(look,heading),-1.f,1.f),32,dt);
        float shift=turnStep.leg<0?0.f:-side(turnStep.leg)*sq(sinf(PI*turnStep.progress));
        balance.follow(shift,32,dt);
        poise.follow(rails.coping.weight,19.f,dt);
        float lag=glm::dot(bodyOffset,Y(-heading)[2]);
        lean.follow(glm::clamp(3.7f*lag,-.077f,.130f),35,dt);
        stepSize.follow(ease(.18f,1.45f,speed),30,dt);
        float a=tau*phase;
        // The shoulders still have work to do when short uphill steps
        // slow the hips. Keep the free arm moving against the raised thigh.
        float push=1.f+.48f*ease(.14f,.87f,grade);
        float strength=weight*(.18f+.82f*ease(.36f,2.14f,speed*push));
        stairLoad.follow(stairDrive*weight,31.f,dt);
        float stair=std::abs(stairLoad.value);
        // A short tread gives little horizontal speed for the same
        // vertical effort. Let the shoulders travel against the knees.
        strength=std::max(strength,stair*(.47f+.29f*ease(.23f,1.12f,speed)));
        effort.follow(strength,32,dt);
        float drive=strength*forwardWeight*(1.f-.20f*ease(.06f,.89f,-forwardWeight));
        float lead=a+.49f+.37f*running;
        twist.follow(drive*cosf(lead+.15f),45,dt);
        shoulders.follow(drive*(cosf(lead)+.047f*sinf(2*lead+.35f)),50,dt);
        elbows.follow(shoulders.value,31,dt);
        wrists.follow(elbows.value,26,dt);
        trail.follow(weight*sinf(a),13,dt);
        load.follow(weight,42,dt);
        float timing=glm::mix(.76f-1.29f*running,stairLoad.value>0?.03f:1.19f,stair);
        bob.follow(weight*cosf(2*a+timing),50,dt);
    }
    void step(vec3 p,float target,float dt,vec3 travel){
        vec3 motion=horizontal(p-root);
        float ds=glm::length(motion);
        // Follow a moving equilibrium in world space. This keeps shoulders
        // travelling through a sudden stop without moving the camera or
        // dragging either planted boot. Constant velocity has zero bias.
        constexpr float omega=25;
        bool redirected=stopped==0 && resumed>.10f && speed>.65f &&
                        glm::dot(motion,unit(momentum))<.45f*ds;
        vec3 measuredVelocity=motion/std::max(dt,ds/8.f);
        vec3 difference=momentum-measuredVelocity,tangent=difference+omega*bodyOffset;
        float decay=expf(-omega*dt);
        bodyOffset=(bodyOffset+tangent*dt)*decay;
        momentum=measuredVelocity+(difference-omega*tangent*dt)*decay;
        // Fast direction changes should read as the torso catching up,
        // while the first-person eye stays over the body.
        float lag=glm::length(bodyOffset);
        if(lag>.08f)bodyOffset*=softMin(lag,.095f,.015f)/lag;
        root=p;
        time=fmodf(time+dt,600.f);
        // Short hair answers a gust sooner than the heavier waist sashes.
        air=glm::mix(air,wind,1.f-expf(-8.f*dt));
        drag=glm::mix(drag,air,1.f-expf(-6.f*dt));
        // Keep the angular velocity continuous across the +/- pi seam and
        // limit the acceleration of the shoulders during abrupt reversals.
        bool moving=ds>1.e-6f;
        bool atRest=!moving&&stopped>.396f;
        float aim=target;
        if(atRest){
            float mid=stanceHeading();
            aim=mid+glm::clamp(angleDiff(target,mid),-.64f,.64f);
        }else turnStep.leg=-1;
        float dyaw=glm::clamp(angleDiff(aim,heading),-.94f,.94f);
        yawSpring.value=0;
        yawSpring.follow(dyaw,26.f,dt);
        heading=std::remainder(heading+yawSpring.value,tau);
        turning=approach(turning,glm::clamp(yawSpring.velocity,-6.f,6.f),10.f,dt);
        float measured=std::min(7.f,ds/dt);
        speed=approach(speed,measured,19.f,dt);
        // Do not straighten the elbows in a single frame when the run
        // modifier is released or a sprint is interrupted by a wall.
        float gaitTarget=ease(2.14f,3.56f,speed*travelerScale);
        running=approach(running,gaitTarget,gaitTarget>running?22.f:9.f,dt);
        weight=approach(weight,moving?ease(0,.38f,measured):0.f,moving?16.f:13.f,dt);
        M3 facing=Y(-heading);
        vec3 origin=horizontal(root)+bodyOffset,front=-facing[2];
        bool freeLook=glm::dot(travel,travel)>.5f;
        if(!freeLook)travel=moving?motion/ds:front;
        rails.approachWall(front,moving?travel:vec3(0),measured);
        origin+=rails.stance;
        float lateral=freeLook?std::abs(glm::dot(travel,facing[0])):0.f;
        forwardWeight=approach(forwardWeight,freeLook?glm::dot(travel,front):1.f,19.f,dt);
        // The stopping targets belong to the support sampled on release.
        // Looking around during those two footfalls can otherwise bring a
        // different flight into the forward probe, even on a level landing.
        if(!world||water.wading||rails.cap||rails.tiled||rails.aboard)stairs.run.reset();
        else if(moving||stopped<=0||atRest)stairs.find(world,root,travel);
        readGround(front,travel,facing[0],dt);
        stairDrive=0;
        if(!stairs.run)flightDirection=0;
        if(atRest){
            stopped=1.f;
            turnInPlace(target,dt);
            return;
        }
        if(!moving){
            // Set the free foot down first. When braking from a long stride
            // the other foot takes one short recovery step, then both lock.
            if(stopped<=0){
                stopSpeed=std::min(1.f,speed/2.85f);
                braking=foot[1].planted!=foot[0].planted?int(!foot[1].planted):
                        foot[1].lift>foot[0].lift?1:0;
                for(int i=0;i<2;i++){
                    auto& f=foot[i];
                    f.brake=f.anchor;f.brakeLift=f.lift;
                    f.brakePitch=f.pitch;f.brakeAngle=f.angle;
                    f.brakeFloor=f.treadFloor;
                    if(stairs.run){
                        // Commit to one resting place as soon as the
                        // control is released. A moving waist must not
                        // change the target halfway through the stop.
                        float yaw=heading+side(i)*.075f;
                        vec3 seat=horizontal(root)+rails.stance+facing*idle(i);
                        vec3 target=stairs.rest(rails.roomForBoot(seat,yaw,true),yaw,root.y);
                        vec3 contact=f.planted?f.anchor:f.landing.value;
                        float height=stairs.level(contact,f.angle)-root.y;
                        if(glm::length(contact-horizontal(root))<.302f&&
                           height>-.103f&&height<.222f)
                            target=contact;
                        f.brakeTarget=target;
                    }
                }
            }
            stopped=std::min(1.f,stopped+dt);
            for(int i=0;i<2;i++){
                auto& f=foot[i];
                // Let the first boot finish descending before the other
                // leaves its step, even if movement stopped mid-swing.
                float delay=stairs.run?.211f:.150f;
                float u=glm::clamp((stopped-(i==braking?0.f:delay))/.184f,0.f,1.f);
                float yaw=heading+side(i)*.075f;
                vec3 rest=rails.coping.rest(origin+facing*idle(i),facing,side(i));
                vec3 point=stairs.run?f.brakeTarget:rails.roomForBoot(rest,yaw,true);
                f.treadFloor=noTread;
                f.preload=0;
                float move=stairs.swing(f.brake,f.brakeAngle,point,yaw,u,f.treadFloor);
                if(stairs.run&&i==braking&&f.brakeFloor!=noTread){
                    // Preserve the existing swing height. The foot may
                    // already be above the next riser at key release.
                    float end=stairs.level(point,yaw);
                    f.treadFloor=std::max(f.treadFloor,glm::mix(f.brakeFloor,end,ease(0,1,u)));
                }
                // Preserve the airborne foot's initial tangent but shorten
                // the arc as the foot settles. The other stays in support.
                f.anchor=glm::mix(f.brake,point,ease(0,1,move));
                if(i==braking)f.anchor+=f.velocity*(.15f*u*(1-u)*sq(1-u));
                float angle=f.brakeAngle+angleDiff(yaw,f.brakeAngle)*ease(0,1,u);
                angle=heading+glm::clamp(angleDiff(angle,heading),-.84f,.84f);
                f.angle+=glm::clamp(angleDiff(angle,f.angle),-17.f*dt,17.f*dt);
                float falling=i==braking?u:stopped/.082f;
                float recovery=.044f*(1-.54f*rails.face);
                if(i==braking)recovery*=1.f-ease(.023f,.077f,f.brakeLift);
                f.lift=f.brakeLift*(1-ease(0,1,falling))+
                    recovery*sq(4*u*(1-u))*ease(.051f,.26f,glm::distance(f.brake,point));
                f.pitch=f.brakePitch*(1-ease(0,1,u));
                f.fit(origin,facing,heading,side(i),.375f,rails.coping.weight);
                f.anchor=rails.roomForBoot(f.anchor,f.angle,false);
                if(u>=1||(stairs.run&&point==f.brake&&f.planted)){f.planted=true;f.velocity=vec3(0);}
                else if(u>0)f.planted=false;
            }
            redirect=0;
            if(stopped>.24f)weight=approach(weight,0,45,dt);
            if(stopped>(stairs.run?.396f:.335f)){phase=braking?.75f:.25f;weight=0;}
            return;
        }
        float run=pace(),hill=incline();
        // A short recovery step also handles reversals in first person,
        // where travel can change abruptly while the gaze stays fixed.
        float agility=ease(1.6f,7.f,std::abs(yawSpring.velocity));
        if(redirected)redirect=.25f;
        redirect=std::max(0.f,redirect-dt);
        agility=std::max(agility,ease(0,.15f,redirect));
        // Step length is measured along the actual post-collision path.
        // Break into a run by shortening the fraction of the cycle during
        // which the sole is planted. Uphill the landing shifts farther
        // ahead to leave less distance to push off from the lower slope.
        float stride=glm::clamp(.79f+.336f*speed+.35f*run,.79f,2.86f);
        // Shuffling along a wall and walking backwards both use shorter
        // strides. Use measured speed too, so the first push is not rushed.
        float paceNow=std::max(speed,.74f*measured);
        float reverse=ease(.12f,.91f,-forwardWeight);
        stride=glm::mix(.245f+.63f*paceNow,stride,ease(.24f,1.f,paceNow));
        stride*=1.f-.165f*reverse;
        // Shorten each pair of steps in proportion to its vertical
        // travel. Keep an overlap between the two contacts on steep rock.
        float gradeNow=std::abs(trailGrade);
        float bank=ease(.165f,.61f,gradeNow);
        stride*=1.f-(.305f-.138f*bank)*hill;
        stride*=1.f-.146f*ease(.19f,1.03f,std::abs(crossGrade));
        if(gradeNow>.17f){
            float climb=(.515f+.055f*ease(1.07f,2.12f,speed))/travelerScale;
            stride=std::min(stride,climb/gradeNow);
        }
        stride*=1.f-.34f*lateral;
        stride*=1.f-.244f*agility;
        stride*=1.f-.121f*poise.value;
        // Water drag shortens the reach before we start lifting the
        // knee. Keep the cycle distance tied to actual displacement.
        stride*=1.f-.185f*water.ford;
        if(rails.perched)stride*=.925f-.217f*hill;
        float stair=0,direction=0;
        if(stairs.run){
            direction=glm::dot(travel,stairs.axis);
            float along=std::abs(direction);
            float depth=stairs.run->run;
            // Keep alternate landings exactly one tread apart. Advancing a
            // fraction more at a sprint makes one foot skip a board every
            // few strides, then forces the rear knee into a deep crouch.
            float cycle=2*depth/std::max(.5f,along);
            float s=stairs.along(root);
            float outside=std::max(-s,s-depth*stairs.run->count);
            stair=ease(.45f,.91f,along)*ease(.78f,.27f,outside);
            stair*=1.f-ease(.06f,.40f,outside)*ease(3.5f,5.8f,measured*along/depth);
            stride=glm::mix(stride,glm::clamp(cycle,.44f,1.39f),stair);
            if(stairs.run->count<2)stair=0;
            stairDrive=copysignf(stair,direction);
        }
        float duty=(.526f-.218f*run)*std::min(1.f,2.39f/stride)*(1-.382f*agility);
        duty=glm::mix(duty,std::max(duty,.524f),std::max(bank,ease(.29f,.96f,std::abs(crossGrade))));
        duty=glm::mix(duty,std::max(duty,.56f),water.ford);
        // Keep one boot carrying weight through a turn on the stairs.
        if(stairs.run)duty=std::max(.523f+.019f*stair,duty);
        else duty=glm::mix(duty,std::max(.493f,duty),poise.value);
        float reach=stride*duty*(.454f-.022f*run+.136f*copysignf(hill,grade*forwardWeight));
        reach+=.049f*copysignf(bank,trailGrade);
        reach=softMin(reach,.382f,.111f);
        reach*=1.f-.56f*rails.stop;
        // A brief key tap can resume part way through the recovery step.
        // Relaunch from the current anchor, never the one before braking.
        // A reversal can pass through zero between frames. Redirect the
        // airborne foot from its current height even on an uninterrupted
        // key change, before it commits to a board behind the player.
        bool reversing=std::abs(direction)>.81f&&flightDirection*direction<0;
        if(std::abs(direction)>.81f)flightDirection=direction;
        bool restart=stopped>0||reversing;
        if(restart)resumed=0;
        if(stairs.run&&(reversing||stopped>.395f||(stair>.8f&&stopped>.068f))){
            phase=braking?.54f:.04f;
            // Both feet may have gathered on the same tread while
            // stopped. Start from the loaded board, not a full stride
            // earlier: that can strand the rear foot two treads below.
            if(stairs.run->count>1&&std::abs(direction)>.81f){
                const auto& steps=*stairs.run;
                auto level=[&](int i){return stairs.level(foot[i].anchor,foot[i].angle);};
                float height[2]={level(0),level(1)};
                int next=std::abs(height[1]-height[0])<.001f?braking:
                         int(direction*(height[1]-height[0])<0);
                if(foot[1-next].clearance>.038f&&foot[next].clearance<.012f)next=1-next;
                if(reversing&&std::abs(height[1]-height[0])<.001f&&foot[0].planted!=foot[1].planted)
                    next=int(!foot[1].planted);
                // A reversal can turn an airborne boot into the new
                // support. Keep it on the board used to time this step.
                if(reversing&&std::abs(height[1-next]-root.y)<1.15f*steps.rise)
                    foot[1-next].plantedLevel=height[1-next];
                float board=(height[1-next]-steps.lower.y)/steps.rise;
                float q=stairs.along(root)/steps.run;
                float loaded=direction>0?q-board+1.16f:board-.04f-q;
                // On the approach, count the last short stride on the
                // landing as well. A full stride from half a tread away
                // leaves the back foot on the street until step two.
                if(q<-.5f||q>=steps.count-.5f)loaded=frac(loaded);
                phase=.5f*(next+glm::clamp(loaded,.084f,glm::clamp(loaded-.39f,.42f,.67f)));
            }
        }
        stopped=0;
        resumed=std::min(1.f,resumed+dt);
        float blend=ease(0,.112f,resumed);
        float pivot=ease(.7f,5.f,std::abs(turning));
        float steering=ease(.15f,1.04f,std::abs(dyaw));
        float beat=ds/stride;
        if(stair>0){
            // Approach each lip on the same part of the step, regardless
            // of the first stride on the street. Correct over several
            // treads, without restarting a swing or changing feet.
            float q=stairs.along(root)/stairs.run->run;
            float contact=direction>0?q+.16f:-q-.04f;
            float error=std::remainder(contact-2*(phase+beat),1.f);
            // A tight turn can leave the old supporting foot a whole
            // board behind. Resolve the wrap using the actual contact
            // instead of keeping the same error for every later stride.
            const Foot& support=foot[phase<.5f?1:0];
            if(stair>.8f&&support.planted&&support.plantedLevel!=noTread&&q>0&&q<stairs.run->count-1){
                float level=(support.plantedLevel-stairs.run->lower.y)/stairs.run->rise;
                float loaded=direction>0?q-level+1.16f:level-.04f-q;
                error=loaded-frac(phase*2)-2*beat;
            }
            beat+=stair*glm::clamp(.5f*error,-.275f*beat,.275f*beat);
        }
        phase=frac(phase+beat);
        for(int i=0;i<2;i++){
            auto& f=foot[i];
            vec3 previous=f.anchor;
            float angle=f.angle,lift0=f.lift,pitch0=f.pitch;
            if(restart)f.resumeFloor=f.treadFloor;
            f.treadFloor=noTread;
            if(!stairs.run)f.landingY=noTread;
            f.preload=0;
            float s=side(i),t=frac(phase+(i?0.f:.5f));
            if(restart){f.resumeLift=lift0;f.resumePitch=pitch0;}
            float flight=0;
            float sideStep=(stairs.run?.039f:.157f)*(1.f-.68f*rails.face);
            vec3 track=origin+facing[0]*(s*(.092f-.013f*run+sideStep*lateral)+.034f*crossGrade);
            float yaw=heading+s*.051f+glm::clamp(.058f*yawSpring.velocity,-.38f,.38f);
            float power=.324f+.676f*ease(.12f,2.15f,speed);
            float toeOff=(.46f+.14f*run-.15f*reverse)*power;
            float heelStrike=(.195f-.08f*run+.044f*reverse)*power;
            float forwardStair=stair*ease(.16f,.93f,forwardWeight);
            toeOff=glm::mix(toeOff,direction>0?.47f:.29f,forwardStair);
            heelStrike=glm::mix(heelStrike,direction>0?.05f:-.298f,forwardStair);
            // Changing speed can move the stance/swing boundary behind
            // a free foot. Only replant it after a complete swing.
            float stanceEnd=duty;
            if(redirect>0&&!stairs.run){
                float trailing=-glm::dot(f.anchor-origin,travel);
                stanceEnd=glm::mix(duty,.076f,ease(.08f,.26f,trailing));
            }
            if(t<stanceEnd&&(f.planted||t<beat||restart)){
                if(!f.planted&&!restart){
                    // Pivoting the toe through the nosing on the very
                    // frame of contact must not drop the heel a level.
                    if(stairs.run&&f.landingY!=noTread&&std::abs(yawSpring.velocity)>2.f&&
                       std::abs(f.landingY-root.y)<1.15f*stairs.run->rise)
                        f.plantedLevel=f.landingY;
                    vec3 residual=f.landing.value-f.anchor;
                    f.anchor+=residual*ease(.042f,.006f,glm::length(residual));
                    f.angle=yaw;
                }
                f.planted=true;f.lift=0;
                float stance=t/stanceEnd;
                float push=.61f-.21f*bank*ease(0.f,.55f,trailGrade);
                f.pitch=weight*(heelStrike*(1-ease(0,.23f,stance))-toeOff*ease(push,1,stance));
                // Swing the loaded boot around its contact, the inside heel
                // or outside forefoot, when the body changes direction.
                float plant=ease(1.8f,5.6f,std::abs(turning))*ease(.01f,.24f,stance)*ease(.93f,.57f,stance);
                if(plant>0){
                    bool inside=s*turning>0;
                    f.pitch=glm::mix(f.pitch,inside?.15f:-.25f,plant);
                    float rotate=glm::clamp(angleDiff(yaw,f.angle),-13*dt,13*dt)*plant;
                    vec3 hinge=dz(inside?.044f:-.155f);
                    f.anchor+=(Y(-f.angle)-Y(-f.angle-rotate))*hinge;
                    f.angle+=rotate;
                }
            }else{
                vec3 turnTrack=origin+Y(-target)[0]*(s*.108f);
                // Lead a gentle turn so the foot is already in the right
                // lane when the pelvis catches up to the new bearing.
                float rate=yawSpring.velocity;
                float bend=glm::clamp(.14f*rate,-.20f,.20f)*(1-steering)*ease(7,2,std::abs(rate))*forwardWeight;
                // A long acceleration lead can skip the first riser and
                // pull the hips down before the rear leg has pushed off.
                float lead=stairs.run?0.f:glm::clamp(.118f*(measured-speed),0.f,.18f);
                vec3 landing=glm::mix(track,turnTrack,steering*ease(1,.80f,t))+facing[0]*bend
                            +travel*(reach+(1-t)*stride+lead)*(1-.32f*pivot);
                landing=rails.coping.place(landing,root,yaw);
                landing=rails.roomForBoot(landing,yaw,true);
                if(stairs.run){
                    // Aim the centre of the sole at the next board. Using
                    // the ankle here can land both feet one step too high.
                    float along=glm::dot(travel,stairs.axis);
                    float bias=glm::mix(.062f,-.060f,ease(.28f,.85f,along));
                    landing+=stairs.axis*(bias*ease(.36f,.93f,std::abs(along))*hill);
                    const auto& steps=*stairs.run;
                    float next=stairs.along(root)+along*(1-t)*stride;
                    // A sidestep turns the boot relative to the leg. Aim
                    // the sole, rather than the ankle, at the tread due
                    // at contact. Keep the street free beyond either end.
                    float q=next/steps.run;
                    float board=along>0?roundf(q+.16f):roundf(q+.04f)-1;
                    if(stair>0&&board>=0&&board<steps.count){
                        float toe=glm::dot(-Y(-yaw)[2],stairs.axis);
                        float aim=(board+(toe>0?.46f:.39f))*steps.run-.065f*toe;
                        landing+=stairs.axis*((aim-stairs.along(landing))*stair);
                    }
                    landing=stairs.plant(landing,yaw);
                    // Avoid reaching down two boards while the other leg
                    // is still bearing weight on the upper landing.
                    if(along<-.63f){
                        float low=steps.height(next,true)-.90f*steps.rise;
                        if(stairs.level(landing,yaw)<low)landing+=stairs.axis*steps.run;
                    }
                    // The stride is still shortening during the approach.
                    // A sprint predicted from the street can otherwise
                    // target the third tread before reaching the first.
                    if(steps.count>1&&std::abs(along)>.72f){
                        const Foot& other=foot[1-i];
                        float held=stairs.level(other.anchor,other.angle);
                        auto adjacent=[&](vec3 target){
                            float rise=stairs.level(target,yaw)-held;
                            if(std::abs(rise)<=1.5f*steps.rise)return target;
                            return stairs.plant(target,yaw,held+copysignf(steps.rise,rise));
                        };
                        landing=adjacent(landing);
                        // The sprint may already be in swing when the
                        // first tread comes within planning distance.
                        if(!f.planted&&f.landingY==noTread)f.landing.value=adjacent(f.landing.value);
                    }
                }
                if(f.planted||restart){
                    f.launch=f.anchor;f.takeoffAngle=f.angle;
                    f.takeoff=restart?t:std::max(stanceEnd,t-beat);
                    f.landing.value=landing;
                    f.landing.velocity=vec3(0);
                    f.landingY=noTread;
                }
                f.planted=false;
                float u=glm::clamp((t-f.takeoff)/std::max(.001f,1.f-f.takeoff),0.f,1.f);
                flight=u;
                // If a tap resumes just before contact, complete the short
                // recovery in place instead of replaying a whole step.
                float remaining=ease(.965f,.79f,f.takeoff);
                // Adapt to steering early in swing, then commit to one
                // landing point. Never snap a swinging foot to a new track
                // on the frame that happens to cross the contact boundary.
                if(stairs.run){
                    // Turning out of a descent, gather on the loaded
                    // tread instead of reaching downhill behind the hip.
                    // Once the sole has lowered past the lip, let it land.
                    const Foot& other=foot[1-i];
                    bool turningDown=flightDirection<-.5f&&direction>-.57f&&std::abs(yawSpring.velocity)>2.f;
                    if(turningDown&&other.planted&&t<.945f&&f.soleY>root.y-.012f&&
                       f.landingY!=noTread&&f.landingY<other.plantedLevel-.09f)
                        f.landingY=other.plantedLevel;
                    if(f.landingY==noTread)f.landingY=stairs.level(f.landing.value,yaw);
                    // Keep the selected board as the toe turns. In a
                    // half-turn the ankle has to travel around the toe.
                    f.landing.value=stairs.plant(f.landing.value,yaw,f.landingY);
                }
                vec3 delta=landing-f.landing.value;
                // Remain on the tread selected at toe-off. Heading is free
                // to drift laterally without changing height in mid-air.
                if(stairs.run){
                    float goal=stairs.level(landing,yaw);
                    float current=stairs.level(f.landing.value,yaw);
                    const StairRun& steps=*stairs.run;
                    // Allow a shortening step on the flat landing while
                    // approaching the first nosing at running speed.
                    bool flat=goal==current&&(goal==steps.lower.y||
                               goal>=steps.lower.y+steps.rise*steps.count-.001f);
                    if(!flat)delta-=stairs.axis*glm::dot(delta,stairs.axis);
                }
                float range=.38f+.48f*agility;
                float scale=range/std::sqrt(sq(range)+glm::dot(delta,delta));
                f.landing.follow(f.landing.value+scale*delta,31+28*agility,dt*ease(.995f,.69f+.20f*agility,u));
                if(stairs.run){
                    f.preload=(1.f-pivot)*(1.f-stair)*ease(.04f,.93f,u)*ease(.20f,.96f,-direction);
                }
                float sweep=stairs.swing(f.launch,f.takeoffAngle,f.landing.value,yaw,u,f.treadFloor);
                if(stairs.run&&blend<1.f&&f.resumeFloor!=noTread){
                    float floor=f.treadFloor==noTread?f.landingY:f.treadFloor;
                    f.treadFloor=glm::mix(f.resumeFloor,floor,blend);
                }
                float arch=sq(sinf(PI*u)),transfer=Foot::transfer(sweep);
                f.anchor=glm::mix(f.launch,f.landing.value,transfer*remaining)
                         +facing[0]*(.014f*s*arch*remaining);
                f.angle=f.takeoffAngle+angleDiff(yaw,f.takeoffAngle)*transfer+.047f*s*arch;
                // Lift the heel first. The toe clears the ground under the
                // hip, rises once more, then glides down to heel contact.
                float heel=ease(0,.315f-.043f*run,u)*ease(.77f,.315f-.043f*run,u);
                float toe=ease(.42f,.73f,u)*ease(1,.78f,u);
                f.lift=power*weight*remaining*((.085f+.116f*run+.036f*hill)*heel+
                                     (.041f+.029f*run+.026f*hill)*toe);
                f.lift=glm::mix(f.lift,(direction>0?.052f:.043f)*weight*remaining*arch,stair);
                f.lift+=water.ford*weight*remaining*.099f*arch;
                f.pitch=weight*glm::mix(heelStrike,
                    glm::mix(-toeOff,heelStrike,ease(.215f,.94f,u))
                    -(.106f+.087f*run)*power*sinf(PI*ease(0,.55f,u)),remaining);
            }
            // During very sharp reversals the previous support can otherwise
            // cross the other ankle. Bound this exceptional correction locally.
            float angleLimit=.84f-.35f*agility;
            f.angle=heading+glm::clamp(angleDiff(f.angle,heading),-angleLimit,angleLimit);
            f.angle=angle+glm::clamp(angleDiff(f.angle,angle),-17.f*dt,17.f*dt);
            float limitSwing=std::max({rails.stop*(1.f-stair),rails.face,.52f*poise.value});
            f.lift*=1.f-.62f*limitSwing;
            f.pitch*=1.f-.51f*limitSwing;
            f.lift=glm::clamp(glm::mix(f.resumeLift,f.lift,blend),lift0-2.6f*dt,lift0+2.8f*dt);
            f.pitch=glm::clamp(glm::mix(f.resumePitch,f.pitch*forwardWeight,blend),pitch0-13.f*dt,pitch0+13.f*dt);
            f.fit(origin,facing,heading,s,.233f+.221f*lateral+.142f*pivot,rails.coping.weight);
            float swingRate=8.f+.81f*speed;
            if(rails.tiled)swingRate-=4.51f*ease(.144f,.044f,resumed);
            float limit=dt*swingRate*(1-.67f*pivot*ease(.68f,1.f,flight));
            vec3 advance=f.anchor-previous;
            if(glm::dot(advance,advance)>sq(limit))f.anchor=previous+unit(advance)*limit;
            f.anchor=rails.roomForBoot(f.anchor,f.angle,false);
            f.velocity=glm::mix(f.velocity,(f.anchor-previous)/dt,1.f-expf(-65.f*dt));
        }
    }
    void solve(float dt=0){
        M3 body=Y(-heading);
        auto gust=[&](vec2 velocity,float lag){
            float g=.84f+.18f*sinf(3.51f*time-lag)+.082f*sinf(8.61f*time-lag*2);
            return glm::transpose(body)*vec3(velocity.x,0,velocity.y)*g;
        };
        vec3 breeze=gust(air,0),draft=gust(drag,.53f);
        float a=tau*phase,run=pace(),w=load.value;
        float stride=stepSize.value;
        float sway=w*(.58f+.42f*stride)*sinf(a-.115f);
        float swing=w*forwardWeight*(.54f+.46f*stride)*cosf(a+.035f);
        float bounce=w*cosf(2*a-.30f);
        float breath=sinf(time*2.34f)*(1-.77f*w);
        float rest=1-w;
        float loadSlope=ease(.18f,.47f,std::max(std::abs(trailGrade),std::abs(crossGrade)));
        float stair=std::abs(stairLoad.value);
        float restStep=0;
        if(stairs.run){
            float s=stairs.along(root);
            float outside=std::max(-s,s-stairs.run->run*stairs.run->count);
            restStep=rest*ease(.43f,.06f,outside);
        }
        float tilt=ease(.20f,1.22f,std::abs(crossGrade));
        float level=.118f*crossGrade;
        M3 pelvis=body*Y((.096f+.034f*effort.value)*swing+.065f*focus.value)
                      *Z(.045f*sway+.015f*rest-.007f*turning*w+level);
        // The pelvis passes over the loaded leg, then starts descending just
        // before heel strike. Running reverses the timing into a short flight.
        float base=glm::mix(.949f-.024f*effort.value,.896f,run)-.021f*ease(.7f,5.f,std::abs(turning));
        float brake=stopSpeed*ease(0,.082f,stopped)*ease(.328f,.087f,stopped);
        float height=glm::mix(.954f,base-.047f*incline(),w)-.025f*brake
                       -(.006f+.0165f*stride+.014f*run)*bob.value-.083f*tilt;
        // Extend through the loaded leg going up. Stay lower, allowing
        // that same knee to brake the descent ahead of toe contact.
        height=glm::mix(height,.889f+.005f*stairLoad.value-.012f*bob.value,stair);
        height-=.038f*restStep;
        // Finish the push-off before the knees can meet the rail. A
        // slightly more upright stance also absorbs the braking impulse.
        height=glm::mix(height,.953f,.68f*rails.face)-.126f*change.absorption();
        float shift=(.006f*sinf(time*.97f)-.006f)*rest+.018f*balance.value;
        vec3 center=root+bodyOffset+body*vec3((.028f-.014f*run)*sway+shift,height,.011f-.016f*w);
        // Keep the hips over the loaded foot while the second knee
        // folds over the higher tread. The chest still leads uphill.
        vec3 stairShift=stairs.run?stairs.axis*((.155f-.080f*stair)*ease(.095f,.47f,grade)*w):vec3(0);
        stairLean.follow(stairShift,40.f,dt);
        center-=stairLean.value;
        center+=rails.prepare(center,body,dt);
        // The hanging body can be behind the hands or off to one side
        // of a narrow landing. Carry that offset into the first grounded
        // frame, then shift the weight onto the new stance before leg IK.
        if(!change.standUp&&change.landingAge<.144f){
            float u=ease(0,.144f,change.landingAge);
            vec3 from=root+(change.source[Pelvis](hip)-change.origin);
            from.y-=.126f*change.absorption();
            center=glm::mix(from,center,u);
            pelvis=interpolate(change.source[Pelvis].r,pelvis,u);
        }
        constexpr float upper=hipY-kneeY,lower=kneeY-ankleY;
        constexpr float extent=upper+lower-.0015f;
        int support=foot[1].clearance<foot[0].clearance?1:0;
        bool settling=!change.standUp&&change.landingAge<.244f;
        foot[1-support].lockGround(root,world,stairs,rails,speed,dt,false,water.wading,settling);
        bool wait=stairs.run&&dt>0&&!settling&&foot[1-support].clearance>.012f;
        foot[support].lockGround(root,world,stairs,rails,speed,dt,wait,water.wading,settling);
        for(int i=0;i<2;i++){
            vec3 offset=pelvis*dx(side(i)*hipX);
            vec3 d=horizontal(center+offset-foot[i].ankle);
            // Bend the supporting knee *before* the opposite heel arrives
            // on the lower board. Waiting for the reach limit alone causes
            // the torso to drop abruptly at the end of a downward swing.
            if(foot[i].preload>0.f){
                float target=foot[i].landingY+.907f-offset.y;
                center.y=glm::mix(center.y,std::min(center.y,target),foot[i].preload*w);
            }
            float reach=sqrtf(std::max(.14f,sq(extent-.013f*loadSlope-.010f*std::max(stair,restStep))-glm::dot(d,d)));
            center.y=softMin(center.y,foot[i].ankle.y+reach-offset.y,.005f+(.019f+.012f*run)*w+.037f*stair);
        }
        // A lower support can briefly shorten the leg on a steep approach.
        // Rise back into the cycle with a bounded velocity after toe-off.
        if(dt>0)center.y=std::min(center.y,root.y+previousHeight+dt*(1.08f+.26f*run));
        float floorY=.875f-.086f*change.absorption();
        if(dt>0)floorY=std::min(floorY,previousHeight+dt*1.74f);
        // Inside the skiff the boards sit below the rim. Let both feet
        // load the lower planks before straightening the supporting knee.
        if(rails.aboard)releaseHeel(center,pelvis,0.f,std::min(floorY,.654f));
        else if(water.wading||(root.y<.59f&&atWaterStair(groundPoint(root))))
            releaseHeel(center,pelvis,water.depth,.875f-.080f*ease(.40f,.59f,root.y)*stair);
        else if(rails.perched&&!stairs.run)releaseHeel(center,pelvis,0.f,floorY);
        else if(world&&!stairs.run&&center.y<root.y+.97f){
            // The trailing heel of a hiker on a steep slope can otherwise
            // pin the pelvis so low that the leading knee hits the hillside.
            float y=world->terrainAt(groundPoint(root));
            if(std::abs(y-root.y*travelerScale)<.02f){
                float low=floorY-.024f*ease(.15f,.55f,std::abs(trailGrade))-.141f*tilt;
                releaseHeel(center,pelvis,0.f,low,loadSlope);
            }
        }
        previousHeight=center.y-root.y;
        pose[Pelvis].bind(hip,center,pelvis);
        for(int i=0;i<2;i++){
            // Analytical two-link solve. A projected pole vector keeps the
            // knee pointing forward even while the ankle rolls over a slope.
            float s=side(i);
            vec3 start=pose[Pelvis](hip+dx(s*hipX)),end=foot[i].ankle;
            // The knee tracks the toe partway into a side step. Turning
            // just the boot would leave a visible twist at the ankle.
            M3 swivel=body*Y(-.44f*angleDiff(foot[i].angle,heading));
            vec3 line=unit(end-start),pole=swivel*vec3(s*.087f,0,-1);
            float length=std::max(.02f,glm::distance(end,start));
            float along=(sq(upper)-sq(lower)+sq(length))/(2*length);
            float bend=sqrtf(std::max(0.f,sq(upper)-sq(along)));
            vec3 mid=start+line*along;
            vec3 normal=unit(pole-line*glm::dot(line,pole));
            normal=rails.clearKnee(mid,line,normal,bend,s,foot[i].kneeTurn);
            if((world||settling)&&dt>0&&!water.wading){
                const auto& last=change.landingAge<=dt?change.source:pose;
                vec3 prior=last[i?ShinR:ShinL].r[1]-last[i?ThighR:ThighL].r[1];
                prior-=line*glm::dot(line,prior);
                if(glm::dot(prior,prior)>.008f)normal=followBend(line,prior,normal,dt*19.f);
            }
            vec3 knee=mid+bend*normal;
            if(water.wading&&(!change.standUp||change.landingAge>.35f))
                knee=clearGravel(start,end,knee,i,dt);
            M3 thigh=limbAxes(start,knee,swivel[0]);
            pose[i?ThighR:ThighL].bind(hip+dx(s*hipX),start,thigh);
            pose[i?ShinR:ShinL].bind({s*hipX,kneeY,0},knee,limbAxes(knee,end,swivel[0]));
            pose[i?SoleR:SoleL].bind({s*hipX,ankleY,0},end,foot[i].basis);
            // The planted foot stays by the rail as the hips lean away.
            // Let the hanging plate fall back towards vertical so the
            // fingers can pass between its outside edge and the rail.
            float tuck=(.046f+.029f*w)*rails.pressure(s);
            M3 coat=thigh*Z(s*(.025f+.03f*w-tuck))*X(-.043f*swing*s);
            pose[i?CoatR:CoatL].bind(hip+dx(s*hipX),start,coat);
        }
        float bend=.061f*effort.value+.122f*run;
        // A loaded pack draws the chest forward uphill. Look up the
        // trail on ascent and open the arms for balance on descent.
        float uphill=(w*loadSlope+.58f*stair)*ease(.185f,.92f,grade);
        float downhill=(w*loadSlope+.82f*stair)*ease(.185f,.92f,-grade);
        float inclineLean=.154f*std::max(0.f,grade)*w+.107f*uphill;
        // Bring the pack over the new support, then open the chest as
        // the hip extends. On descent the shoulders check the forward
        // swing as the forefoot reaches for the lower board.
        float climb=std::max(0.f,stairLoad.value)*forwardWeight;
        float descend=std::max(0.f,-stairLoad.value)*forwardWeight;
        inclineLean+=climb*(.074f+.049f*cosf(2*a-.61f))
                     +descend*(.026f-.033f*cosf(2*a+.35f));
        float balanceRoll=.038f*stair*sinf(a-.26f);
        M3 torso=body*Z(-.083f*crossGrade-.036f*w*stride*sinf(a-.36f)-.014f*turning*w-.009f*rest-balanceRoll)
                      *Y(-(.126f+.043f*run+.061f*stair)*twist.value-.210f*focus.value)
                      *X(-.008f-bend*forwardWeight-lean.value-inclineLean+.007f*breath+.010f*bounce
                         -.174f*change.absorption()-.045f*water.ford*w);
        pose[Chest].bind(chest,pose[Pelvis](chest)+up(.0029f*breath),recover(Chest,torso,.134f));
        // Small changes of gaze belong to the head only, leaving the
        // camera, navigation direction and planted feet completely stable.
        float gaze=rest*(.064f*sinf(.85f*time)+.029f*sinf(1.47f*time));
        float watchStep=w*(.041f*incline()+.118f*std::max(0.f,-grade))-.124f*uphill;
        watchStep+=stair*(.039f+.016f*cosf(2*a+.87f));
        M3 head=body*Z(-.018f*sway-.008f*turning+.123f*gaze)
                     *Y(-.032f*twist.value-.542f*focus.value+gaze)
                     *X(.007f*breath-.018f*bounce-.024f*run+.011f*rest*sinf(.73f*time)-watchStep);
        pose[Head].bind(neck,pose[Chest](neck),recover(Head,head,.16f));
        for(int i=0;i<2;i++){
            float s=side(i);
            vec3 shoulder={s*armX,shoulderY,0},elbow={s*armX,elbowY,0},wrist={s*armX,wristY,0};
            // Swing from the shoulder. Bend and extend at the elbow as
            // momentum reaches the forearm. A slight flare clears the belt.
            float pump=1.f-.65f*poise.value-.42f*water.ford;
            pump*=(1.f-.44f*rails.face)*(1.f+.248f*uphill+.19f*stair);
            float armSwing=(.368f+.337f*run)*shoulders.value*pump;
            float foreSwing=(.477f+.394f*run)*elbows.value*pump;
            float handSwing=(.519f+.376f*run)*wrists.value*pump;
            float rise=ease(-.24f,.90f,-s*elbows.value);
            float raise=-.105f-.074f*effort.value-.184f*run-.013f*breath-.061f*uphill;
            float flex=.189f+.177f*effort.value+1.096f*run+.063f*brake
                       +(.088f*effort.value+.104f*run)*rise+.122f*incline()*w;
            flex+=.316f*uphill+.089f*downhill;
            raise-=.058f*stair;
            flex+=stair*(.036f+.194f*rise);
            // Carry the fingertips past the raised skirt plates and the bracer
            // around the pack. Relax the shoulder when the hand swings clear.
            // Carry the hands out to counterbalance a narrow foothold.
            // The contact solve still folds either arm near masonry.
            float spread=.744f+.096f*w+.073f*s*sinf(3.41f*time)+.071f*s*balance.value;
            flex=glm::mix(flex,.307f+.053f*rise,poise.value);
            float clearance=w*(1.f-run)*(.081f-.049f*ease(.07f,.93f,-s*shoulders.value));
            clearance+=poise.value*spread+.109f*downhill+.081f*w*ease(.32f,1.f,-s*crossGrade);
            clearance+=descend*(.070f+.039f*s*sway);
            clearance-=.068f*rails.pressure(s);
            clearance+=w*.036f*ease(1.8f,5.6f,std::abs(turning));
            M3 arm=body*Y(-.048f*twist.value-.148f*focus.value)
                       *Z(s*(.193f+.053f*run+clearance)+.016f*trail.value-.012f*turning)
                       *X(raise-s*armSwing);
            // Fold the forearm inward as the hand passes the belt. At a
            // run the recovering hand comes up towards the rib cage.
            float inward=s*(.122f+.133f*run)*rise;
            M3 fore=arm*Y(inward)*Z(-.042f*s)*X(flex+s*(armSwing-foreSwing))*Y(s*.135f*run);
            M3 hand=fore*X(-.058f+.65f*s*(foreSwing-handSwing)+.039f*wrists.value*s)
                        *Z(-.083f*s)*Y(s*(.132f+.130f*effort.value+.061f*wrists.value*s));
            if(water.ford>0.f)wadeArms(s,body,arm,fore,hand);
            // The clavicle glides with the advancing upper arm before
            // the wrist turns over. Keep this offset inside the collar.
            vec3 socket=pose[Chest](shoulder)+body*vec3(0,.008f*rise*effort.value,.015f*s*armSwing);
            arm=recover(i?ArmR:ArmL,arm,.152f);
            fore=recover(i?ForeR:ForeL,fore,.178f);
            hand=recover(i?HandR:HandL,hand,.203f);
            if(!change.standUp||change.landingAge>.35f)
                rails.avoid(i,socket,arm,fore,hand,water.wading&&dt>0.f?dt*16.7f:2.f);
            auto& upperArm=pose[i?ArmR:ArmL];
            auto& lowerArm=pose[i?ForeR:ForeL];
            upperArm.bind(shoulder,socket,arm);
            lowerArm.bind(elbow,upperArm(elbow),fore);
            pose[i?HandR:HandL].bind(wrist,lowerArm(wrist),hand);
            vec3 knot(-.107f,.997f,.114f);
            float trail=.105f+.235f*w-.18f*w*sinf(a-.45f+s*.5f);
            float drift=.042f*s+.132f*w*cosf(a-.6f)-.045f*turning+.086f*draft.x;
            // The left thigh pushes the sashes away on a backward swing.
            // Their rightward arc is shortened by the adjacent satchel.
            float skirt=.067f+.33f*std::max(0.f,swing);
            M3 tail=pelvis*X(-std::max(skirt,trail+.092f*draft.z))
                          *Z(softMin(drift,s>0?.054f:.201f,.045f));
            auto& sash=pose[i?SashR:SashL];
            sash.bind(knot,pose[Pelvis](knot),recover(i?SashR:SashL,tail,.171f));
            vec3 hem(-.116f+.035f*s,i?.852f:.817f,.174f);
            // The loose silk bends back under gravity after the top has
            // already been pushed out by the thigh. A twist catches the light.
            float ripple=sin(5.1f*time+.73f*s);
            float pendulum=.186f*w*cosf(a-.69f+.45f*s)+.18f*trail+.077f*draft.z*ripple;
            float twist=.116f*s+.20f*w*cosf(a+.51f*s)+.10f*draft.x;
            auto tip=tail*X(pendulum)*Y(twist)*Z(.064f*w*sinf(a+.92f*s)+.042f*ripple);
            pose[i?HemR:HemL].bind(hem,sash(hem),recover(i?HemR:HemL,tip,.219f));
        }
        vec3 strap(.095f,.99f,.152f);
        pose[Purse].bind(strap,pose[Pelvis](strap)+body*vec3(0,.012f*bounce,.033f*std::max(0.f,-swing)),
                         recover(Purse,pelvis*X(-.071f*w-.118f*bounce)*Z(.105f*sway-.013f*turning),.168f));
        vec3 tie(-.038f,1.682f,.138f),pin(.126f,1.716f,.118f);
        // The short ponytail lags the shoulders. Wind can stream it out
        // behind the collar, but cannot push it through the shoulder blades.
        float lift=glm::clamp(.026f+.109f*effort.value+.044f*trail.value+.115f*breeze.z,.021f,.51f);
        float drift=glm::clamp(.124f*trail.value-.029f*turning+.106f*breeze.x,-.42f,.42f);
        pose[HairTie].bind(tie,pose[Head](tie),recover(HairTie,head*X(-lift)*Z(drift),.197f));
        pose[Drop].bind(pin,pose[Head](pin),recover(Drop,body*X(.056f*bounce-.046f*w-.022f*breeze.z)
                        *Z(.12f*sway-.042f*turning+.025f*breeze.x),.201f));
        if(change.standUp)leaveWater(body,dt);
    }
#include "traveler_boat.inl"
#include "traveler_traversal.inl"
    void update(vec3 feet,float yaw,float dt,bool firstPerson,const Canoe* boat){
        // A short camera cut can be smaller than one stride. Reject
        // implausible planar speed before it enters the momentum solver.
        // The fastest allowed sprint is 3.4 * 1.72 m/s. Uphill travel is
        // measured in the horizontal plane, just like navigation.
        float travelLength=glm::length(horizontal(feet-root));
        float vertical=(world?.28f:.12f)+.85f*travelLength;
        // The waterline and the gravel fan can move vertically faster
        // than a dry run, including when the renderer presents at 20 Hz.
        // A genuine camera cut still resets the skeleton in the renderer.
        if(water.wading||change.standUp)vertical=std::max(vertical,.06f+dt*9.25f);
        if(!std::isfinite(dt)||dt>.35f||travelLength>.002f+8.f*std::max(0.f,dt)||
           std::abs(feet.y-root.y)>vertical){
            reset(feet,yaw);return;
        }
        if(dt<=0){
            if(boat&&!water.wading&&!rails.aboard){
                rails.onCanoe(*boat,feet);
                if(rails.aboard)solve();
            }
            return;
        }
        rails.scan(world,feet);
        if(boat){
            if(water.wading)rails.gunwale(*boat);
            else rails.onCanoe(*boat,feet);
        }
        vec3 start=root;
        int count=std::max(1,int(ceilf(dt*120.f)));
        const float look=glm::radians(yaw);
        float target=look;
        vec3 travel(0);
        if(firstPerson){
            vec3 delta=horizontal(feet-start);
            if(glm::dot(delta,delta)>1.e-10f){
                travel=glm::normalize(delta);
                // A small turn into lateral travel keeps the knees separated
                // without spinning the entire figure when backing up.
                auto facing=Y(-target);
                float right=glm::dot(travel,facing[0]);
                float along=glm::dot(travel,-facing[2]);
                // Across a flight, turn the hips a little farther into
                // the step. It keeps the passing ankle on its own side
                // of the support leg without turning the first-person eye.
                float turn=.72f+.46f*std::abs(stairLoad.value)*ease(.4f,.95f,std::abs(right));
                target+=right*turn*(2.f*ease(-.66f,-.09f,along)-1.f);
            }
        }
        for(int i=1;i<=count;i++){
            step(i==count?feet:start+(feet-start)*(float(i)/count),target,dt/count,travel);
            carry(dt/count,look);
        }
        solve(dt);
    }
};
#include "traveler_wing.inl"
}
struct Traveler::Impl {
    Model model;
    Gait gait;
    Wing kite;
    bool live,dirty=false;
    Impl(Output output):live(output==Output::LiveMesh){model.make();}
    void resolve(){
        if(dirty)model.pose(gait.pose,gait.time,gait.grip());
        dirty=false;
    }
    void changed(){
        dirty=true;
        if(live)resolve();
    }
    void walk(vec3 feet,float yaw,float dt,bool firstPerson,float depth,const Canoe* boat=nullptr,
              bool spring=false){
        kite.fold();
        // The ankle solver needs the actual shelf under a mountain
        // spring. Only the main channel and pond use the separate bed.
        bool riverbed=depth>.001f&&!spring;
        gait.touchdown(feet/travelerScale,yaw,dt,riverbed);
        bool entering=!gait.water.wading&&riverbed;
        auto wet=[&](){
            if(depth<=.001f&&gait.water.wading)gait.water={};
            gait.water.depth=depth;
            gait.water.wading=riverbed;
            gait.water.ford=ease(.045f,.98f,depth);
        };
        wet();
        gait.update(feet/travelerScale,yaw,dt,firstPerson,boat);
        // A camera cut inside update() also clears the contact state.
        // Reacquire the shallow bed before showing the very first pose.
        if((dt==0&&entering)||(riverbed&&!gait.water.wading)){
            wet();
            gait.stairs.run.reset();
            if(boat)gait.rails.gunwale(*boat);
            gait.solve();
        }
        if(firstPerson)gait.rails.view(gait.pose,yaw,dt);
        changed();
    }
};
Traveler::Traveler(Output output):impl(std::make_unique<Impl>(output)){
    reset(vec3(0),0);
    impl->resolve();
    impl->model.bakeOcclusion();
}
Traveler::~Traveler()=default;
void Traveler::setWorld(const World* world){impl->gait.world=world;}
void Traveler::setWind(vec2 velocity){impl->gait.wind=velocity;}
void Traveler::reset(vec3 feet,float yaw){
    impl->kite.fold();
    impl->gait.reset(feet/travelerScale,yaw);
    impl->gait.rails.view(impl->gait.pose,yaw,0.f);
    impl->changed();
}
void Traveler::update(vec3 feet,float yaw,float dt,bool firstPerson){
    impl->walk(feet,yaw,dt,firstPerson,0.f);
}
void Traveler::traversal(const Camera& camera,float dt){
    if(!camera.traverse.active()){
        impl->walk(camera.feet(),camera.following()?camera.bodyYaw:camera.yaw,dt,
                   !camera.following(),camera.traverse.immersion,
                   camera.traverse.wading()||camera.traverse.perched?&camera.boat:nullptr,
                   camera.traverse.spring);
        return;
    }
    auto& gait=impl->gait;
    gait.suspended(camera,dt);
    impl->kite.draw(gait,gait.change.opening,camera.traverse.bank);
    impl->changed();
}
const Mesh& Traveler::wing()const{return impl->kite.mesh;}
void Traveler::row(vec3 seat,float yaw,vec3 gripL,vec3 gripR,float reach,float lean,float t,
                   vec3 pier,float weight,float shoreYaw){
    impl->kite.fold();
    impl->gait.row(seat/travelerScale,yaw,gripL/travelerScale,gripR/travelerScale,reach,lean,t,
                    pier/travelerScale,weight,shoreYaw);
    impl->changed();
}
vec2 Traveler::firstPersonLean()const{return impl->gait.rails.retreat;}
vec2 Traveler::firstPersonFit()const{return impl->gait.rails.fit;}
float Traveler::boatSetback(const Camera& view,float lowerEdge)const{
    // Sitting and reaching across the gunwale bring the neck ahead of
    // the stable eye position. The standing clearance assumes a straight
    // back, so measure against the actual upper chest for each pose.
    const auto& chest=impl->gait.pose[Chest];
    vec3 p=chest({0,1.416f,-.012f});
    vec3 toEye=view.eye/travelerScale-p;
    vec3 back=Y(-glm::radians(view.yaw))[2];
    float angle=glm::radians(pitchLimit+maxFov*.5f-90.f);
    float limit=glm::dot(toEye,back)+tanf(angle)*toEye.y+.14f;
    float h=p.y-lowerEdge/travelerScale;
    // Same unweighted displacement as viewLean in traveler.vert.
    float base=.31f*ease(.19f,1.37f,h)+.073f*ease(.13f,.65f,h);
    return std::max(0.f,limit-base+.037f);
}
std::vector<Traveler::SkinVertex> Traveler::skinVertices()const{
    const auto& model=impl->model;
    std::vector<SkinVertex> out;
    out.reserve(model.bind.size());
    for(const auto& vertex:model.bind){
        const auto& w=vertex.w;
        out.push_back({vertex.p,vertex.n,{float(w.first),float(w.second),w.mix,0},vec3(0),vec3(0)});
    }
    // Lids and fingertips are rigidly attached to head and hand respectively.
    // Local-space morphs can therefore precede the palette transformation.
    for(const auto& lid:model.blink){
        auto& v=out[lid.vertex];
        v.weights.w=-1;
        v.shift=lid.delta;
    }
    for(const auto& finger:model.grip){
        auto& v=out[finger.vertex];
        v.weights.w=1;
        v.shift=finger.curled-v.position;
        v.turn=finger.normal-v.normal;
    }
    return out;
}
Traveler::Palette Traveler::palette()const{
    Palette result;
    auto& gait=impl->gait;
    result.expression={blinkAt(gait.time),gait.grip()};
    for(size_t i=0;i<result.joints.size();i++){
        auto& transform=gait.pose[i];
        result.joints[i]=mat4(transform.r*travelerScale);
        result.joints[i][3]=vec4(transform.d*travelerScale,1);
    }
    return result;
}
const Mesh& Traveler::mesh()const{impl->resolve();return impl->model.mesh;}
int Traveler::firstPersonIndices()const{return impl->model.firstPersonCount;}
const std::vector<uint32_t>& Traveler::proxyIndices()const{return impl->model.proxy;}
std::array<Traveler::Boot,2> Traveler::boots()const{
    std::array<Boot,2> result;
    for(int i=0;i<2;i++){
        const auto& foot=impl->gait.foot[i];
        vec2 axis{std::sin(foot.angle),-std::cos(foot.angle)};
        vec3 middle=foot.lastOrigin+vec3(.066f*axis.x,foot.support.y,.066f*axis.y);
        const auto& change=impl->gait.change;
        bool aloft=change.standUp&&change.landingAge<(i==change.lead?.238f:.325f);
        result[i]={middle*travelerScale,axis,foot.clearance*travelerScale,foot.planted&&!aloft};
    }
    return result;
}
std::array<vec3,2> Traveler::soles()const{
    const auto& feet=impl->gait.foot;
    return {feet[0].support*travelerScale,feet[1].support*travelerScale};
}
}
