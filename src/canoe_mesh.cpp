#include "canoe.hpp"
#include <cmath>
namespace zh {
namespace {
// A single colour-per-face mesh keeps the overlapping boards, inlays and
// ferrules in one draw. The coordinates are local to the skiff and shaft.
struct Joinery {
    Mesh m;
    void panel(vec3 a,vec3 b,vec3 c,vec3 d,vec3 pigment,Surface surface){
        vec3 normal=glm::cross(b-a,c-a);
        if(glm::dot(normal,normal)<1e-15f)return;
        normal=glm::normalize(normal);
        vec4 tint(pigment,float(surface));
        auto v=[&](vec3 p,float u,float w){return Vertex{p,normal,vec2(u,w),tint};};
        m.quad(v(a,0,0),v(b,1,0),v(c,1,1),v(d,0,1));
    }
    void slab(vec3 p,vec3 size,vec3 paint,Surface material=Wood){
        for(int i=0;i<3;i++){
            vec3 n(0),u(0),v(0);n[i]=u[(i+1)%3]=v[(i+2)%3]=.5f;
            n*=size;u*=size;v*=size;
            panel(p+n-u-v,p+n+u-v,p+n+u+v,p+n-u+v,paint,material);
            panel(p-n+u-v,p-n-u-v,p-n-u+v,p-n+u+v,paint,material);
        }
    }
    void tube(vec3 a,vec3 b,float radius,vec3 paint,Surface s,int sides=8){
        vec3 f=glm::normalize(b-a);
        vec3 x=glm::normalize(glm::cross(f,std::abs(f.y)>.8f?dx(1):up(1)));
        vec3 y=glm::cross(f,x);
        auto ring=[&](int i){
            float u=i*2*PI/sides;return (x*cosf(u)+y*sinf(u))*radius;
        };
        for(int i=0;i<sides;i++){
            vec3 r=ring(i),t=ring(i+1);
            panel(a+r,a+t,b+t,b+r,paint,s);
        }
    }
};
}
Mesh canoeMesh(){
    Joinery j;
    vec3 red=rgb(0x863b2b),seal=rgb(0x235352),wood=rgb(0x855035),trim=rgb(0xd39b55);
    constexpr int count=22;
    auto rib=[](float z,float y,float edge){
        float stem=std::abs(z)/1.308f;
        float half=.408f-.174f*stem*stem-.168f*stem*stem*stem*stem;
        float rake=glm::clamp(y/.211f,0.f,1.f);
        return vec3(half*(.78f+.22f*rake)*edge,y+.179f*std::pow(stem,3.71f),z);
    };
    for(int i=0;i<count;i++){
        float z0=1.308f*(2.f*i/count-1),z1=1.308f*(2.f*(i+1)/count-1);
        auto board=[&](float y,float x,float top,float end,vec3 c,Surface m=Wood){
            j.panel(rib(z0,y,x),rib(z1,y,x),rib(z1,top,end),rib(z0,top,end),c,m);
        };
        board(.063f,-.91f,.063f,.91f,wood*.78f);
        for(float s:{-1.f,1.f}){
            board(-.084f,s,.085f,s,wood*.59f);
            board(.071f,s,.166f,s,seal,Lacquer);
            board(.16f,s,.179f,s,trim,Gold);
            board(.179f,s,.24f,s,red,Lacquer);
            board(.24f,s,.24f,s*.892f,wood*1.24f);
            board(.24f,s*.892f,.061f,s*.89f,wood);
            if(i%2==0){
                vec3 a=rib(z0,.064f,s*.892f),b=rib(z0,.24f,s*.89f);
                j.tube(a,b,.015f,wood*.74f,Wood,5);
            }
        }
        if(i>=6&&i<=15){
            float z=(z0+z1)*.5f;
            // The last two boards support the heels below the foot brace.
            float height=i<8?.0748f:.078f;
            j.slab({0,height,z},{.57f,.025f,z1-z0-.005f},wood*(.89f+.103f*sinf(i*2.4f)));
        }
    }
    // The visible upper surface of the cushion is 9 cm below the hip joint.
    j.slab({0,.206f,.105f},{.73f,.053f,.232f},wood);
    j.slab({0,.231f,.105f},{.404f,.018f,.22f},seal,Cloth);
    for(float s:{-1.f,1.f}){
        vec3 a=rib(1.308f*s,-.084f,1),b=rib(1.308f*s,.24f,1);
        j.panel(a,b,vec3(-b.x,b.y,b.z),vec3(-a.x,a.y,a.z),red,Lacquer);
        for(int i=0;i<4;i++){
            float z=s*(.90f+.111f*i);
            float h=rib(z,.243f,1).y;
            j.slab({0,h,z},{2*std::abs(rib(z,.24f,1).x)-.012f,.034f,.111f},wood*(1.12f-.06f*i));
        }
        vec3 prow{0,.381f,1.174f*s};
        j.tube(prow-up(.041f),prow+up(.123f),.032f,seal,Lacquer);
        j.tube(prow+up(.072f),prow+up(.09f),.038f,trim,Gold);
        j.slab(prow+up(.125f),{.078f,.026f,.075f},trim,Gold);
        for(float h:{0.f,.016f,.032f})
            j.tube(prow+up(h),prow+up(h+.015f),.046f,rgb(0xc89d68),Wood);
        // Two low brass cradles on each side. Either bank can be
        // approached without stepping over the double-bladed paddle.
        for(float side:{-1.f,1.f}){
            float x=.298f*side,z=.608f*s;
            vec3 base{x,.257f,z};
            j.slab({.323f*side,.249f,z},{.079f,.018f,.06f},wood);
            j.tube(base,base+up(.07f),.017f,wood,Wood);
            j.slab(base+up(.075f),{.068f,.019f,.048f},trim,Gold);
            for(float lip:{-.026f,.026f})
                j.tube(base+up(.075f)+dx(lip),base+up(.105f)+dx(lip),.007f,trim,Gold);
        }
        // A cedar foot brace and the matching thwart behind the passenger.
        j.slab({0,.138f,s*.707f},{.576f,.0926f,.054f},wood*.68f);
    }
    return std::move(j.m);
}
Mesh paddleMesh(){
    Joinery j;
    vec3 honey=rgb(0xd19654),red=rgb(0x883c2c),green=rgb(0x245b58),gilt=rgb(0xf1b956);
    j.tube(dx(-.897f),dx(.897f),.014f,honey,Wood,12);
    for(float s:{-1.f,1.f}){
        j.tube(dx(s*.165f),dx(s*.315f),.0156f,red,Lacquer);
        for(float x:{.168f,.315f,.68f,.697f})
            j.tube(dx(s*x),dx(s*(x+.009f)),.0166f,gilt,Gold);
        const vec2 outline[]={{.686f,.012f},{.796f,.045f},{.944f,.066f},
                              {1.033f,.071f},{1.083f,.048f},{1.094f,.001f}};
        for(int i=0;i<5;i++){
            auto side=[&](int k,float sign,float z){return vec3(s*outline[k].x,sign*outline[k].y,z);};
            for(float k:{-1.f,1.f}){
                float z=k*.009f;
                j.panel(side(i,-1,z),side(i+1,-1,z),side(i+1,1,z),side(i,1,z),i==3?gilt:green,i==3?Gold:Lacquer);
                j.panel(side(i,k,z),side(i,k,-z),side(i+1,k,-z),side(i+1,k,z),honey,Wood);
            }
        }
    }
    return std::move(j.m);
}
} // namespace zh
