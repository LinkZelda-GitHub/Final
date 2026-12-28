#include "world.hpp"
#include "terrain.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
const vec3 slate=rgb(0x465463), rock=rgb(0x949c9d), dark=rgb(0x56302b),
    whitewash=rgb(0xf2e7ce), gold=rgb(0xeeb760), red=rgb(0x9b3526);

void gardenLight(World& w,vec3 point){
    Frame local(w,point);
    w.box(up(.089f),{.263f,.187f,.266f},rock,Rock);
    w.barrier(up(.493f),{.289f,.986f,.289f});
    w.box(up(.357f),{.154f,.531f,.154f},dark,Wood);
    w.box(up(.561f),{.285f,.069f,.285f},dark,Wood);
    w.box(up(.726f),{.245f,.264f,.245f},rgb(0xffbc68),Glow);
    for(float k:{-1.f,1.f}){
        for(float j:{-1.f,1.f})
            w.box({k*.129f,.728f,j*.129f},{.029f,.299f,.029f},dark,Wood);
        w.box({k*.132f,.637f,0},{.019f,.026f,.266f},dark,Wood);
        w.box({0,.637f,k*.132f},{.266f,.026f,.019f},dark,Wood);
    }
    w.box(up(.869f),{.387f,.064f,.387f},slate,Trim);
    w.box(up(.966f),{.107f,.098f,.107f},gold,Metal);
    for(int i=0;i<4;i++){
        vec3 a=radial((i+.5f)*PI*.5f)*.264f,b=radial((i+1.5f)*PI*.5f)*.264f;
        w.panel(a+up(.9f),b+up(.9f),b*.242f+up(.987f),a*.242f+up(.987f),slate,Trim);
    }
    w.light(up(.729f),.604f);
}

// A small group of fluted garden stones, pierced by uneven crevices.
// The planting sits on the stones above the water, clear of the koi.
void rockGarden(World& w){
    auto rockery=[&](vec3 center,float width,float height,float tilt){
        w.barrier(center+up(height*.5f),{1.69f*width,height,1.72f*width});
        auto vertex=[&](int i,int j){
            const float radius[]={.937f,1,.782f,.817f,.476f,.093f};
            float a=i*2*PI/9,h=j*.2f;
            float r=radius[j]*(.872f+.146f*sinf(a*3+tilt)+.091f*cosf(a*2-j*1.35f));
            return center+(dx(tilt*.39f)+dz(-.27f))*h*width
                +radial(a+.161f*sinf(j*1.44f))*width*r+up(h*height+.057f*height*sinf(a*2+j*.43f));
        };
        for(int i=0;i<9;i++){
            for(int j=0;j<5;j++){
                vec3 tint=rock*(.613f+.042f*j+.073f*sinf(i*4.33f));
                w.panel(vertex(i,j),vertex(i,j+1),vertex(i+1,j+1),vertex(i+1,j),tint,Rock);
            }
            vec3 a=vertex(i,5),b=vertex(i+1,5),c=vertex(0,5);
            if(i>0&&i<8)w.panel(a,b,c,c,rock*.947f,Rock);
        }
    };
    rockery({1.184f,.234f,-1.811f},.309f,.909f,.738f);
    rockery({1.261f,.226f,-1.392f},.23f,.61f,-.81f);
    rockery({1.226f,.218f,-1.116f},.28f,.343f,-.34f);
    rockery({.929f,.23f,-1.962f},.171f,.437f,-.19f);
    for(int i=0;i<6;i++){
        vec3 p{1.248f+.205f*sinf(4.27f*i),.519f+.084f*i,-1.147f-.169f*i};
        w.oval(p,{.24f,.164f,.236f},rgb(0x548339),Leaves,i,Sprigs);
        w.oval(p+dx(.069f),{.197f,.336f,.247f},rgb(0x89a45c),Grass,i,Tuft);
    }
}
}

void World::waterGate(float z){
    Frame gate(*this,dz(z),z>0?PI:0.f);
    // The stream leaves town through a vaulted gate. A dark recess gives the arch depth.
    vec3 granite=rgb(0x787e80);
    auto lip=[](int i,float r,float depth){
        float a=i*PI/24;
        return vec3(-r*cosf(a),2.08f*sinf(a)*r/2.68f,depth);};
    for(int j=0;j<24;j++){
        auto a=lip(j,2.68f,0),b=lip(j+1,2.68f,0);
        panel(a,b,{b.x,3.18f,0},{a.x,3.18f,0},granite,Bricks);
        panel(a,a-dz(2.07f),b-dz(2.07f),b,slate*.54f,Bricks);
        panel(a+dz(.028f),b+dz(.028f),lip(j+1,3.035f,.028f),lip(j,3.035f,.028f),
              rock*rnd(.94f,1.19f),Rock);
        beam(a+dz(.043f),b+dz(.043f),.05f,rock,Rock,true);
        beam(a+dz(.044f),lip(j,3.035f,.044f),.011f,slate,Rock,true);
    }
    box({0,.91f,-2.14f},{5.55f,2.34f,.25f},rgb(0x101f21),Rock);
    box({0,3.19f,-.99f},{16.5f,.22f,2.18f},rock,Rock);
    // The projecting cornice continues beyond the stage on both sides.
    faceBarrier({0,3.19f,-.99f},{16.5f,.22f,2.18f});
    box({0,3.015f,.02f},{16.5f,.106f,.105f},slate,Rock);
    for(float s:{-1.f,1.f}){
        box({s*5.39f,1.39f,-1},{5.44f,3.58f,2},granite,Bricks);
        for(int k=0;k<4;k++){
            vec3 p(s*(3.64f+k*1.47f),lane-.208f,.5f);
            land::crown(*this,p,{.76f,.64f,1.06f},granite*rnd(.71f,1.2f),Rock,k);
            if(!k){
                // The first stone projects over the water. Keep the
                // narrower approach through the arch clear for swimmers.
                faceBarrier(p-up(.264f),{1.424f,.826f,1.16f});
                faceBarrier(p-up(.264f),{1.018f,.826f,1.917f});
            }
            oval(p+up(.57f),vec3(.93f,.5f,.83f),rgb(0x649357),Leaves,k,Sprigs);
        }
        for(int i=0;i<8;i++){
            vec3 p(s*(2.93f+i*.71f),2.61f,.21f);
            oval(p,vec3(.71f,.366f,.73f),rgb(0x79a84a),Leaves,i,Sprigs);
            for(int j=0;j<5;j++){
                vec3 q=p+dx(j*.137f);
                float h=rnd(.67f,1.94f);
                panel(q-dx(.16f),q+dx(.16f),q+dx(.13f)-up(h),q-dx(.13f)-up(h),rgb(0x82a84d),Foliage);
            }
        }
    }
    for(int i=-4;i<=4;i++){
        float x=i*1.72f;
        // The bay in line with the tower stair is an actual passage. Keep
        // the column rhythm along the front of the water gate unchanged.
        if(i!=-3){
            box({x,4.76f,-1.91f},{1.72f,3.01f,.26f},whitewash,Plaster);
            faceBarrier({x,4.76f,-1.91f},{1.72f,3.01f,.26f});
            if(z>0&&std::abs(i)<2)continue; // The painted silk screen fills these bays.
            box({x,4.78f,-1.76f},{1.32f,1.82f,.084f},dark,Wood);
            box({x,4.78f,-1.71f},{1.16f,1.67f,.06f},rgb(0xffce81),Window);
        }
        if(std::abs(i)>=2){
            // Keep the upper corridor and the centre of each stair clear.
            float offset=std::abs(i)==3?4.576f:std::abs(i)==4?6.338f:3.44f;
            vec3 post{std::copysign(offset,x),4.725f,.202f};
            beam(post-up(1.415f),post+up(1.415f),.105f,red,Wood);
            barrier(post,{.24f,2.83f,.24f});
        }
        if(std::abs(i)==4)lantern({x,5.98f,.18f},.91f);
        if(std::abs(i)==2)lantern({std::copysign(3.98f,x),5.98f,.18f},.702f);
    }
    box({0,6.034f,-.73f},{15.91f,.269f,2.1f},dark,Wood);
    faceBarrier({0,6.034f,-.73f},{15.91f,.269f,2.1f});
    roof({0,6.12f,-1.21f},8.68f,2.11f,1.7f,1.8f,.78f);
    const auto sequence=gen;
    riverLanding(z>0);
    gen=sequence;
}
void World::moonGate(vec3 p,float yaw){
    Frame gate(*this,p,yaw);
    // The west stair hall and east tea loft now expose both sides of
    // the gable. Narrow the whole gate, including its parapet and returns.
    if((p.x<0&&p.z>20)||(p.x>0&&p.z<20))frame=glm::scale(frame,vec3(.923f,1,1));
    constexpr float center=1.19f,radius=1.54f;
    constexpr int count=36;
    auto at=[](int i,float r,float z){
        float a=i*PI/count;
        return vec3(-cosf(a)*r,center+sinf(a)*r,z);
    };
    for(float side:{1.f,-1.f}){
        float z=side*.142f;
        for(int j=0;j<count;j++){
            vec3 a=at(j,radius,z),b=at(j+1,radius,z);
            panel(a,b,{b.x,3.26f,z},{a.x,3.26f,z},whitewash,Plaster);
            vec3 x=at(j,radius,z*1.14f),y=at(j+1,radius,z*1.14f);
            panel(x,y,at(j+1,radius+.23f,z*1.14f),at(j,radius+.23f,z*1.14f),slate*rnd(.95f,1.23f),Rock);
            if(side>0)panel(x,x-dz(.324f),y-dz(.324f),y,rock,Rock);
        }
        for(float s:{-1.f,1.f}){
            vec3 last(s*radius,center,z);
            for(int j=1;j<=13;j++){
                float y=center*(1-j/13.f);
                vec3 b(s*sqrtf(radius*radius-sq(y-center)),y,z);
                vec3 d=dx(s*radius);
                panel(last,b,d+up(b.y)+dx(s*.004f)+dz(z),d+up(last.y)+dx(s*.004f)+dz(z),whitewash,Plaster);
                panel(last+dz(.02f*side),b+dz(.02f*side),b+dx(.23f*s)+dz(.02f*side),
                      last+dx(.23f*s)+dz(.02f*side),slate,Rock);
                if(side>0)panel(last+dz(.02f),last-dz(.304f),b-dz(.304f),b+dz(.02f),rock,Rock);
                last=b;
            }
        }
        box({side*1.98f,1.63f,0},{.896f,3.26f,.28f},whitewash,Plaster);
        box({side*1.98f,.31f,0},{.915f,.62f,.34f},rock,Bricks);
        wall({side*1.88f,0,0},1.16f,.4f,0,3.33f);
        for(float s:{-1.f,1.f}){
            vec3 p{s*1.93f,3.126f,z*3.65f};
            beam({p.x,p.y,0},p+dz(.093f*side),.041f,dark,Wood,true);
            lantern(p,.82f);
        }
    }
    box({0,3.25f,0},{4.89f,.14f,.64f},dark,Wood);
    roof({0,3.33f,0},2.52f,.64f,.465f,.4f,.233f);
}
void World::courtyard(){
    // A recessed koi pond on the east back lane. Distinct landmarks guide a loop walk.
    Frame garden(*this,{15.33f,1,-6.45f});
    // Leave the interior open to a landing. The rim carries its own
    // collision and the floor is below the surface of the koi pond.
    box({0,.003f,0},{3.26f,.026f,5.24f},slate,Bricks);
    for(float s:{-1.f,1.f}){
        barrier({s*1.59f,.204f,0},{.252f,.405f,5.29f});
        barrier({0,.204f,s*2.55f},{2.85f,.405f,.256f});
    }
    box({0,.262f,0},{3.23f,.03f,5.22f},rgb(0x247873),Pool);
    rockGarden(*this);
    for(float s:{-1.f,1.f}){
        for(int i=-4;i<=4;i++){
            vec3 p(s*1.59f,.204f,i*.59f);
            box(p,{.252f,.405f,.57f},rock*rnd(.82f,1.06f),Rock);
            if(s<0&&i%2==0)oval(p+dx(.19f)+up(.037f),vec3(.169f,.422f,.23f),rgb(0x619545),Grass,i,Tuft);
        }
        for(int i=-2;i<=2;i++)box({i*.574f,.204f,s*2.55f},{.555f,.405f,.256f},rock,Rock);
        for(float j:{-1.f,1.f}){
            gardenLight(*this,{s*1.57f,.406f,j*2.54f});
        }
        for(int i=0;i<13;i++){
            vec3 p(s*rnd(.77f,1.3f),.29f+i*.001f,rnd(-2.1f,2.1f));
            float r=rnd(.085f,.24f);
            if(s>0&&p.z<-.851f)continue;
            lilyPad(p,r,i*2.38f+s,rgb(0x72a958)*(.92f+.14f*sinf(i*3.67f+s)));
            if(i%4==0){
                vec3 tip=p+up(.142f);
                beam(p,tip,.011f,rgb(0x72a958),WaterPlant);
                flower(tip,.187f,rgb(0xff9cae),true);
            }
        }
    }
}
}

