#include "peak.hpp"
#include "terrain.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
using namespace peak;
constexpr const char* foot="栖云峰麓";

// The ledges follow the same faults as the vertical faces. An individual
// slab can be turned in plan. The deck, solid volume and all the render
// vertices share the very same dimensions and local frame.
struct Slab {
    float west,east,north,south,bottom,top,angle; // Z relative to the walk
    const char* name;
};

const vec3 granite=rgb(0x838279),chalk=rgb(0xcfc6a6),lichen=rgb(0x60794a);
const vec3 bronze=rgb(0xc49048),bark=rgb(0x533c2e),silk=rgb(0xbf3929);

// Exposed edges are planted only after all neighbouring rocks exist.
struct CliffEdge { vec3 a,b; };

void facet(World& w,vec3 a,vec3 b,vec3 c,vec3 hue,Surface material){
    a=w.pos(a);b=w.pos(b);c=w.pos(c);
    vec3 normal=glm::cross(b-a,c-a);
    if(glm::dot(normal,normal)<1.e-12f)return;
    normal=glm::normalize(normal);
    vec4 colour(hue,float(material));
    vec2 origin=material==Crag?vec2(-2,0):vec2(0);
    w.block((a+b+c)/3.f).mesh.tri({a,normal,origin,colour},
                                 {b,normal,origin+vec2(1,0),colour},
                                 {c,normal,origin+vec2(0,1),colour});
}

void crag(World& w,Slab s,std::vector<CliffEdge>& edges){
    const float x=(s.east-s.west)*.5f,z=(s.south-s.north)*.5f,h=s.top-s.bottom;
    Frame frame(w,{s.east-x,s.bottom,axis+s.south-z},s.angle);
    // Two rectangles meet across the centre. Four short, turned blocks
    // complete the diagonal facets. The same union forms the walkable cap
    // and every climbable edge, including the corners of side buttresses.
    float cut=std::min(x,z)*w.rnd(.31f,.66f);
    auto solid=[&](float width,float depth){
        w.barrier(up(h*.5f),{width,h,depth});
        w.deck(up(h),width,depth,s.name);
    };
    solid(2*x,2*(z-cut));
    solid(2*(x-cut),2*z);
    for(float i:{-1.f,1.f})for(float j:{-1.f,1.f}){
        Frame bevel(w,{i*(x-.75f*cut),0,j*(z-.75f*cut)},-i*j*PI*.25f);
        solid(.70710678f*cut,1.41421356f*cut);
    }
    // Relief in the middle of the wall is only a few centimetres, even
    // on long pitches. Keep the face under a climber's hand.
    vec3 corners[]={{x,0,-z+cut},{x,0,z-cut},{x-cut,0,z},{-x+cut,0,z},
                    {-x,0,z-cut},{-x,0,-z+cut},{-x+cut,0,-z},{x-cut,0,-z}};
    const float phase=w.rnd(-PI,PI);
    float shade=w.rnd(.83f,1.16f);
    auto cap=[&](vec3 p){
        float q=sinf(3*p.x+phase)*cosf(3*p.z-phase);
        return vec3(p.x*(1.f-(.064f+.018f*q)/x),h,p.z*(1.f-(.058f-.022f*q)/z));
    };
    auto lip=[&](vec3 p){
        return p+up(h-.087f-.049f*sinf(2.7f*p.x-4.128f*p.z+phase));
    };
    for(int face=0;face<8;++face){
        vec3 a=corners[face],b=corners[(face+1)%8];
        edges.push_back({w.pos(a+up(h)),w.pos(b+up(h))});
        float length=glm::length(b-a);
        vec3 along=(b-a)/length,normal=glm::cross(up(1),along);
        int nu=int(std::ceil(length/(face?.947f:.56f)));
        int nv=std::clamp(int(std::ceil(h/(face?.986f:.69f))),2,22);
        std::vector<vec3> last(nv+1),line(nv+1);
        for(int i=0;i<=nu;++i){
            float u=i/float(nu);
            vec3 edge=glm::mix(a,b,u);
            bool corner=i==0||i==nu;
            float q=phase+face+u*length;
            float rib=sinf(3.5f*q)+.57f*sinf(1.81f*q+phase);
            line[0]=edge;
            line[nv]=lip(edge);
            for(int j=1;j<nv;++j){
                float y=line[nv].y*(j/float(nv));
                if(corner){
                    float t=j/float(nv);
                    float bow=std::sin(PI*t)*(.054f*sinf(y*1.72f+phase)+.092f*sinf(y*.61f+edge.z+edge.x));
                    line[j]=edge+up(y)+glm::normalize(edge)*bow;
                    continue;
                }
                float fold=.162f*sinf(1.54f*q-.71f*y)+.084f*sinf(4.89f*q+1.19f*y);
                float stria=.031f*rib+.017f*sinf(q*4.83f+y*2.77f)+w.rnd(-.013f,.012f);
                float bend=(.09f*sinf(.72f*y+phase)+.083f*cosf(y+q))*length/nu;
                float spread=glm::smoothstep(1.34f,2.26f,std::abs(w.pos(edge).z-axis));
                line[j]=edge+up(y+fold*h/nv)+along*bend+normal*stria*(.71f+1.61f*spread);
            }
            if(i>0){
                for(int j=0;j<nv;++j){
                    float tint=shade*(1.f+.095f*rib+w.rnd(-.074f,.081f));
                    w.panel(last[j],last[j+1],line[j+1],line[j],granite*tint,Crag,{1,1},{-2,0});
                }
                vec3 l=cap(last[nv]),r=cap(line[nv]);
                w.panel(last[nv],l,r,line[nv],granite*(shade*1.17f),Crag,{1,1},{-2,0});
                facet(w,up(h),r,l,lichen,Crag);
            }
            line.swap(last);
        }
    }
}

void approachWalk(World& w){
    float front=ridge::brow,rear=ledges[0].face;
    float length=front-rear;
    vec3 center{(front+rear)*.5f,ridge::top,axis};
    w.deck(center,length,2.18f,foot);
    // The uphill path stands 27 cm above the adjoining verge. Include
    // both the stone base and its paving when approaching from the side.
    w.faceBarrier(center-up(.223f),{length,.446f,2.18f});
    w.box(center-up(.263f),{length,.366f,2.19f},granite,Crag);
    for(int n=0;n<8;n++){
        vec3 p={front-(n+.5f)*length/8.f,ridge::top-.063f,axis};
        w.box(p,{length/8.f-.008f,.126f,2.012f},granite*w.rnd(.852f,1.13f),Rock);
        for(float side:{-1.f,1.f})
            w.box(p+dz(side*1.046f),{length/8.f-.005f,.143f,.084f},granite*.88f,Rock);
    }
}

void spine(World& w,std::vector<CliffEdge>& edges){
    approachWalk(w);
    // The tea path opens onto a wide, straight line of ascent. Narrower
    // side spurs offer alternate staging points on both sides of the fault.
    constexpr float back[]={-52.86f,-52.23f,-51.65f,-50.91f};
    constexpr float north[]={-5.72f,-5.26f,-4.13f,-3.56f};
    constexpr float south[]={5.29f,4.41f,3.98f,3.39f};
    float base=-.4f;
    for(unsigned i=0;i<ledges.size();++i){
        const auto& tier=ledges[i];
        crag(w,{back[i],tier.face,north[i],south[i],base,tier.top,0,tier.name},edges);
        base=tier.top;
    }
    // Dislocated columns climb more gradually on the south face. A
    // second, higher group shelters the spring to the north. Adjacent
    // columns overlap so a summit seen from town does not float in the air.
    const char* pine=ledges[0].name,*spring=ledges[1].name,*high=ledges[2].name;
    const Slab ridges[]={
        {-40.13f,-36.01f,-5.29f,-1.68f, .14f,16.36f,-.16f,pine},
        {-42.96f,-36.77f,-9.31f,-4.29f, .17f,21.27f, .23f,pine},
        {-44.61f,-38.45f,-5.34f,-1.77f,5.36f,24.45f,-.09f,spring},
        {-47.78f,-41.10f,-9.41f,-4.46f,6.74f,32.76f, .15f,spring},
        {-48.80f,-43.86f,-6.59f,-1.94f,9.23f,39.44f,-.21f,high},
        {-46.95f,-42.14f,-5.98f,-2.13f,9.21f,34.23f,-.03f,high},
        {-42.87f,-37.14f,-13.2f,-8.13f, .46f,15.17f,-.26f,pine},
        {-46.37f,-39.46f,-12.4f,-7.19f,1.63f,25.64f,-.34f,spring},
        {-53.85f,-46.84f,-11.6f,-4.17f,1.24f,28.89f, .25f,spring},
        {-54.41f,-48.72f,-7.87f,-2.11f,8.82f,37.72f,-.38f,high},
        {-52.66f,-47.13f,-5.35f,-2.77f,1.17f,42.82f, .11f,high},
        {-54.83f,-47.28f,-15.6f,-8.98f,1.77f,21.48f,-.31f,pine},
        {-39.71f,-35.97f, 1.79f, 6.05f, .19f,14.26f, .16f,pine},
        {-43.14f,-37.17f, 3.74f, 9.36f,1.07f,21.11f,-.12f,pine},
        {-46.59f,-39.76f, 2.36f, 6.33f,6.76f,26.12f, .15f,spring},
        {-45.93f,-41.23f, 1.62f, 4.46f,14.3f,31.48f, .06f,spring},
        {-49.22f,-43.65f, 3.18f, 8.21f,5.44f,29.16f, .11f,spring},
        {-50.88f,-46.13f, 2.31f, 6.48f,9.15f,39.68f,-.24f,high},
        {-53.75f,-46.91f, 5.51f,10.07f,5.26f,23.13f, .25f,spring},
        {-49.60f,-42.64f, 7.19f,13.74f,3.88f,18.25f, .31f,pine},
        {-46.94f,-38.26f, 8.54f,16.72f, .22f,12.47f,-.21f,pine},
        {-55.17f,-49.06f,-4.62f, 3.41f,2.44f,33.18f, .19f,high},
        {-54.91f,-50.14f, 1.41f, 5.91f,3.15f,27.71f,-.26f,spring},
        {-52.32f,-48.01f, 1.58f, 3.92f,10.2f,41.52f,-.24f,high},
    };
    for(auto f:ridges)crag(w,f,edges);
}

#include "peak_garden.inl"
#include "peak_signals.inl"
#include "peak_falls.inl"
}

void buildPeak(World& w){
    auto saved=w.gen;
    w.gen.seed(12813);
    std::vector<CliffEdge> edges;
    spine(w,edges);
    pineGarden(w);
    undergrowth(w);
    guideLights(w);
    cliffGarden(w,edges);
    upperSpring(w);
    w.gen=saved;
}
} // namespace zh
