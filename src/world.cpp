#include "world.hpp"
#include "terrain.hpp"
#include "waterway.hpp"
#include "peak.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#ifdef ZH_ASSIMP
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#endif

namespace zh {
void Mesh::tri(Vertex a,Vertex b,Vertex c) {
    uint32_t i=uint32_t(v.size());
    v.insert(v.end(),{a,b,c});
    idx.insert(idx.end(),{i,i+1,i+2});
}
void Mesh::quad(Vertex a,Vertex b,Vertex c,Vertex d){
    uint32_t i=uint32_t(v.size());
    v.insert(v.end(),{a,b,c,d});
    idx.insert(idx.end(),{i,i+1,i+2,i,i+2,i+3});
}
Mesh roundedShape(Shape kind,int nx,int ny){
    Mesh m;
    vec4 white(1,1,1,0);
    auto v=[&](int x,int y){
        float u=float(x)/nx,t=float(y)/ny;
        vec3 d=radial(u*2*PI + (kind==Crown?.29f*(y%2):0));
        if(kind==Rod)return Vertex{d+up(t-.5f),d,{u,t},white};
        float a=(t-.5f)*PI,r=std::max(.0001f,cosf(a));
        vec3 n=d*r+up(sinf(a)),p=n;
        if(kind==Shade){
            // The shoulder is flatter than a sphere. Match the specular
            // highlight to the slope of the paper, including under the cap.
            p=d*powf(r,.71f)+up(sinf(a));
            n=glm::normalize(d*r+up(.71f*sinf(a)*powf(r,-.29f)));
        }
        if(kind==Fruit){
            // The stem sits in a shallow bowl. A derivative of the meridian
            // gives a continuous normal even where that slope reverses.
            float s=sinf(a),dimple=(s>0?.216f:-.139f)*expf(-17.f*r*r);
            float swell=1.f+.095f*s+.018f*cosf(10.f*PI*u)*(1.f-.5f*r);
            p=d*(r*swell)+up(s-dimple);
            float dr=-s*swell+.095f*r*r,dy=r*(1.f-34.f*s*dimple);
            n=glm::normalize(d*dy-up(dr));
        }
        if(kind==Crown)p*=.98f+.14f*sinf(n.x*14+n.y*7-n.z*13);
        return Vertex{p,n,{u,t},white};
    };
    // Share meridians across cells. Keep both copies of the UV seam and
    // separate the cap normals from the smooth side wall of each rod.
    for(int x=0;x<=nx;x++)for(int y=0;y<=ny;y++)m.v.push_back(v(x,y));
    for(int x=0;x<nx;x++)for(int y=0;y<ny;y++){
        uint32_t a=uint32_t(x*(ny+1)+y),b=a+ny+1;
        m.idx.insert(m.idx.end(),{a,a+1,b+1,a,b+1,b});
    }
    if(kind==Rod)for(int j:{0,1}){
        vec3 n=up(2*j-1.f);
        uint32_t center=uint32_t(m.v.size());
        m.v.push_back({up(j-.5f),n,{.5f,.5f},white});
        for(int x=0;x<=nx;x++){
            Vertex edge=v(x,j*ny);
            edge.n=n;
            m.v.push_back(edge);
            if(x==0)continue;
            uint32_t a=center+x,b=a+1;
            if(j==1)std::swap(a,b);
            m.idx.insert(m.idx.end(),{a,b,center});
        }
    }
    return m;
}
void World::makeShapes(){
    vec4 white(1,1,1,0);
    for(int i=0;i<6;i++){
        vec3 n(0),right(0);
        n[i%3]=i<3?1.f:-1.f;
        right[(i+1)%3]=1;
        if(i%3!=1)right=glm::cross(up(1),n);
        vec3 top=glm::cross(n,right);
        auto v=[&](float x,float y){
            return Vertex{n*.5f+right*(x-.5f)+top*(y-.5f),n,{x,y},white};};
        shapes[Box].quad(v(0,0),v(1,0),v(1,1),v(0,1));
    }
    for(Shape kind:{Rod,Ball,Shade,Crown,Fruit}){
        int nx=kind==Shade?24:kind==Crown?9:kind==Fruit?16:8;
        int ny=kind==Rod?1:kind==Shade?12:kind==Fruit?10:5;
        shapes[kind]=roundedShape(kind,nx,ny);
    }
    // The same leaf card cluster is instanced at different scales on each
    // twig. Shuffle the depths and the pitch to keep light gaps through it.
    for(int i=0;i<47;i++){
        float t=(i+.5f)/47.f,a=i*2.39996f;
        vec3 d=radial(a),l=radial(a+PI*.5f);
        float height=t*2-1;
        float r=sqrtf(1-height*height);
        vec3 n=d*r+up(height);
        vec3 p=n*rnd(.33f,1.22f)+l*.11f*sinf(i*.39f);
        vec3 length=glm::normalize(d+rnd(-.81f,.89f)*l+up(rnd(-.84f,1.26f)));
        vec3 side=glm::normalize(glm::cross(length,up(1))+up(rnd(-.93f,.91f)));
        vec3 u=side*rnd(.19f,.324f),v=length*rnd(.22f,.368f);
        n=glm::normalize(n+up(.41f)+side*.51f);
        shapes[Sprigs].quad({p-u-v,n,{0,0},white},{p+u-v,n,{1,0},white},
                            {p+u+v,n,{1,1},white},{p-u+v,n,{0,1},white});
    }
    // A narrow common root fits the joints of the riverside coping. The
    // tip bows away from the base, which stays fixed even in rain gusts.
    auto& grass=shapes[Tuft];
    for(int i=0;i<10;i++){
        float a=i*2.4f;
        vec3 d=radial(a),r=radial(a+PI*.5f)*rnd(.035f,.086f);
        vec3 spread=d*rnd(.02f,.6f);
        vec3 p=spread*.03f,e=spread*.76f+d*rnd(.35f,.7f)+up(rnd(.45f,1.05f));
        vec3 q=e*.38f+up(.214f);
        vec3 n=glm::normalize(up(.27f)-d),m=glm::normalize(up(1)-d*.71f);
        uint32_t start=uint32_t(grass.v.size());
        grass.v.insert(grass.v.end(),{{p-r*.21f,n,{0,0},white},{p+r*.21f,n,{1,0},white},
            {q-r*.47f,m,{0,.45f},white},{q+r*.47f,m,{1,.45f},white},
            {e,glm::normalize(up(1)-d*.08f),{.5f,1},white}});
        for(uint32_t j:{0,1,3,0,3,2,2,3,4})grass.idx.push_back(start+j);
    }
    // One short bamboo branch in local axes. Alternate the blade rolls
    // along the stem so that the spray stays legible when seen edge-on.
    auto& bamboo=shapes[BambooSpray];
    auto blade=[&](vec3 p,vec3 n,float u,float v){return Vertex{p,glm::normalize(n),{u,v},white};};
    vec3 tip=up(.71f),out=dz(1);
    bamboo.quad(blade(-dx(.012f),out,0,0),blade(dx(.012f),out,1,0),
                blade(tip+dx(.006f),out,1,1),blade(tip-dx(.006f),out,0,1));
    for(int k=0;k<7;k++){
        float sign=k%2?1.f:-1.f;
        vec3 root=up(.063f+.107f*k);
        vec3 end=root+vec3(k==6?-.087f:sign*(.84f-.084f*k),.324f+.072f*sinf(k*1.7f),
                           .38f*sinf(k*4.13f)-.18f);
        vec3 normal=glm::normalize(vec3(.491f*cosf(k*2.173f),.14f,1.f));
        vec3 side=glm::normalize(glm::cross(end-root,normal))*.108f;
        vec3 a=glm::mix(root,end,.32f)+dz(.091f),b=glm::mix(root,end,.65f)+dz(.104f);
        uint32_t base=uint32_t(bamboo.v.size());
        auto emit=[&](vec3 p,float u,float v){
            bamboo.v.push_back(blade(p,normal+side*(u-.5f)*6.f+up((v-.5f)*.61f),u,v));
        };
        emit(root,.5f,0);emit(a-side,0,.32f);emit(a+side,1,.32f);
        emit(b-side*.78f,0,.65f);emit(b+side*.78f,1,.65f);emit(end,.5f,1);
        for(uint32_t i:{0,2,1,1,2,4,1,4,3,3,4,5})bamboo.idx.push_back(base+i);
    }
    // A cupped double corolla for the ceramic planters. Each petal is a
    // small curved sheet. The raised central disk has its own pollen tint.
    auto& flower=shapes[FlowerHead];
    for(int k=0;k<13;k++){
        bool inner=k>=8;
        float angle=inner?(k-8)*2*PI/5+.39f:k*PI*.25f;
        vec3 along=radial(angle),across=radial(angle+PI*.5f);
        float r=(inner?.584f:.986f)+.064f*sinf(k*3.947f);
        float lift=(inner?.452f:.261f)+.136f*sinf(k*1.719f);
        auto point=[&](float u,float t){
            float width=(.061f+.384f*sinf(PI*t*.94f))*(inner?.73f:1.f);
            float rise=.047f+lift*t+.117f*sinf(t*PI)-.106f*t*t*t;
            rise+=width*u*u*.254f+.041f*u*sinf(k*2.164f);
            return along*(.056f+r*t)+across*(u*width)+up(rise);
        };
        uint32_t first=uint32_t(flower.v.size());
        for(int j=0;j<=4;j++)for(int i=0;i<=2;i++){
            float t=j*.25f,u=i-1.f;
            vec3 du=point(u+.005f,t)-point(u-.005f,t);
            vec3 dt=point(u,t+.005f)-point(u,t-.005f);
            flower.v.push_back(blade(point(u,t),glm::cross(du,dt),.5f*i,t));
            if(j==4||i==2)continue;
            uint32_t a=first+j*3+i;
            flower.idx.insert(flower.idx.end(),{a,a+1,a+4,a,a+4,a+3});
        }
    }
    for(int i=0;i<12;i++){
        auto edge=[&](int j){
            vec3 n=radial(j*PI/6.f);
            return Vertex{n*.277f+up(.173f),glm::normalize(n+up(.62f)),{2,0},vec4(rgb(0xec8d1e),0)};
        };
        flower.tri(edge(i+1),edge(i),{up(.348f),up(1),{2,1},vec4(rgb(0xffdb54),0)});
    }
}
Block& World::block(vec3 p){
    return blocks[{int(floorf(p.x/18)),int(floorf(p.z/18))}];
}
void World::add(Shape kind,mat4 m,vec3 col,Surface s,int print){
    m=frame*m;
    block(vec3(m[3])).items[kind].push_back({m,vec4(col,float(s+motion)),vec4(hook,float(print))});
}
void World::box(vec3 p,vec3 size,vec3 col,Surface s,float angle){
    add(Box,glm::scale(translate(p)*turn(angle),size),col,s);
}
void World::oval(vec3 p,vec3 r,vec3 col,Surface s,float angle,Shape shape){
    add(shape,glm::scale(translate(p)*turn(angle),r),col,s);
}
static mat4 beamModel(vec3 a,vec3 b,float width){
    vec3 d=b-a,n=glm::normalize(d);
    vec3 u=glm::normalize(glm::cross(std::abs(n.z)<.98f?dz(1):dx(1),n));
    vec3 v=glm::cross(u,n);
    return mat4(vec4(u*width,0),vec4(d,0),vec4(v*width,0),vec4((a+b)*.5f,1));
}
void World::beam(vec3 a,vec3 b,float r,vec3 col,Surface s,bool square){
    if(glm::dot(b-a,b-a)<.0000001f)return;
    add(square?Box:Rod,beamModel(a,b,square?2*r:r),col,s);
}
// An inclined square beam can expose two upper faces and an end.
// Project the actual box after both roof and pavilion rotations.
void World::roofBeam(vec3 a,vec3 b,float r,vec3 colour,Surface material){
    if(glm::dot(b-a,b-a)<.0000001f)return;
    mat4 m=beamModel(a,b,2*r);
    add(Box,m,colour,material);
    m=frame*m;
    for(int i=0;i<3;i++){
        if(std::abs(m[i].y)<.00001f)continue;
        vec3 p=vec3(m[3])+vec3(m[i])*std::copysign(.5f,m[i].y);
        vec3 u=vec3(m[(i+1)%3])*.5f,v=vec3(m[(i+2)%3])*.5f;
        roofQuad(p-u-v,p+u-v,p+u+v,p-u+v);
    }
}
void World::branch(vec3 a,vec3 b,float ra,float rb,vec3 col,Surface s,int sides){
    if(glm::length(b-a)<.0001f)return;
    vec3 n=glm::normalize(b-a),u=glm::normalize(glm::cross(std::abs(n.z)<.98f?dz(1):dx(1),n)),v=glm::cross(u,n);
    auto r=[&](int i){float t=i*PI*2/sides;return cosf(t)*u+sinf(t)*v;};
    for(int i=0;i<sides;i++){
        vec3 x=r(i),y=r(i+1);
        panel(a+x*ra,b+x*rb,b+y*rb,a+y*ra,col,s);
    }
}
void World::roofQuad(vec3 a,vec3 b,vec3 c,vec3 d){
    // Keep the same diagonal as Mesh::quad. Vertical fascias do not
    // provide support, steep hip roofs and curled corners do.
    auto facet=[&](vec3 i,vec3 j,vec3 k){
        vec2 u{j.x-i.x,j.z-i.z},v{k.x-i.x,k.z-i.z};
        float det=u.x*v.y-u.y*v.x;
        if(std::abs(det)>.00001f)
            tiles.push_back({{i.x,i.z},u,v,{i.y,j.y-i.y,k.y-i.y},1.f/det});
    };
    facet(a,b,c);facet(a,c,d);
}
void World::panel(vec3 a,vec3 b,vec3 c,vec3 d,vec3 col,Surface s,vec2 uv,vec2 offset,bool support){
    a=pos(a);b=pos(b);c=pos(c);d=pos(d);
    vec3 n=glm::cross(c-a,d-b);
    if(glm::dot(n,n)<1.e-14f)return;
    n=glm::normalize(n);
    vec4 k(col,float(s+motion));
    Vertex x{a,n,offset,k,hook},y{b,n,offset+vec2(uv.x,0),k,hook};
    Vertex z{c,n,uv+offset,k,hook},q{d,n,offset+vec2(0,uv.y),k,hook};
    if(s==Tile&&support)roofQuad(a,b,c,d);
    if(s==Spring&&support&&std::abs(n.y)>.55f){
        land::store(springs,a,b,c);
        land::store(springs,a,c,d);
    }
    auto& mesh=block((a+c)*.5f).mesh;
    // Petals, awning tips and triangular gables repeat an end point.
    // Do not upload the zero-area half of these panels.
    if(a==d||c==d)mesh.tri(x,y,z);
    else if(a==b||b==c)mesh.tri(x,z,q);
    else mesh.quad(x,y,z,q);
}
void World::wall(vec3 p,float x,float z,float angle,float height){
    p=pos(p);
    vec3 n=vec3(frame*vec4(radial(-angle),0));
    // Wall dimensions are already in metres. A scaled drawing frame must
    // not change the rotation or the distance to the collision face.
    vec2 axis=glm::normalize(vec2(n.x,n.z));
    walls.push_back({{p.x,p.z},{x*.5f,z*.5f},axis.x,-axis.y,height});
}
void World::light(vec3 p,float size){ lights.push_back({pos(p),size,hook}); }

static const vec3 beamRed=rgb(0x783d30),dark=rgb(0x432d2b),oak=rgb(0x965837),
    gold=rgb(0xf0b351),ceramic=rgb(0x435666);

void World::lantern(vec3 hook,float s,bool yellow,int print){
    this->hook=pos(hook);
    Frame local(*this,hook);
    frame=glm::scale(frame,vec3(s));
    vec3 p=up(-.55f);
    vec2 radii=land::shadeRadii(yellow,print);
    float r=radii.x,h=radii.y;
    beam(up(0),p+up(h+.029f),.011f,dark);
    float seed=std::sin(glm::dot(this->hook,vec3(1.63f,7.85f,-1.34f)));
    vec3 red=yellow?rgb(0xffbb55):rgb(0xef4027);
    vec3 cord=yellow?rgb(0xac3421):rgb(0xb22116);
    add(Shade,glm::scale(translate(p)*turn(seed*.23f),vec3(r,h,r)),
        red*(.979f+.041f*seed),Lantern,print);
    for(float sign:{-1.f,1.f}){
        vec3 cap=p+up((h-.014f)*sign);
        float ring=r*.474f;
        beam(cap-up(.034f),cap+up(.034f),ring,dark,Lacquer);
        beam(cap-up(.008f),cap+up(.008f),ring+.0064f,gold*.91f,Gold);
        branch(cap+up(.029f*sign),cap+up(.057f*sign),ring*.956f,ring*.43f,dark*.91f,Wood,12);
        beam(cap+up(.054f*sign),cap+up(.067f*sign),ring*.43f,gold,Gold);
    }
    vec3 knot=p-up(h+.118f);
    beam(knot+up(.074f),knot-up(.085f),.011f,cord,Cloth);
    oval(knot,vec3(.031f,.036f,.031f),gold*.876f,Lacquer);
    // Two crossed four-lobed cord loops wrap the metal bead.
    for(int k=0;k<2;k++){
        vec3 across=radial(k*PI*.5f+.37f);
        auto loop=[&](int j,float r){
            float a=j*PI/10;
            float width=r+.016f*cosf(a*4);
            return knot+across*(width*cosf(a))+up(width*1.2f*sinf(a));
        };
        for(int j=0;j<20;j++)
            panel(loop(j,.033f),loop(j,.046f),loop(j+1,.046f),loop(j+1,.033f),cord,Cloth);
    }
    vec3 tie=knot-up(.086f);
    beam(tie+up(.014f),tie-up(.019f),.03f,gold*.89f,Gold);
    // Fifteen groups of silk threads. The common hinge and the per-strand
    // phase are also used in the reflection and shadow vertex paths.
    for(int i=0;i<15;i++){
        float a=i*2.39996f+.29f*seed;
        float length=.185f+.028f*cosf(5.51f*i)+.018f*seed;
        vec3 hue=cord*(.974f+.24f*sinf(a*4.51f));
        vec3 lateral=radial(a+PI*.5f)*.011f;
        auto silk=[&](float u){
            return tie-up(.012f+length*u)+radial(a)*(.018f+.018f*u*u+.012f*sinf(i*3.47f)*u);
        };
        for(int j=0;j<3;j++){
            vec3 x=silk(j/3.f),y=silk((j+1)/3.f);
            panel(x-lateral,x+lateral,y+lateral,y-lateral,hue,SilkFringe,{1,1.f/3},{float(i),j/3.f});
        }
    }
    light(p,s);
    this->hook=vec3(0);
}
void World::sign(vec3 p,vec2 size,int id,vec3 col,float angle){
    Frame local(*this,p,angle);
    vec3 a=dx(size.x*.5f),b=up(size.y*.5f);
    vec2 origin(id%8,id/8);
    panel(-a-b,a-b,a+b,b-a,col,Sign,{1,1},origin);
}

// A curved Chinese hip roof is four ruled surfaces sharing raised corner ridges.
void World::roof(vec3 base,float w,float d,float h,float hip,float curl){
    Frame local(*this,base);
    vec3 slate=ceramic*rnd(.82f,1.12f);
    int nx=12,ny=5;
    for(int side=0;side<4;side++){
        bool ends=side%2;
        float a=ends?d:w,b=ends?w:d;
        Frame plane(*this,vec3(0),side*PI*.5f);
        auto pt=[&](int i,int j){
            float x=float(i)*2/nx-1,t=float(j)/ny;
            float lift=curl*(1-.74f*t)*powf(std::abs(x),4.f);
            if(ends)lift=glm::mix(lift,.26f*curl,t*t*t);
            return vec3{x*(ends?a*(1-t):a-hip*t),lift+h*t*(.53f+.47f*t),
                        b-t*(ends?hip:b)};
        };
        for(int i=0;i<nx;i++){
            for(int j=0;j<ny;j++){
                vec2 uv(a*2/nx,b/ny);
                panel(pt(i,j),pt(i+1,j),pt(i+1,j+1),pt(i,j+1),slate,Tile,uv,uv*vec2(i,j));
            }
            vec3 p=pt(i,0),q=pt(i+1,0);
            panel(p-up(.18f),q-up(.18f),q,p,beamRed,Wood);
            beam(p-up(.14f),q-up(.14f),.035f,oak,Wood,true);
            roofBeam(p,q,.056f,slate*1.3f);
            // The opposite side ends at this same ridge.
            if(side==0)roofBeam(pt(i,ny),pt(i+1,ny),.088f,slate*1.18f);
        }
        for(int j=0;j<ny;j++)roofBeam(pt(0,j),pt(0,j+1),.084f,slate*1.23f);
        vec3 tip=pt(0,0);
        roofBeam(tip,tip+vec3(-.14f,.17f,.14f),.074f,slate*1.25f);
        oval(tip+vec3(-.14f,.21f,.14f),vec3(.068f,.1f,.068f),slate*1.36f,Trim);
    }
    for(float x:{w-hip,hip-w}){
        vec3 p(x,h+curl*.26f,0);
        roofBeam(p,p+vec3(x>0?.2f:-.2f,.24f,0),.11f,ceramic);
    }
}


void World::pavilion(vec3 origin){
    Frame local(*this,origin,PI*.25f);
    constexpr float w=2.32f;
    box({0,.12f,0},{2*w+.24f,.24f,2*w+.24f},ceramic,Rock);
    // Register the approaches and the columns in the same rotated frame.
    const char* name=origin.x<0?"听涛亭":"栖霞亭";
    deck({0,.24f,0},2*w+.24f,2*w+.24f,name);
    for(int k=0;k<4;k++){
        Frame entry(*this,vec3(0),k*PI*.5f);
        stairs({0,0,w+.83f},{0,.24f,w+.12f},2.86f,2,name,Rock);
        for(float side:{-1.f,1.f}){
            vec3 p{side*1.478f,.118f,w+.457f};
            box(p,{.096f,.236f,.684f},rgb(0x868579),Rock);
            barrier(p,{.096f,.24f,.684f});
            barrier({side*1.95f,.12f,w+.097f},{.98f,.24f,.064f});
            box({side*1.89f,.171f,w+.118f},{.69f,.044f,.023f},rgb(0xbdb39a),Trim);
        }
    }
    for(int j=0;j<4;j++){
        Frame face(*this,vec3(0),j*PI*.5f);
        beam({-w,0,w},{-w,2.82f,w},.105f,beamRed,Lacquer);
        vec3 lintel{0,2.69f,w},size{w*2+.3f,.23f,.23f};
        box(lintel,size,beamRed,Lacquer);
        faceBarrier(lintel,size);
        box({0,2.65f,w+.14f},{w*2+.3f,.04f,.052f},gold,Gold);
        wall({-w,0,w},.26f,.26f,0,2.76f);
        land::hangingLamp(*this,{-w-.14f,2.8f,w+.19f},.79f);
    }
    roof({0,2.76f,0},w+1,w+1,2.04f,w+.89f,.83f);
    constexpr float h=3.02f+1.92f;
    beam(up(h),up(h+2.34f),.063f,gold,Gold);
    faceBarrier(up(h+1.17f),{.126f,2.34f,.126f});
    for(int i=0;i<6;i++)land::finial(*this,up(h+.26f*i),.39f-.045f*i,.135f,gold);
    land::finial(*this,up(h+2.09f),.14f,.31f,gold);
}
// A carved stone bud or a turned hardwood finial. Lay out the grooves along
// the meridians and connect the rings with a continuous normal field.
static void balusterHead(World& w,vec3 foot,bool stone){
    w.box(foot+up(1.014f),{.218f,.047f,.218f},stone?rgb(0xb7b4a9):rgb(0x613732),stone?Rock:Wood);
    const vec2 profile[]={{.097f,1.029f},{.097f,1.052f},{.071f,1.068f},
        {.081f,1.084f},{.111f,1.124f},{.116f,1.157f},{.108f,1.189f},
        {.079f,1.213f},{.045f,1.238f},{.021f,1.261f},{0,1.278f}};
    int last=int(std::size(profile))-1,cols=stone?24:16;
    auto& m=w.block(w.pos(foot)).mesh;
    uint32_t begin=uint32_t(m.v.size());
    for(int j=0;j<=last;j++)for(int i=0;i<cols;i++){
        float a=2*PI*i/cols;
        vec2 v=profile[j],d=profile[std::min(j+1,last)]-profile[std::max(j-1,0)];
        float phase=a*8.f+.37f*j;
        float detail=j<3||j>8?0.f:stone?.093f:.018f;
        vec3 forward=radial(a);
        vec3 p=foot+up(v.y)+forward*(v.x*(1+detail*cosf(phase)));
        vec3 n=glm::normalize((forward+radial(a+PI*.5f)*(8*detail*sinf(phase)))*d.y-up(d.x));
        if(j==last)n=up(1);
        vec3 pigment=stone?rgb(0xbdb9ab):rgb(0x572921);
        pigment*=.955f+detail*cosf(phase);
        m.v.push_back({w.pos(p),glm::normalize(glm::mat3(w.frame)*n),{float(i)/cols,float(j)/last},
                       vec4(pigment,float(stone?Rock:Lacquer))});
        if(j==last)continue;
        uint32_t a0=begin+j*cols+i,a1=begin+j*cols+(i+1)%cols;
        m.idx.insert(m.idx.end(),{a0,a0+cols,a1});
        if(j+1<last)m.idx.insert(m.idx.end(),{a1,a0+cols,a1+cols});
    }
    if(!stone){
        w.beam(foot+up(1.064f),foot+up(1.083f),.086f,rgb(0xc09650),Gold);
        w.beam(foot+up(1.239f),foot+up(1.248f),.046f,rgb(0xc09650),Gold);
    }
}

// Place each inscription in its own local outward-facing frame. This
// preserves the reading order from both directions and in the river.
static void bridgeName(World& w,float z,float halfWidth){
    for(float s:{-1.f,1.f}){
        bool stone=z==0,covered=z<0;
        vec3 center=covered?vec3(s*5.28f,4.517f,0):
                    vec3(0,stone?2.674f:1.706f,s*(halfWidth+.113f));
        Frame plaque(w,center,covered?PI*.5f*s:s<0?PI:0.f);
        vec3 base=stone?rgb(0xc8c1b6):rgb(0x392421);
        vec3 trim=stone?rgb(0xa6a193):rgb(0xb29158);
        Surface casing=stone?Rock:Wood,edge=stone?Rock:Gold;
        if(covered)w.box({0,.292f,0},{2*halfWidth+.18f,.156f,.179f},beamRed,Wood);
        w.box(vec3(0),{1.372f,.426f,.142f},base,casing);
        for(float dir:{-1.f,1.f}){
            w.box({0,.193f*dir,.084f},{1.387f,.039f,.044f},trim,edge);
            w.box({.662f*dir,0,.084f},{.045f,.366f,.044f},trim,edge);
            if(covered)w.beam({dir*.49f,.171f,0},{dir*.49f,.353f,0},.031f,dark,Wood,true);
        }
        if(stone){
            // A carved sunk panel at the keystone. The shader shades both
            // lips of each chisel cut with the current sun and sky.
            vec3 x=dx(.646f),y=up(.179f),p=dz(.074f);
            w.panel(p-x-y,p+x-y,p+x+y,p-x+y,base,Tablet);
        }else{
            for(int i=0;i<3;i++)
                w.sign({.355f*(1-i),0,.078f},vec2(.315f),(covered?46:43)+i,rgb(0xf3d7a4));
        }
    }
}
void World::bridge(float z){
    Frame local(*this,dz(z));
    float w=bridgeWidth(z);
    bool stone=z==0;
    vec3 side=stone?rgb(0xadaba0):beamRed;
    Surface mat=stone?Rock:Wood;
    int count=stone?32:26;
    auto at=[&](int i,int s){
        float x=(i*2.f/count-1)*reach;
        return vec3{x,bridgeHeight(x,z),s*w};
    };
    auto arch=[&](vec3 p){
        p.y=-.43f+2.66f*sqrtf(std::max(0.f,1-sq(p.x/3.77f)));
        return p;
    };
    for(int i=0;i<count;i++){
        auto a=at(i,1),b=at(i+1,1),c=at(i+1,-1),d=at(i,-1);
        vec3 col=(stone?rgb(0xc7beac):oak)*rnd(.91f,1.09f);
        panel(a,b,c,d,col,mat);
        beam(a+up(.002f),d+up(.002f),.009f,stone?side*.64f:dark,mat,true);
        if(stone){
            auto x=arch(a),y=arch(b);
            panel(arch(d),arch(c),y,x,side*.67f,Bricks);
        }else{
            panel(d-up(.18f),c-up(.18f),b-up(.18f),a-up(.18f),dark,Wood);
        }
        for(int s:{-1,1}){
            auto x=at(i,s),y=at(i+1,s);
            if(stone){
                auto r=arch(x),t=arch(y);
                panel(r,t,y,x,rgb(0x94938a),Bricks);
                vec3 bias=dz(.043f*s);
                panel(r+bias,t+bias,t+bias+up(.33f),r+bias+up(.33f),col,Rock);
                beam(r+bias+up(.35f),t+bias+up(.35f),.049f,side,Rock,true);
                beam(r+bias,r+bias+up(.34f),.009f,side*.46f,Rock,true);
            }else panel(x-up(.24f),y-up(.24f),y,x,side,mat);
            beam(x,y,stone?.094f:.124f,stone?side*1.2f:dark,mat,true);
            beam(x+up(.83f),y+up(.83f),.059f,stone?side*1.19f:beamRed,stone?Rock:Lacquer,true);
            beam(x+up(.25f),y+up(.25f),.052f,side,mat,true);
            // Each arched bay has its own handrail height and wider posts.
            // Keep these contact faces in the very same frame as the stone.
            barrier((x+y)*.5f+up(.45f),{y.x-x.x,.93f+std::abs(y.y-x.y),.118f});
            if(i%2==0){
                vec3 p=x;
                bool big=i%4==0;
                float r=big?.112f:.059f;
                box(p+up(.46f),vec3(2*r,big?1.06f:.8f,2*r),side,mat);
                if(big){
                    barrier(p+up(.64f),{.27f,1.28f,.27f});
                    box(p+up(.96f),{.265f,.085f,.27f},stone?side*1.2f:rgb(0xc89b59),stone?Rock:Gold);
                    box(p+up(.143f),{.248f,.088f,.248f},side*.94f,mat);
                    balusterHead(*this,p,stone);
                    for(float k:{-1.f,1.f}){
                        // Traditional square escutcheon with a central stud.
                        if(!stone){
                            box(p+vec3(0,.595f,k*.114f),{.127f,.178f,.009f},rgb(0xa17647),Metal);
                            oval(p+vec3(0,.595f,k*.122f),vec3(.041f,.041f,.013f),rgb(0xe6b565),Gold);
                        }else{
                            box(p+vec3(0,.544f,k*.117f),{.124f,.37f,.023f},side*.91f,Rock);
                            box(p+vec3(0,.544f,k*.131f),{.082f,.328f,.013f},side*1.16f,Rock);
                        }
                    }
                }
            }
            // Leave a navigable bay between the two outer trestles.
            if(!stone&&i%5==3&&std::abs(x.x)>1.f){
                beam(x-up(.053f),{x.x,-.4f,x.z},.12f,dark,Wood,true);
                faceBarrier({x.x,(x.y-.53f)*.5f,x.z},{.24f,x.y+.27f,.24f});
                land::brace(*this,x-up(.14f),x+vec3(std::copysign(.73f,x.x),-.97f,0),.057f,dark);
            }
        }
    }
    bridgeName(*this,z,w);
    for(float x:{-reach,reach})for(float s:{-1.f,1.f}){
        vec3 p(x,1.f,s*w);
        barrier(p+up(.615f),{.39f,1.23f,.39f});
        box(p+up(.59f),{.28f,1.18f,.28f},side,mat);
        box(p+up(1.18f),{.39f,.1f,.39f},stone?side*1.14f:dark,mat);
        if(z>=0){
            beam(p+up(1.22f),p+up(3.41f),.074f,dark,Wood,true);
            // A landing on the bridge end post must also sweep the taller
            // lamp pole, its projecting arm, and the brass finial.
            faceBarrier(p+up(2.315f),{.148f,2.19f,.148f});
            faceBarrier(p+up(3.12f),{.122f,.12f,1.32f});
            faceBarrier(p+up(3.39f),{.24f,.105f,.24f});
            box(p+up(3.12f),{.122f,.12f,1.32f},dark,Wood);
            box(p+up(3.39f),{.24f,.105f,.24f},gold,Gold);
            land::hangingLamp(*this,p+up(3.1f)+dz(s*.52f),1.06f,false,stone?MoonMark:17);
        }
    }
    if(z<0){
        for(int i=-2;i<=2;i++)for(float s:{-1.f,1.f}){
            vec3 p(i*2.64f,0,s*w);
            barrier(p+up(2.965f),{.214f,3.93f,.214f});
            // Seat the roof posts in the varying bridge deck. A common
            // street-height base used to protrude into the bay underneath.
            beam(p+up(bridgeHeight(p.x,z)-.106f),p+up(4.93f),.107f,beamRed,Wood);
            beam(p+up(4.87f),p+vec3(.68f,4.91f,0),.088f,oak,Wood,true);
            vec3 crook=p+vec3(.18f,4.758f,.37f*s);
            beam(crook-dz(.423f*s),crook+dz(.107f*s),.043f,oak,Wood,true);
            beam(p+up(4.384f),crook-dz(.125f*s),.035f,dark,Wood,true);
            beam(crook-up(.067f),crook,.026f,gold,Gold);
            land::hangingLamp(*this,p+vec3(.18f,4.7f,.37f*s),.85f,false,LotusMark);
        }
        for(float s:{-1.f,1.f}){
            vec3 p{0,4.81f,s*w},size{11.38f,.22f,.19f};
            box(p,size,beamRed,Wood);
            faceBarrier(p,size);
        }
        roof({0,4.95f,0},6.13f,w+.85f,1.43f,1.56f,.52f);
        roof({0,5.83f,0},2.19f,2.18f,1.56f,2.04f,.69f);
    }
}
void World::modelAt(const std::string& file,vec3 base,float height,float yaw){
#ifdef ZH_ASSIMP
    Assimp::Importer reader;
    auto scene=reader.ReadFile(file,aiProcess_Triangulate|aiProcess_PreTransformVertices|
                                aiProcess_GenSmoothNormals|aiProcess_SortByPType|aiProcess_ValidateDataStructure);
    if(!scene||!scene->HasMeshes()) throw std::runtime_error(file+" "+reader.GetErrorString());
    auto toV=[](aiVector3D v){return vec3(v.x,v.y,v.z);};
    vec3 lo(1.e30f),hi(-1.e30f);
    for(unsigned i=0;i<scene->mNumMeshes;i++){
        auto m=scene->mMeshes[i];
        for(unsigned j=0;j<m->mNumVertices;j++){
            lo=glm::min(lo,toV(m->mVertices[j]));hi=glm::max(hi,toV(m->mVertices[j]));
        }
    }
    if(hi.y-lo.y<.00001f)throw std::runtime_error("Model has no vertical extent");
    Frame local(*this,base,yaw);
    vec3 origin=(lo+hi)*.5f;origin.y=lo.y;
    for(unsigned i=0;i<scene->mNumMeshes;i++){
        auto m=scene->mMeshes[i];
        aiColor3D c(.73f,.71f,.65f);
        scene->mMaterials[m->mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE,c);
        auto vertex=[&](unsigned j){
            vec3 p=pos((toV(m->mVertices[j])-origin)*(height/(hi.y-lo.y)));
            vec3 n=glm::mat3(frame)*toV(m->mNormals[j]);
            vec2 uv=m->HasTextureCoords(0)?vec2(toV(m->mTextureCoords[0][j])):vec2(0);
            return Vertex{p,n,uv,{c.r,c.g,c.b,float(Rock)}};};
        for(unsigned j=0;j<m->mNumFaces;j++){
            auto& f=m->mFaces[j];
            if(f.mNumIndices!=3)continue;
            block(pos(vec3(0))).mesh.tri(vertex(f.mIndices[0]),vertex(f.mIndices[1]),vertex(f.mIndices[2]));
        }
    }
#else
    (void)file;(void)base;(void)height;(void)yaw;
    throw std::runtime_error("This build has ZH_ASSIMP disabled.");
#endif
}
void World::build(const std::string& model){
    makeShapes();
    landscape();
    for(float z:bridges)bridge(z);
    for(int side:{-1,1}){
        int i=0;
        for(float z:{-42.f,-33.9f,-21.8f,-13.8f,-5.82f,5.93f,13.59f,21.49f,33.52f,41.64f}){
            float frontage=rnd(6.82f,7.61f);
            int style=(i*3+(side<0?3:0))%8;
            float w=(i==0||i==9)?7.9f:rnd(6.54f,7.16f);
            if((side<0&&i==3)||(side>0&&i==8)) {
                pavilion({side*10.f,lane,z});
            }else{
                // Set the corner shop back from the stone bridge. The
                // opposite and rear walls stay fixed, leaving a small
                // forecourt and a clear sweep for the follow camera.
                bool corner=side>0&&i==5;
                float depth=rnd(4.83f,5.84f),center=z+rnd(-.21f,.21f);
                if(i==0||i==9){
                    // Leave the gate stairs clear at head and shoulder level,
                    // including the eave tiles and wind-driven lanterns.
                    float recess=std::max(0.f,7.62f-frontage);
                    frontage+=recess;
                    depth-=recess;
                }
                if(corner){
                    frontage+=.82f;depth-=.82f;
                    center+=.42f;w-=.84f;
                    float end=center-w*.5f;
                    vec3 link{10.15f,lane,(end+2.68f)*.5f};
                    float length=end-2.68f+.058f;
                    wall(link,.301f,length,0,2.24f);
                    box(link+up(1.084f),{.267f,2.168f,length},rgb(0xe6e1d2),Plaster);
                    box(link+up(.338f),{.304f,.684f,length},rgb(0x919699),Bricks);
                    box(link+up(2.173f),{.414f,.135f,length},ceramic,Trim);
                }
                house({side*frontage,lane,center},w,depth,-side*PI*.5f,style);
            }
            ++i;
        }
        for(int j=-4;j<=4;j++){
            float z=j*10.42f;
            if((j+side)%4==0)continue;
            house({side*rnd(19.1f,19.85f),lane,z},rnd(7.5f,9.2f),5.8f,-side*PI*.5f,j+4,true);
        }
    }
    details();
    garden();
    hills();
    courtyard();
    for(float side:{-1.f,1.f}){
        waterGate(side*48.4f);
        moonGate({side*10.15f,1,side>0?.47f:0.f},-side*PI*.5f);
        moonGate({side*10.15f,1,side<0?27.77f:27.f},-side*PI*.5f);
    }
#ifdef ZH_ASSIMP
    for(float side:{-1.f,1.f})for(float z:{-24.2f,4.76f,29.98f}){
        vec3 site(side*(z==4.76f?6.35f:5.96f),lane,z);
        modelAt("assets/stone_lamp.obj",site,1.53f,PI*.25f);
        light(site+up(1.028f),.6f);
        box(site+up(1.02f),vec3(.237f,.32f,.237f),rgb(0xffbe55),Glow,PI*.25f);
        wall(site,.52f,.52f,0,1.53f);
    }
#endif
    if(!model.empty()){
        modelAt(model,{14.87f,lane,1.5f},2.55f,-PI*.5f);
        wall({14.87f,0,1.5f},1.67f,1.67f);
    }
    buildPeak(*this);
    buildWaterway(*this);
    indexPaths();
}
}


