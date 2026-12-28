#include "world.hpp"
#include "terrain.hpp"
#include "pagoda_layout.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
const vec3 wood=rgb(0x563327),vermilion=rgb(0xa23a25),shadowRed=rgb(0x6b211a),
    brass=rgb(0xc79c58),ochre=rgb(0xb98758),slate=rgb(0x706d65),jade=rgb(0x32534e);
constexpr float level=3.36f,back=-1.63f,stairEnd=.93f,sideX=5.457f,run=5.18f;
constexpr float half=4.54f,span=1.762f;
constexpr int risers=14;

// A solid wood handrail follows the pitch of the steps. Short sections of
// collision take the same slope, with no invisible wall at either landing.
void rail(World& w,vec3 a,vec3 b,int posts,bool parapet){
    float h=parapet?.756f:.987f;
    vec3 span=b-a;
    w.beam(a+up(h),b+up(h),.047f,vermilion,Lacquer,true);
    w.beam(a+up(h-.061f),b+up(h-.061f),.013f,brass,Gold,true);
    w.beam(a+up(.154f),b+up(.154f),.032f,wood,Wood,true);
    for(int i=0;i<=posts;i++){
        vec3 p=a+span*(i/float(posts));
        bool main=i%4==0||i==posts;
        float thickness=main?.101f:.042f;
        w.box(p+up(.47f*h),{thickness,h+.083f,thickness},main?vermilion:wood,Lacquer);
        if(main){
            w.barrier(p+up(.5f*h+.097f),{.158f,h+.194f,.158f});
            w.box(p+up(h+.078f),{.158f,.052f,.158f},wood,Wood);
            w.oval(p+up(h+.131f),{.069f,.063f,.069f},brass,Gold);
            w.box(p+up(.083f),{.156f,.23f,.156f},slate,Rock);
        }
        if(i==posts)break;
        vec3 e=span/float(posts),q=p+.5f*e;
        // Keep one continuous clearance line along the widest cap. The
        // walker needn't dodge each post while ascending the outer edge.
        w.barrier(q+up(.48f*h),glm::abs(e)+vec3(.158f,h+.095f,.158f));
        if(parapet){
            vec3 m=q+up(.449f);
            for(float sign:{-1.f,1.f}){
                w.beam(m-up(.223f),m+sign*.35f*e,.012f,brass,Gold,true);
                w.beam(m+up(.223f),m+sign*.35f*e,.012f,brass,Gold,true);
            }
        }
    }
}
void stageDrum(World& w,vec3 pos){
    Frame local(w,pos,.37f);
    auto ring=[&](float y,float radius,int k){return up(y)+radial(k*PI/12.f)*radius;};
    for(float side:{-1.f,1.f}){
        w.beam({.273f*side,0,-.241f},{-.203f*side,.47f,-.241f},.038f,wood,Wood,true);
        w.beam({.273f*side,0,.241f},{-.203f*side,.47f,.241f},.038f,wood,Wood,true);
        w.beam({side*.19f,.405f,-.325f},{side*.19f,.405f,.325f},.042f,wood,Wood,true);
    }
    for(int i=0;i<24;i++){
        auto bottom=ring(.438f,.354f,i),mid=ring(.703f,.424f,i),top=ring(.973f,.354f,i);
        auto b=ring(.438f,.354f,i+1),m=ring(.703f,.424f,i+1),t=ring(.973f,.354f,i+1);
        vec3 pigment=vermilion*(i%2?.81f:.94f);
        w.panel(bottom,mid,m,b,pigment,Lacquer);
        w.panel(mid,top,t,m,pigment,Lacquer);
        w.panel(up(.973f),t,top,top,rgb(0xe7c391),Satin);
        w.beam(top,t,.016f,shadowRed,Lacquer,true);
        for(float h:{.491f,.923f}){
            vec3 p=ring(h,.375f,i);
            w.oval(p,vec3(.014f),brass,Gold);
        }
    }
    for(float k:{-1.f,1.f}){
        vec3 a{-.174f,.993f,k*.073f},b{.281f,1.011f,k*.172f};
        w.beam(a,b,.015f,ochre);
        w.oval(a,vec3(.026f),vermilion,Lacquer);
    }
    w.barrier({0,.51f,0},{.85f,1.03f,.85f});
}
void gong(World& w,vec3 pos){
    Frame local(w,pos,-.21f);
    for(float k:{-1.f,1.f}){
        vec3 x=dx(.436f*k);
        w.box(x+up(.832f),{.064f,1.664f,.063f},vermilion,Lacquer);
        w.box(x+up(.06f),{.12f,.12f,.59f},wood,Wood);
        w.beam(x+up(.42f),x+up(.08f)+dz(.237f),.024f,wood,Wood,true);
        w.beam(dx(.23f*k)+up(1.52f),dx(.146f*k)+up(1.196f),.012f,wood,Wood,true);
    }
    w.box(up(1.567f),{1.117f,.106f,.094f},wood,Wood);
    w.box(up(1.605f),{1.157f,.022f,.107f},brass,Gold);
    for(int i=0;i<36;i++){
        auto pt=[](int i,float radius,float z){
            float a=i*PI/18.f;
            return vec3(radius*cosf(a),.88f+radius*sinf(a),z);
        };
        w.panel(pt(i,.332f,0),pt(i+1,.332f,0),pt(i+1,.28f,.043f),pt(i,.28f,.043f),wood,Metal);
        w.panel(pt(i,.28f,.043f),pt(i+1,.28f,.043f),pt(i+1,.099f,.078f),pt(i,.099f,.078f),brass,Gold);
    }
    w.oval({0,.88f,.059f},{.107f,.107f,.062f},ochre,Metal);
    w.barrier({0,.82f,0},{1.f,1.64f,.48f});
}
// Deep folds narrow at the tiebacks. Gold braid follows the moving edge
// of each fold. Kept clear of the path from the stair to centre stage.
void theatreCurtain(World& w,float sign,float z){
    auto point=[&](int i,int j){
        float u=i/16.f,t=j/18.f;
        float tie=std::exp(-sq((t-.41f)*5.f));
        float flounce=.16f+.86f*sq(t)+.43f*sq(1-t)-.21f*tie;
        float h=.095f+t*2.943f+.041f*std::cos(u*6*PI)*(1.f-t);
        float depth=(.093f-.068f*tie)*std::cos(10*PI*u)+.046f*std::sin(PI*t);
        return vec3(sign*(4.17f-u*flounce),level+h,z+depth);
    };
    for(int j=0;j<18;j++){
        for(int i=0;i<16;i++){
            vec3 pigment=glm::mix(rgb(0x81172a),rgb(0xc93137),.5f+.5f*cosf(PI*(i+.5f)*.625f));
            if(i==15||j==0)pigment=brass;
            w.panel(point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1),
                    pigment,i==15||j==0?Gold:Satin);
        }
    }
    vec3 tie=point(9,7);
    w.oval(tie,{.231f,.064f,.113f},ochre,Gold);
    w.beam(tie+dz(.096f),tie+dz(.131f)-up(.246f),.011f,brass,Gold);
    w.oval(tie+dz(.131f)-up(.265f),{.038f,.093f,.038f},brass,Gold);
    w.barrier({sign*3.984f,level+1.434f,z},{.593f,2.833f,.256f});
}
// Hand-painted silk backdrop in shallow relief. The moon, ridge lines,
// pines and swallows are local geometry, lit by the lanterns like the set.
void riverScreen(World& w){
    Frame mount(w,{0,level+1.322f,-1.652f});
    const vec3 ink=rgb(0x203f3e),silk=rgb(0xf2d9aa),gilt=rgb(0xf7c971);
    const float halfWidth=2.73f;
    w.box({0,0,-.048f},{5.89f,2.48f,.09f},wood,Wood);
    w.box({0,0,.001f},{5.74f,2.332f,.024f},rgb(0x89302a),Satin);
    w.box({0,0,.016f},{5.49f,2.143f,.012f},silk,Cloth);
    for(float k:{-1.f,1.f}){
        w.box({k*2.789f,0,.05f},{.027f,2.215f,.054f},brass,Gold);
        w.box({0,k*1.104f,.05f},{5.603f,.023f,.054f},brass,Gold);
        w.box({0,k*1.206f,.036f},{5.984f,.079f,.102f},shadowRed,Lacquer);
        w.box({k*2.924f,0,.037f},{.123f,2.43f,.101f},shadowRed,Lacquer);
        for(float s:{-1.f,1.f})for(int j=0;j<3;j++){
            float span=.171f+.127f*j;
            w.box({k*(2.799f-span*.5f),s*(1.079f-.055f*j),.083f},{span,.018f,.018f},brass,Gold);
            w.box({k*(2.799f-.055f*j),s*(1.079f-span*.5f),.084f},{.018f,span,.017f},brass,Gold);
        }
    }
    auto at=[](vec2 p,float z){return vec3(p.x,p.y,z);};
    auto stroke=[&](vec2 a,vec2 b,float t,float u,float z,vec3 col){
        vec2 slope=glm::normalize(b-a);
        vec2 d(-slope.y,slope.x);
        w.panel(at(a-t*d,z),at(b-u*d,z),at(b+u*d,z),at(a+t*d,z),col,Solid);
    };
    auto disk=[&](vec2 center,vec2 radius,float z,int n,vec3 color){
        auto point=[&](int j){
            float a=2.f*PI*j/n;
            return at(center+vec2(cosf(a),sinf(a))*radius,z);
        };
        for(int j=0;j<n;j++)w.panel(at(center,z),point(j),point(j+1),point(j+1),color,Solid);
    };
    disk({.657f,.477f},vec2(.368f),.026f,40,rgb(0xdf7648));
    disk({.657f,.477f},vec2(.328f),.03f,40,rgb(0xffb360));
    // Three layers of blue-green hills with a gold highlight on the ridge.
    const vec3 mountains[]={rgb(0xafb89f),rgb(0x619793),rgb(0x316561)};
    for(int k=0;k<3;k++){
        float z=.034f+.007f*k,shore=-.272f-.19f*k;
        auto top=[&](int i){
            float x=(i/48.f-1.f)*halfWidth;
            float ridge=.5f+.288f*sin(3.2f*x+k*4.7f)+.119f*sin(8.37f*x+4*k)+.081f*sin(14*x+2.13f);
            float valley=glm::smoothstep(.04f,.89f,std::abs(x-.583f));
            return vec2(x,shore+.086f+(.926f-.11f*k)*ridge*(.19f+.81f*valley));
        };
        for(int j=0;j<96;j++){
            vec2 a=top(j),b=top(j+1);
            w.panel({a.x,shore,z},{b.x,shore,z},at(b,z),at(a,z),mountains[k],Solid);
            if(b.y>a.y+.001f)stroke(a,b,.008f,.008f,z+.003f,gilt);
        }
    }
    for(int i=0;i<49;i++){
        float x=2.413f*sinf(i*1.679f),y=-.712f-.301f*sq(sinf(i*.871f));
        float width=.139f+.102f*cosf(i*3.346f);
        stroke({x-width,y},{x+width,y},.014f,.002f,.054f,
               std::abs(x-.657f)<.44f?rgb(0xd67245):rgb(0x68999a));
    }
    // The forked tails are thin at the tip. Keep open space around the sun.
    for(auto p:{vec3(-.42f,.54f,.94f),vec3(-.068f,.681f,.73f),vec3(1.247f,.491f,.493f)}){
        auto tip=[&](float x,float y){return vec2(p)+vec2(x,y)*p.z;};
        for(float k:{-1.f,1.f}){
            stroke(tip(-.122f,.048f*k),tip(.074f,.021f),.001f,.029f*p.z,.056f,ink);
            stroke(tip(-.028f,0),tip(.018f,.11f*k),.03f*p.z,.022f*p.z,.056f,ink);
            stroke(tip(.018f,.11f*k),tip(-.138f,.207f*k),.022f*p.z,0,.056f,ink);
        }
        stroke(tip(.073f,.021f),tip(.164f,.043f),.028f*p.z,0,.056f,ink);
    }
    // A windswept pine on a low spit of land.
    disk({-1.727f,-.843f},{.83f,.113f},.057f,30,ink);
    const vec2 tree[]={{-2.16f,-.876f},{-2.04f,-.516f},{-2.08f,-.238f},
                       {-1.726f,.043f},{-1.668f,.433f},{-1.41f,.696f}};
    for(int i=0;i<5;i++)stroke(tree[i],tree[i+1],.066f-i*.01f,.057f-i*.01f,.061f,ink);
    int index=0;
    for(vec2 a:{vec2(-2.412f,.072f),vec2(-1.253f,.219f),vec2(-1.98f,.493f),vec2(-1.421f,.647f)}){
        vec2 branch=tree[2+index];
        stroke(branch,a,.031f,.016f,.061f,ink);
        float crown=index==3?.339f:.278f;
        for(int j=0;j<5;j++){
            vec2 q=a+vec2((j-2)*.341f*crown,.039f+.046f*sinf(j*4.37f+index));
            disk(q,{crown*.38f,.069f},.065f,9,ink);
            stroke(q-vec2(.069f,.048f),q+vec2(.071f,.067f),.007f,.002f,.068f,gilt);
        }
        index++;
    }
    w.box({2.159f,.686f,.047f},{.202f,.208f,.031f},shadowRed,Lacquer);
    w.sign({2.159f,.687f,.067f},vec2(.164f),7,gilt);
    for(int i=-2;i<=2;i++)w.box({.911f*i,0,.079f},{.019f,2.13f,.019f},brass,Gold);
    w.barrier({0,0,.035f},{5.983f,2.453f,.126f});
    // Paper lanterns are tucked under the lintel above the passage.
    // Their openings face the silk. The apron and sky remain unoccluded.
    for(float x:{-1.64f,0.f,1.64f}){
        vec3 p{x,1.119f,.789f};
        w.box(p+up(.068f),{.846f,.069f,.349f},wood,Wood);
        w.box(p,{.765f,.127f,.275f},rgb(0xffcb7a),Glow);
        w.box(p+dz(.152f),{.821f,.151f,.044f},vermilion,Lacquer);
        w.box(p+dz(.177f)-up(.048f),{.803f,.019f,.018f},brass,Gold);
        for(int i=-3;i<=3;i++)w.box(p+dx(i*.128f)-up(.069f),{.024f,.024f,.293f},wood,Wood);
        w.light(p-up(.114f)-dz(.086f),.689f);
    }
}
void boards(World& w,float width,float from,float to){
    int count=int(std::ceil((to-from)/.236f));
    float depth=(to-from)/count;
    w.box({0,level-.119f,(from+to)*.5f},{width,.161f,to-from},wood,Wood);
    for(int i=0;i<count;i++){
        vec3 tone=rgb(0x976040)*(.943f+.067f*sinf(i*4.18f+to));
        w.box({0,level-.02f,from+(i+.5f)*depth},{width,.04f,depth-.002f},tone,Wood);
    }
}
#include "pagodas.inl"
} // namespace

void World::riverLanding(bool theatre){
    const char* name=theatre?"醉月楼 · 戏台":"云水居 · 望河台";
    float front=theatre?3.287f:2.287f;
    float width=2*(sideX+.5f*span);
    deck({0,level,(back+stairEnd)*.5f},width,stairEnd-back,name);
    deck({0,level,(front+stairEnd)*.5f},half*2,front-stairEnd,name);
    boards(*this,width,back,stairEnd);
    boards(*this,half*2,stairEnd,front);
    tower::build(*this,theatre);
    box({0,level-.268f,(front+.07f)*.5f},{half*2,.223f,front-.07f},slate,Rock);
    for(float s:{-1.f,1.f}){
        // Wide stone stairs on BOTH banks. The two 14-riser runs meet one
        // continuous floor. A visitor can also use the stage as a crossing.
        vec3 lower{s*sideX,lane,stairEnd+run},upper{s*sideX,level,stairEnd};
        stairs(lower,upper,span,risers,name,Rock);
        for(float edge:{-.5f,.5f}){
            vec3 off=dx(s*span*edge);
            rail(*this,lower+off+up(.104f),upper+off,20,false);
            beam(lower+off+up(.059f),upper+off-up(.06f),.082f,slate,Rock,true);
        }
        vec3 corner{s*width*.5f,level,stairEnd};
        rail(*this,{corner.x,level,back},corner,8,false);
        rail(*this,{s*(half-.038f),level,stairEnd},{s*(half-.038f),level,front-.055f},8,true);
        // Columns bear the overhang either side of the navigable water.
        for(float x:{3.04f,4.19f}){
            vec3 base{s*x,0,front-.195f};
            beam(base,base+up(level-.22f),.138f,wood,Wood);
            faceBarrier(base+up((level-.22f)*.5f),{.276f,level-.22f,.276f});
            land::brace(*this,base+up(1.976f),base+up(3.079f)-dz(1.13f),.073f,wood);
            box(base+up(2.891f),{.426f,.322f,.424f},slate,Rock);
        }
        if(!theatre){
            vec3 seat{s*3.567f,level,1.553f};
            box(seat+up(.452f),{.43f,.093f,1.04f},vermilion,Lacquer);
            for(float k:{-1.f,1.f})box(seat+up(.205f)+dz(k*.353f),{.313f,.41f,.109f},wood,Wood);
            barrier(seat+up(.245f),{.434f,.498f,1.05f});
        }
    }
    float lip=front-.038f;
    rail(*this,{-half,level,lip},{half,level,lip},36,true);
    box({0,level-.217f,front},{2*half+.182f,.312f,.19f},shadowRed,Lacquer);
    for(float h:{-.107f,-.327f})box({0,level+h,front+.092f},{2*half+.18f,.045f,.032f},brass,Gold);
    box({0,level-.404f,front+.09f},{2.39f,.74f,.22f},wood,Wood);
    for(int k=0;k<3;k++)sign({(1-k)*.68f,level-.404f,front+.21f},vec2(.608f),theatre?34+k:22+k,brass);
    if(!theatre)return;
    // A second tiled roof frames the opera apron below the original tower.
    float z=front-.586f;
    roof({0,6.484f,1.914f},4.826f,1.945f,1.126f,1.46f,.454f);
    box({0,6.383f,1.71f},{8.462f,.152f,3.34f},wood,Wood);
    box({0,6.201f,z},{8.634f,.246f,.311f},vermilion,Lacquer);
    for(float side:{-1.f,1.f}){
        vec3 pillar{4.192f*side,level,z};
        barrier(pillar+up(1.53f),{.222f,3.06f,.222f});
        beam(pillar,pillar+up(3.076f),.111f,vermilion,Lacquer);
        for(float h:{.16f,.24f,2.528f,2.607f})beam(pillar+up(h),pillar+up(h+.046f),.126f,brass,Gold);
        beam(pillar+up(2.243f),pillar+up(2.86f)-dx(side*.883f),.101f,jade,Wood,true);
        for(float f:{.17f,.39f,.66f})box(pillar+up(2.728f+f*.4f),{f*1.29f,.117f,.51f+f},wood,Wood);
        lantern(pillar+vec3(side*.173f,2.864f,.652f),.823f,false,PlumSpray);
        theatreCurtain(*this,side,z+.136f);
    }
    for(int i=-20;i<=20;i++){
        float x=.195f*i;
        float fall=.132f+.157f*(1.f-sq(std::sin(x*PI/2.61f)));
        box({x,6.154f-fall*.5f,z+.129f},{.195f,fall,.078f},i%2?vermilion:shadowRed,Satin);
        box({x,6.154f-fall,z+.156f},{.195f,.041f,.036f},brass,Gold);
    }
    riverScreen(*this);
    stageDrum(*this,{-3.264f,level,1.283f});
    gong(*this,{3.288f,level,1.378f});
}
} // namespace zh
