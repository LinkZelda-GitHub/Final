#include "world.hpp"
#include "ridge_layout.hpp"
#include "terrain.hpp"
#include "pagoda_layout.hpp"
#include <cmath>
#include <algorithm>

namespace zh {
static const vec3 dark=rgb(0x50342b), oak=rgb(0x965536), pale=rgb(0xb26940),
    reed=rgb(0xb4c95a), stone=rgb(0x929598),moss=rgb(0x96b95f),red=rgb(0xb93721);

namespace {
// Small planters are fixed to the outside of the quay. Nothing projects
// into the walkable gutter or the stair landings.
void bankFlowers(World& w,float side,float z,int palette){
    Frame local(w,{side*(bank-.096f),lane-.127f,z},-side*PI*.5f);
    const vec3 colors[]={rgb(0xeb557a),rgb(0xf4bc3d),rgb(0xd75441),rgb(0xefefe6)};
    vec3 iron=rgb(0x414843),pot=rgb(0x975c40);
    float half=.642f+.143f*cosf(z*7.1f);
    w.box({0,0,0},{half*2,.228f,.237f},pot,Rock);
    w.box({0,.098f,0},{half*2+.05f,.064f,.273f},pot*1.176f,Rock);
    w.box({0,.134f,0},{half*2-.028f,.013f,.206f},rgb(0x524434),Rock);
    w.box({0,-.018f,.147f},{half*2+.115f,.038f,.039f},iron,Metal);
    for(float sign:{-1.f,1.f}){
        float x=half*.773f*sign;
        w.box({x,-.115f,0},{.044f,.045f,.349f},iron,Metal);
        w.box({x,-.004f,.151f},{.041f,.21f,.049f},iron,Metal);
        w.beam({x,-.283f,-.144f},{x,-.111f,.064f},.018f,iron,Metal,true);
    }
    for(int j=-2;j<=2;j++){
        float x=.389f*j*half;
        vec3 a{x,.219f,.054f};
        vec3 foliage=glm::mix(rgb(0x486c32),rgb(0x7a923f),w.rnd());
        w.oval(a,{.214f,.209f,.188f},foliage,Leaves,w.rnd(0,PI),Sprigs);
        if((j+palette)%2==0){
            float drop=w.rnd(.16f,.395f);
            vec3 p=a+dz(.126f)-up(.084f);
            w.oval(p-up(drop*.27f),{.149f,drop,.123f},foliage*.83f,Leaves,z+j,Sprigs);
            for(int i=0;i<3;i++){
                vec3 u=p+dx(.054f*(i-1)),v=u-up(drop*(.97f+.17f*i));
                vec3 r=dx(.052f)+dz(i*.027f);
                w.panel(u-r,u+r,v+r*.684f,v-r*.684f,foliage,Foliage);
            }
        }
        for(int i=0;i<6;i++){
            float t=i*2.4f+j;
            vec3 p=a+radial(t)*w.rnd(.057f,.157f)+up(w.rnd(.024f,.195f));
            vec3 flower=colors[i<=3?palette:(palette+1)%4]*w.rnd(.793f,1.087f);
            vec3 n=glm::normalize(vec3(.346f*cosf(t),.676f+sinf(t)*.49f,.716f));
            vec3 r=glm::cross(n,dx(1)),u=glm::cross(n,r);
            for(int k=0;k<4;k++){
                float s=k*PI*.5f+t;
                vec3 d=(r*cosf(s)+u*sinf(s))*.055f;
                vec3 b=glm::cross(n,d)*.51f;
                w.panel(p,p+d*.69f-b,p+d+n*.021f,p+d*.71f+b,flower,Petal);
            }
        }
    }
}

void gutter(World& w,float side){
    // A shallow V-channel between the old stone slabs and the granite cap.
    // Flush iron gratings at intervals leave the walking surface continuous.
    const vec3 iron=rgb(0x525859),bed=rgb(0x827f77);
    const float x=side*(bank+.574f);
    for(int i=-50;i<=50;i++){
        vec3 p{x,.95f,float(i)};
        for(float k:{-1.f,1.f}){
            vec3 u=p+dx(.196f*k)+up(.044f),d=dz(.499f);
            w.panel(p-d,p+d,u+d,u-d,bed*(.95f+.051f*sinf(7.f*i)),Rock);
        }
        if((i+int(side)*2)%5!=0)continue;
        w.box(p+up(.03f),{.305f,.012f,.63f},iron*.41f,Metal);
        for(float k:{-1.f,1.f}){
            w.box(p+dx(.157f*k)+up(.041f),{.029f,.019f,.643f},iron,Metal);
            w.box(p+dz(.306f*k)+up(.041f),{.318f,.018f,.043f},iron,Metal);
        }
        for(int j=-5;j<=5;j++){
            vec3 q=p+dz(.049f*j)+up(.048f);
            w.panel(q-dx(.14f)-dz(.012f),q-dx(.14f)+dz(.012f),q+dx(.14f)+dz(.012f),q+dx(.14f)-dz(.012f),
                    iron*1.18f,Metal);
        }
    }
}

void mooring(World& w,float side,float z){
    Frame local(w,{side*(bank-.044f),.724f,z},-side*PI*.5f);
    vec3 metal=rgb(0x604e3c);
    w.box({0,0,-.003f},{.212f,.214f,.068f},metal,Metal);
    w.beam({0,.012f,0},{0,.012f,.104f},.038f,metal*.78f,Metal);
    for(float x:{-.072f,.072f})for(float y:{-.072f,.072f})
        w.box({x,y,.036f},{.023f,.023f,.017f},metal*1.45f,Metal);
    auto ring=[](int i){float a=i*2*PI/14.f;return vec3(.126f*cosf(a),-.071f+.122f*sinf(a),.086f);};
    for(int i=0;i<14;i++)w.branch(ring(i),ring(i+1),.018f,.018f,metal*1.14f,Metal,6);
}
// A tiled garden wall closes the rear lane at the missing house lots.
// Projecting end piers, ceramic latticework and low planting give the
// boundary depth when seen through the moon gates.
void gardenFence(World& w,float side){
    const vec3 plaster=rgb(0xe2ddcc),cap=rgb(0x4b5f61),ceramic=rgb(0x40665d);
    Frame edge(w,{side*19.766f,lane,0},-side*PI*.5f);
    // The west gates meet a second, longer wall behind the tiled bays.
    // Split both skins, including the seam through the southern opening.
    auto span=[&](float left,float right){
        if(right<=left)return;
        float x=.5f*(left+right),width=right-left;
        w.faceBarrier({x,1.22f,-.14f},{width,2.45f,.268f});
        w.box({x,1.22f,-.14f},{width,2.45f,.268f},plaster,Plaster);
        w.box({x,.346f,-.116f},{width,.692f,.321f},stone*.81f,BlueBrick);
        w.box({x,2.414f,-.113f},{width,.149f,.428f},cap,Trim);
        w.faceBarrier({x,2.414f,-.113f},{width,.149f,.428f});
    };
    constexpr float jamb=1.02f;
    for(int i=-3;i<=3;i++){
        float left=i*14.f-7.f,right=left+14.f;
        if(side<0)for(auto entry:{ridge::south,ridge::north}){
            float x=-entry.gate;
            if(x+jamb<=left||x-jamb>=right)continue;
            span(left,x-jamb);
            left=x+jamb;
        }
        span(left,right);
    }
    for(int k=-4;k<=4;k++){
        if((k+int(side))%4!=0)continue;
        float x=side*k*10.42f;
        Frame section(w,dx(x));
        float gap=-(k<0?ridge::north.gate:ridge::south.gate)-x;
        if(side<0){
            for(float s:{-1.f,1.f}){
                float u=gap+s*jamb;
                float a=s*5.34f,b=s*5.435f;
                w.faceBarrier({(u+a)*.5f,1.426f,.127f},{std::abs(a-u),2.85f,.673f});
                w.box({(u+a)*.5f,1.426f,.127f},{std::abs(a-u),2.85f,.673f},plaster,Plaster);
                w.box({(u+b)*.5f,.361f,.151f},{std::abs(b-u),.722f,.736f},stone*.93f,BlueBrick);
                w.faceBarrier({(u+b)*.5f,.361f,.151f},{std::abs(b-u),.722f,.736f});
                vec3 post{u,1.33f,.084f},size{.153f,2.66f,1.011f};
                w.barrier(post,size);
                w.box(post,size,dark,Wood);
                w.box({u,.157f,.084f},{.213f,.314f,1.049f},stone,Rock);
                w.box({u,2.302f,.085f},{.227f,.126f,1.041f},oak,Wood);
            }
            w.box({gap,2.59f,.08f},{2.185f,.362f,1.08f},dark,Wood);
            w.barrier({gap,2.59f,.08f},{2.185f,.362f,1.08f});
            w.box({gap,2.627f,.653f},{.661f,.514f,.097f},rgb(0x926331),Gold);
            w.box({gap,2.627f,.708f},{.61f,.466f,.025f},ceramic*.7f,Trim);
            w.sign({gap,2.627f,.722f},{.39f,.402f},1,rgb(0xffda83));
        }else{
            w.faceBarrier({0,1.426f,.127f},{10.68f,2.85f,.673f});
            w.box({0,1.426f,.127f},{10.68f,2.85f,.673f},plaster,Plaster);
            w.box({0,.361f,.151f},{10.87f,.722f,.736f},stone*.93f,BlueBrick);
            w.faceBarrier({0,.361f,.151f},{10.87f,.722f,.736f});
        }
        w.box({0,2.785f,.13f},{10.96f,.231f,.876f},cap,Trim);
        w.box({0,3.207f,.11f},{10.881f,.18f,.181f},cap,Trim);
        w.faceBarrier({0,2.785f,.13f},{10.96f,.231f,.876f});
        w.faceBarrier({0,3.207f,.11f},{10.881f,.18f,.181f});
        for(float sign:{-1.f,1.f}){
            vec3 a{0,2.847f,.111f+sign*.489f},b{0,3.254f,.1f},d=dx(5.46f);
            w.panel(a-d,a+d,b+d,b-d,cap,Tile,{10.92f,.7f});
        }
        for(int i=-2;i<=2;i++){
            float u=i*2.507f;
            w.box({u,1.427f,.46f},{.265f,2.85f,.227f},stone*.996f,BlueBrick);
            w.box({u,.28f,.461f},{.356f,.56f,.299f},stone*.917f,Rock);
        }
        for(int i=-2;i<=1;i++){
            float u=(i+.5f)*2.507f;
            if(side<0&&std::abs(u-gap)<.1f)continue;
            w.box({u,1.67f,.472f},{1.52f,1.286f,.054f},rgb(0x35473c),Wood);
            for(int sign:{-1,1}){
                w.box({u,1.667f+sign*.673f,.521f},{1.83f,.142f,.248f},stone,Rock);
                w.box({u+sign*.781f,1.667f,.486f},{.119f,1.276f,.16f},stone,Rock);
            }
            for(int col=-2;col<=2;col++)for(int row=-1;row<=1;row++){
                vec3 p{u+col*.296f,1.67f+row*.409f,.518f};
                for(float a:{-1.f,1.f})for(float b:{-1.f,1.f}){
                    vec3 a0=p+dx(.156f*a),b0=p+up(.204f*b);
                    w.panel(a0,b0,b0-up(.059f*b),a0-dx(.048f*a),ceramic,Trim);
                }
                w.box(p,{.057f,.054f,.079f},stone,Rock);
            }
        }
        for(float sign:{-1.f,1.f}){
            vec3 a{sign*2.509f,2.607f,.48f};
            w.beam(a,a+dz(.517f),.056f,dark,Wood,true);
            w.lantern(a+dz(.431f),.624f,true);
        }
    }
}

void bambooBed(World& w,float side,float z){
    Frame bed(w,{side*18.521f,lane,z});
    vec3 soil=rgb(0x605441),edging=rgb(0x7a7c74);
    w.wall(vec3(0),1.146f,4.188f,0,.224f);
    w.box({0,.103f,0},{1.129f,.219f,4.161f},soil,Rock);
    for(float k:{-1.f,1.f}){
        for(int n=-2;n<=2;n++){
            vec3 p{k*.536f,.129f,n*.804f};
            w.box(p,{.108f,.265f,.793f},edging*(.96f+.083f*cosf(z+n)),Rock);
            w.faceBarrier(p,{.108f,.265f,.793f});
        }
        w.box({0,.13f,k*2.05f},{1.18f,.266f,.126f},edging,Rock);
        w.faceBarrier({0,.13f,k*2.05f},{1.18f,.266f,.126f});
    }
    for(int i=-2;i<=2;i++){
        vec3 p{.236f*cosf(i*2.62f),.321f,i*.826f};
        w.oval(p,{.381f,.29f,.498f},rgb(0x648443),Leaves,i+z,Sprigs);
        w.oval(p+dx(.226f),{.319f,.437f,.36f},rgb(0x7d9c52),Grass,i*1.21f,Tuft);
    }
}

// A skirt underneath each pagoda. A closed crown looks convincing from
// the river but its underside folds back on itself at the widest ring.
// Continue the planted shoulder down into the next hill, so a walker can
// follow the contour without stepping off a vertical lip.
void mound(World& w,vec3 centre,float height){
    constexpr int bands=8,count=34;
    auto point=[&](float t,float a){
        float ripple=.039f*sinf(3*a-.14f)+.051f*cosf(5*a+.76f)+.023f*sinf(8*a);
        float r=t*(1.046f+ripple);
        float h=(1.f-t*t)*(1.f+.48f*t*t);
        return centre+vec3(12.f*r*cosf(a),height*h*(1.f+.76f*ripple*t)-.72f*sq(t*t),6.2f*r*sinf(a));
    };
    auto sample=[&](int i,int band){
        float a=(i%count)*(2*PI/count),t=band/float(bands);
        vec3 along=point(t,a+.01f)-point(t,a-.01f);
        vec3 out=point(t+.01f,a)-point(t-.01f,a);
        vec3 normal=band?glm::normalize(glm::cross(along,out)):up(1);
        auto p=point(t,a);
        return Vertex{p,normal,{p.x,p.z},vec4(rgb(0x618964),float(Hill))};
    };
    auto top=sample(0,0);
    for(int i=0;i<count;i++){
        auto a=sample(i,1),b=sample(i+1,1);
        w.block(top.p).mesh.tri(top,b,a);
        land::face(w,top.p,b.p,a.p);
        for(int j=2;j<=bands;j++){
            auto c=sample(i+1,j),d=sample(i,j);
            land::patch(w,a,b,c,d);
            a=d;b=c;
        }
    }
}

void endGardens(World& w){
    for(float k:{-1.f,1.f}){
        for(float side:{-1.f,1.f}){
            if(k>0)land::box(w,{27.7f*side,.536f,0},{6.616f,1.032f,100.576f},rgb(0x657853),Hill);
            constexpr float span=31.834f-bank;
            vec3 turf=rgb(0x617650);
            land::box(w,{side*(bank+.5f*span),.336f,k*51.767f},{span,1.314f,4.8f},turf,Hill);
            // Fill the exposed step between the tower plinth, grass and
            // first foothill. The two sloped edges share a mitred corner.
            auto grade=[&](vec3 a,vec3 b,vec3 c,vec3 d){
                if(glm::cross(b-a,d-a).y<0.f)std::swap(b,d);
                w.panel(a,b,c,d,turf,Hill);
                land::quad(w,a,b,c,d);
            };
            vec3 corner{side*15.f,.993f,k*54.167f},toe{side*16.19f,.409f,k*55.357f};
            grade(corner,{side*31.834f,.993f,corner.z},{side*31.834f,toe.y,toe.z},toe);
            grade(corner,{corner.x,corner.y,k*57.5f},{toe.x,toe.y,k*57.5f},toe);
            for(int i=0;i<13;i++){
                vec3 p{side*(8.71f+.814f*i),lane,k*w.rnd(47.72f,48.55f)};
                float scale=w.rnd(.54f,1.03f);
                // Bury the widest ring of each stone. A shallow exposed
                // dome can be approached without a vertical lip at its rim.
                p.y-=.129f*scale;
                land::crown(w,p,vec3(.592f,.396f,.627f)*scale,stone*.81f,Rock,i);
                w.oval(p+up(.461f*scale),vec3(.761f,.893f,.611f)*scale,
                       rgb(0x5c7f43)*w.rnd(.73f,1.07f),Leaves,i,Sprigs);
                w.oval(p+up(1.27f*scale),vec3(.463f,.798f,.596f)*scale,
                       rgb(0x81904c)*w.rnd(.77f,1.11f),Leaves,i+1.87f,Sprigs);
            }
        }
    }
}
// Connected strips need a single normal at each seam. They share vertices
// across adjacent faces and otherwise use the same static geometry buffers.
struct PointNormal {vec3 p,n;};

template<class Sample>
void smoothGrid(World& w,vec3 center,int rows,int cols,vec3 color,Surface material,Sample sample){
    auto& mesh=w.block(w.pos(center)).mesh;
    glm::mat3 toWorld=glm::transpose(glm::inverse(glm::mat3(w.frame)));
    const vec4 tint(color,float(material+w.motion));
    uint32_t start=uint32_t(mesh.v.size());
    for(int j=0;j<=rows;j++)for(int i=0;i<=cols;i++){
        PointNormal v=sample(i,j);
        mesh.v.push_back({w.pos(v.p),glm::normalize(toWorld*v.n),{i/float(cols),j/float(rows)},tint,w.hook});
        if(i==cols||j==rows)continue;
        uint32_t a=start+j*(cols+1)+i,b=a+cols+1;
        mesh.idx.insert(mesh.idx.end(),{a,b,b+1,a,b+1,a+1});
    }
}

// Carry the cross section along a bent centreline. The basis is transported
// from one joint to the next, so a branch cannot twist at a change of slope.
template<size_t N>
void limb(World& w,const vec3 (&path)[N],const float (&radii)[N],vec3 bark,
          int sides,bool curved=false,bool trunk=false){
    std::array<vec3,2*N> p,u,v,tangent;
    std::array<float,2*N> radius,slope;
    int n=0;
    for(int k=0;k<int(N);k++){
        p[n]=path[k];radius[n++]=radii[k];
        if(!curved||k+1==int(N))continue;
        // A short cubic blend softens each elbow without changing the tips.
        vec3 prev=path[std::max(0,k-1)],next=path[std::min(int(N)-1,k+2)];
        p[n]=.5625f*(path[k]+path[k+1])-.0625f*(prev+next);
        radius[n++]=(radii[k]+radii[k+1])*.5f;
    }
    for(int i=0;i<n;i++){
        int a=std::max(0,i-1),b=std::min(n-1,i+1);
        vec3 axis=p[b]-p[a];
        float length=std::max(.00001f,glm::length(axis));
        tangent[i]=axis/length;
        slope[i]=(radius[a]-radius[b])/length;
        vec3 seed=i?u[i-1]:std::abs(tangent[i].x)<.92f?dx(1):dz(1);
        v[i]=glm::normalize(glm::cross(seed,tangent[i]));
        u[i]=glm::cross(tangent[i],v[i]);
    }
    smoothGrid(w,p[n/2],n-1,sides,bark,Bark,[&](int i,int k){
        float a=2*PI*i/sides;
        vec3 radial=u[k]*cosf(a)+v[k]*sinf(a);
        float ripple=0,gradient=0;
        if(trunk){
            float t=5*a+k*.092f,depth=.021f+.155f*expf(-21.f*std::max(.0f,p[k].y));
            ripple=depth*sinf(t)+.041f*cosf(3*a);
            gradient=depth*5*cosf(t)-.123f*sinf(3*a);
        }
        vec3 n=radial+tangent[k]*slope[k]-(v[k]*cosf(a)-u[k]*sinf(a))*gradient;
        return PointNormal{p[k]+radial*(radius[k]*(1+ripple)),n};
    });
}

void boatCover(World& w){
    // The five bent bamboo ribs have a shallow bevel on both edges. They
    // share the same elliptical section as the stretched canopy below them.
    constexpr int detail=22;
    auto arc=[](int i,float z,float depth){
        float a=.038f+i*(PI-.076f)/detail;
        vec3 n=glm::normalize(vec3(cosf(a)/.789f,sinf(a)/1.118f,0));
        return PointNormal{vec3(.789f*cosf(a),.429f+1.118f*sinf(a),z)+n*depth,n};
    };
    smoothGrid(w,up(1),1,detail,rgb(0x374951),Canopy,[&](int i,int j){
        return arc(i,j?.85f:-1.35f,0);
    });
    for(float z:{-1.35f,-.81f,-.26f,.29f,.85f}){
        smoothGrid(w,up(1),3,detail,z==-.26f?dark:pale,Wood,[&](int i,int j){
            const float offset[]={-.033f,-.021f,.021f,.033f};
            const float depth[]={-.021f,.028f,.028f,-.021f};
            const float bevel[]={-1.13f,-.251f,.251f,1.13f};
            auto rib=arc(i,z+offset[j],depth[j]);
            rib.n+=dz(bevel[j]);
            return rib;
        });
    }
    w.beam({-.32f,1.429f,.791f},{-.32f,1.429f,1.024f},.022f,dark,Wood);
    land::hangingLamp(w,{-.32f,1.42f,.96f},.55f,false,PlainPaper);
}
void litter(World& w,vec3 p,float radius,float a,int tone){
    const vec3 shades[]={rgb(0x857141),rgb(0xb78a48),rgb(0x9a5730),rgb(0x687946)};
    vec3 col=shades[tone%4];
    vec3 d=radial(a)*radius,r=radial(a+1.57f)*radius*.446f;
    vec3 center=p+up(.005f);
    w.panel(p-d,p+r,center,p-d,col,Petal);
    w.panel(p+r,p+d+up(.004f),center,p+r,col*1.09f,Petal);
    w.panel(p-d,center,p+d+up(.004f),p-r,col*.76f,Petal);
}

void treePit(World& w,vec3 base,float h){
    // Thin stone edging at pavement height. The recess covers the gutter
    // only at the tree, so roots do not appear to grow through the grating.
    float half=glm::clamp(.073f*h,.398f,.501f);
    float x=std::abs(base.x)<4.18f?std::copysign(.078f,base.x):0;
    vec3 frame=rgb(0x706d61),earth=rgb(0x554831);
    w.box({x,-.033f,0},{2*half,.083f,1.139f},earth,Rock);
    for(float s:{1.f,-1.f}){
        w.box({x+half*s,-.016f,0},{.063f,.084f,1.195f},frame,Rock);
        w.box({x,-.018f,.571f*s},{half*2-.038f,.081f,.058f},frame*.933f,Rock);
    }
    for(int i=0;i<9;i++){
        float t=base.z+i*2.399f;
        vec3 p=radial(t)*half;
        p.x=p.x*.913f+x;p.z*=1.15f;
        w.oval(p,vec3(.101f,.104f+.041f*cosf(t),.094f),rgb(0x718841),Grass,i,Tuft);
    }
    for(int i=0;i<37;i++){
        float a=2.4f*i+base.z;
        vec3 p=radial(a)*(.266f+.009f*i);
        p.x+=x;p.z*=1.17f;
        if(std::abs(p.x-x)>half||std::abs(p.z)>.547f)continue;
        litter(w,p+up(.017f),.043f+.013f*sinf(4*a),a*3,i);
    }
}

// Chamfered coping blocks and occasional chips in the exposed stone.
// A thin lower layer follows the uneven tide line beneath the quay.
void coping(World& w,float side,int i,vec3 color){
    vec3 p{side*(bank-.032f),1.0025f,float(i)};
    float wear=.014f+.009f*cosf(i*7.89f);
    vec3 a=p+dx(side*wear),b=p-up(wear),c=p-up(.265f),e=p+dx(.414f*side);
    vec3 end=dz(.493f);
    w.panel(a-end,a+end,e+end,e-end,color,Rock);
    w.panel(b-end,b+end,a+end,a-end,color*1.031f,Rock);
    w.panel(c-end,c+end,b+end,b-end,color*.898f,Rock);
    w.panel(c-end,c+dx(.093f*side)-end,c+dx(.093f*side)+end,c+end,color*.64f,Rock);
    for(float k:{-1.f,1.f}){
        vec3 v=end*k;
        w.panel(c+v,b+v,e+v,e-up(.264f)+v,color*.73f,Rock);
    }
    // Moss and mineral chips where waves touch the rough lower courses.
    if(i%3==0){
        vec3 q{side*(bank-.014f),.096f,float(i)+.031f};
        for(int j=-2;j<=2;j++){
            float height=.034f+.028f*cosf(i+4*j);
            vec3 u=q+dz(j*.151f);
            vec3 r=dz(.076f),n=dx(-side*height);
            w.panel(u-r-up(.158f),u+r-up(.158f),u+r+n,u-r+n,stone*.592f,Rock);
            w.panel(u-r+n,u+r+n,u+r+up(.091f),u-r+up(.112f),stone*.678f,Rock);
        }
    }
    if(i%5==0||i%3==2){
        vec3 q=b+dz(.367f*sinf(i*.942f));
        for(int j=0;j<3;j++){
            vec3 tip=q+dz(.029f*j),chip=tip-up(.014f*(4-j))-dx(.003f*side);
            w.panel(tip+dz(.043f),tip-dz(.032f),chip,chip,color*(.693f+.078f*j),Rock);
        }
    }
}
void looseStone(World& w,vec3 p,int seed,vec3 color){
    // A broken, asymmetric slab. Sink selected stones into the lower wall
    // at the waterline rather than scattering identical boulders on top.
    if(seed%3&&seed%12==4){
        p.x=std::copysign(bank-.046f,p.x);
        p.y=.019f;
        color*=.785f;
    }else p.y+=.006f;
    float r=.148f+.054f*sinf(seed*2.47f);
    vec3 peak=p+up(r*.548f)+dz(.026f);
    auto ring=[&](int i,float scale){
        float angle=2*PI*(i%7)/7+seed;
        vec3 q=radial(angle)*r*scale*(.972f+.16f*cosf(angle*3.f));
        q.z*=1.29f;
        return p+q+up(r*(scale<1?.347f+.101f*sinf(angle*2):-.113f));
    };
    for(int k=0;k<7;k++){
        vec3 a=ring(k,.793f),b=ring(k+1,.793f);
        w.panel(ring(k,1),ring(k+1,1),b,a,color,Rock);
        w.panel(a,b,peak,peak,color*1.027f,Rock);
    }
}
} // namespace
void World::lilyPad(vec3 p,float radius,float angle,vec3 hue){
    // Slightly cupped, split circular leaves. Each rim tip has its own
    // height above the water rather than sharing a single flat disc.
    p.y+=.004f;
    auto rim=[&](int i){
        float t=angle+.147f+i*(2*PI-.294f)/18.f;
        float r=radius*(.969f+.029f*cosf(t*5));
        return p+radial(t)*r+up(r*(.059f+.049f*sinf(3*t)));
    };
    for(int i=0;i<18;i++){
        vec3 a=rim(i),b=rim(i+1);
        panel(p,b,a,a,hue*(.942f+.046f*cosf(i*2.64f)),WaterPlant);
        if(i%2)continue;
        vec3 tip=glm::mix(p,a,.84f)+up(.0021f);
        panel(p+up(.002f),tip,tip+radial(angle+i*.333f+1.57f)*radius*.019f,
                p+up(.002f),hue*1.17f,WaterPlant);
    }
}

namespace {
void teapot(World& w,vec3 pos,float yaw){
    Frame tray(w,pos,yaw);
    const vec3 clay=rgb(0x8d4e35),china=rgb(0xe7e0ca);
    w.box({0,.014f,0},{.526f,.032f,.307f},dark,Wood);
    for(float s:{-1.f,1.f})w.box({0,.031f,s*.143f},{.531f,.035f,.018f},pale,Wood);
    w.oval({0,.104f,0},{.119f,.089f,.105f},clay,Lacquer);
    w.beam(up(.168f),up(.193f),.083f,clay,Lacquer);
    w.beam(up(.192f),up(.217f),.023f,clay,Lacquer);
    w.branch({.091f,.091f,0},{.146f,.128f,0},.035f,.025f,clay,Lacquer);
    w.branch({.146f,.128f,0},{.173f,.174f,0},.025f,.018f,clay,Lacquer);
    auto handle=[](int i){
        float a=PI*i/6.f;
        return vec3(-.09f-.068f*sinf(a),.117f+.054f*cosf(a),0);
    };
    for(int k=0;k<6;k++)w.branch(handle(k),handle(k+1),.011f,.011f,clay,Lacquer,5);
    vec3 c{.193f,.03f,.069f};
    w.branch(c,c+up(.061f),.027f,.047f,china,Lacquer,10);
    w.beam(c+up(.048f),c+up(.056f),.043f,rgb(0xbd7738),Lacquer);
}

void umbrellaStand(World& w,vec3 p,float yaw,int style){
    w.parasol(p,1.073f,style);
    Frame table(w,p,yaw);
    w.wall(vec3(0),.911f,.856f,0,.865f);
    for(float s:{-1.f,1.f}){
        for(float t:{-1.f,1.f})w.box({s*.384f,.407f,t*.321f},{.061f,.814f,.062f},dark,Wood);
        w.box({s*.38f,.196f,0},{.054f,.067f,.713f},pale,Wood);
    }
    w.box({0,.786f,0},{.913f,.119f,.807f},oak,Wood);
    w.box({0,.858f,0},{1.003f,.067f,.888f},dark,Wood);
    teapot(w,{.053f,.89f,.234f},0);
    for(int i=-1;i<=1;i++){
        vec3 q{-.246f+i*.089f,.901f,-.266f};
        w.beam(q,q+up(.172f),.036f,rgb(0xe8e1cd),Lacquer);
        w.beam(q+up(.171f),q+up(.199f),.04f,rgb(0x968464),Metal);
    }
}
} // namespace

void World::boat(vec3 p,float angle,bool covered){
    Frame local(*this,p,angle);
    motion=100;
    hulls.push_back({{p.x,p.z},{.54f,2.17f},cosf(angle),sinf(angle)});
    // Water-level collision and overhead landings follow the same sheer
    // as the hull, including the raised ends and the open boarding planks.
    for(int i=-8;i<8;++i){
        float t=(i+.5f)/8.f;
        float width=.76f-.57f*t*t;
        float y=.235f+.31f*sq(sq(t));
        faceBarrier({0,(y-.28f)*.5f,t*2.86f},{width*2,y+.28f,.358f});
        for(float s:{-1.f,1.f}){
            float top=y+.266f;
            faceBarrier({s*width,top*.5f-.032f,t*2.86f},{.103f,top+.064f,.358f});
        }
    }
    constexpr float basketGap=.705f,rack=.296f;
    if(covered){
        // Sample the crown by transverse strips, so the arched awning
        // supports a landing on its apex or either shoulder.
        for(int i=-6;i<=6;++i){
            float x=.122f*i;
            float top=.442f+1.118f*sqrtf(std::max(0.f,1-sq(x/.789f)));
            faceBarrier({x,(top+.238f)*.5f,-.25f},{.123f,top-.238f,2.22f});
        }
    }else{
        // The gap between wicker rims is narrower than a sole.
        faceBarrier({0,rack+.198f,0},{.588f,.516f,2*basketGap+.614f});
    }
    auto hull=[](float t,float side,float y){
        return vec3{side*(.76f-.57f*t*t)*(.79f+.21f*y),-.28f+y*.72f+.31f*powf(t,4.f),t*2.86f};
    };
    for(float side:{-1.f,1.f}){
        smoothGrid(*this,vec3(0),1,24,dark,Wood,[&](int i,int j){
            float t=i/12.f-1;
            vec3 tangent=hull(t+.01f,side,j)-hull(t-.01f,side,j);
            vec3 n=glm::cross(hull(t,side,1)-hull(t,side,0),tangent)*side;
            return PointNormal{hull(t,side,j),n};
        });
        // The gunwale follows the rising sheer of the bow without exposed
        // end faces between adjacent sections.
        smoothGrid(*this,vec3(0),4,24,oak,Wood,[&](int i,int j){
            float t=i/12.f-1;
            const float x[]={-.049f,-.049f,-.031f,.043f,.057f};
            const float y[]={-.049f,.029f,.057f,.044f,-.049f};
            vec3 n=dx(side*(j-2)*.713f)+up(j&&j<4?1.f:0.f);
            return PointNormal{hull(t,side,1)+dx(side*x[j])+up(y[j]),n};
        });
        smoothGrid(*this,vec3(0),1,24,pale,Wood,[&](int i,int j){
            float t=i/12.f-1;
            return PointNormal{hull(t,side,.778f+.046f*j)+dx(.009f*side),dx(side)};
        });
    }
    for(int i=0;i<16;i++){
        float a=(i-8)/8.f,b=a+.125f;
        constexpr float planks=(.235f+.28f)/.72f;
        panel(hull(a,-1,planks),hull(b,-1,planks),hull(b,1,planks),hull(a,1,planks),oak*rnd(.8f,1.12f),Wood);
        if(i%3==0&&i!=12&&(covered||std::abs(a)>.4f))beam(hull(a,-1,.95f),hull(a,1,.95f),.065f,pale,Wood,true);
    }
    // Tie off the open ends of the rails at the bow and stern.
    for(int s:{-1,1}){
        panel(hull(s,-1,0),hull(s,1,0),hull(s,1,1),hull(s,-1,1),dark,Wood);
        beam(hull(s,-1,1)-dx(.045f),hull(s,1,1)+dx(.045f),.054f,oak,Wood,true);
    }
    if(covered){
        boatCover(*this);
    }else{
        // Centre the baskets on a low slatted rack. The side aisles
        // stay open at ankle height, including beside the tapered bow.
        for(int i=-1;i<=1;++i)
            box({.184f*i,rack-.031f,0},{.178f,.062f,2.01f},oak*(1.f+i*.06f),Wood);
        for(int i=-1;i<=1;i++){
            vec3 q(0,rack,i*basketGap);
            smoothGrid(*this,q,1,20,pale,Wicker,[&](int i,int j){
                vec3 axis=radial(i*PI/10.f);
                return PointNormal{q+axis*(.26f+.07f*j)+up(.29f*j),axis-up(.24f)};
            });
            for(int j=0;j<3;j++)
                branch(q+up(.029f+.121f*j),q+up(.054f+.121f*j),.273f+.029f*j,.28f+.029f*j,dark,Wood,14);
            oval(q+up(.3f),vec3(.318f,.053f,.318f),dark,Wood);
            for(int k=0;k<13;k++){
                vec3 fruit=q+up(.391f-.0025f*k)+radial(k*2.4f)*(.076f*sqrtf(float(k)));
                float age=cosf(k*2.73f+i);
                vec3 peel=(i==0?rgb(0xffb433):rgb(0xdc5633))*(.939f+.107f*age);
                oval(fruit,vec3(.083f,.081f+.008f*age,.084f),peel,Peel,k*2.43f,Fruit);
                beam(fruit+up(.051f),fruit+up(.093f)+dx(.012f*age),.004f,dark,Wood,true);
            }
        }
    }
    // Moored craft keep the oar shipped along the gunwale.
    float s=cosf(angle)*p.x>0?-1.f:1.f;
    vec3 grip{.24f*s,.847f,-2.732f},blade{.742f*s,.54f,-.849f};
    vec3 tip{.776f*s,.515f,-.165f};
    vec3 edge=glm::normalize(glm::cross(tip-blade,up(1)))*.143f;
    beam(grip,blade,.031f,pale,Wood);
    beam(grip,glm::mix(grip,blade,.13f),.036f,dark,Wood);
    panel(blade-edge*.32f,blade+edge*.32f,tip+edge,tip-edge,oak,Wood);
    beam(blade,tip,.018f,pale,Wood,true);
    // Footboards, stowed rope, a slender rubbing strake and brass fittings.
    for(int i=0;i<5;i++){
        float x=(i-2)*.139f;
        box({x,.233f,1.53f},{.129f,.039f,1.096f},oak*(.89f+.057f*i),Wood);
    }
    for(int k=0;k<4;k++)for(int i=0;i<14;i++){
        auto rope=[&](int j){
            float a=j*2*PI/14,r=.187f-.018f*k;
            return vec3(.061f+r*cosf(a),.27f+k*.022f,1.421f+r*.77f*sinf(a));
        };
        branch(rope(i),rope(i+1),.013f,.013f,rgb(0xc5a472),Cloth,5);
    }
    for(float u:{-1.f,1.f}){
        for(float t:{-1.f,1.f}){
            vec3 q=hull(t*.865f,u,.962f);
            beam(q,q+up(.126f),.029f,rgb(0x956f44),Metal);
            beam(q+up(.098f)-dz(.061f),q+up(.098f)+dz(.061f),.022f,rgb(0xc19855),Metal);
        }
    }
    // Keep the light at the very end of the deck, clear of the
    // boarding planks. Its post, bracket and shade share the same hook.
    constexpr float end=2.37f;
    beam({-.19f,.373f,end},{-.22f,1.82f,end-.04f},.039f,dark,Wood);
    beam({-.26f,1.8f,end},{.32f,1.8f,end},.034f,dark,Wood);
    faceBarrier({-.205f,1.1f,end-.02f},{.108f,1.46f,.115f});
    faceBarrier({.03f,1.8f,end},{.58f,.068f,.068f});
    land::hangingLamp(*this,{.23f,1.8f,end},.78f,false,RiverWaves);
    motion=0;
}
void World::parasol(vec3 p,float r,int style){
    Frame local(*this,p);
    vec3 c=style==0?rgb(0xdb4331):style==1?rgb(0xf2a950):rgb(0x2d9091);
    beam(vec3(0),up(2.89f),.047f,dark);
    wall(vec3(0),.19f,.19f,0,2.89f);
    auto tip=[&](int i){return radial(i*PI/12)*r+up(2.2f);};
    for(int i=0;i<24;i++){
        vec3 a=tip(i),b=tip(i+1);
        auto rim=[](vec3 v){return .94f*v+up(.214f);};
        panel(a,b,rim(b),rim(a),i%2?c*.86f:rgb(0xffce80),Satin);
        panel(rim(a),rim(b),up(2.79f),up(2.79f),c*(i%2?1.f:.93f),Satin);
        // A silk canopy can be approached from the shop below or from a roof.
        roofQuad(pos(a),pos(b),pos(rim(b)),pos(rim(a)));
        roofQuad(pos(rim(a)),pos(rim(b)),pos(up(2.79f)),pos(up(2.79f)));
        beam(a,up(2.79f),.014f,oak,Wood,true);
        if(i%2==0)beam(up(1.97f),.51f*a+up(1.385f),.012f,pale,Wood,true);
        if(i%4==0)beam(a,a-up(.19f),.016f,rgb(0xffba4c),Gold);
    }
    oval(up(2.83f),vec3(.09f,.12f,.09f),rgb(0xffc362),Gold);
}
void World::flower(vec3 p,float radius,vec3 hue,bool lotus){
    if(!lotus&&radius>.09f){
        float a=atan2f(p.z,p.x);
        // Point the flowers outwards instead of leaving every bloom level.
        mat4 facing=turn(-a)*glm::rotate(mat4(1),-.47f-.354f*sinf(4.17f*a),dz(1));
        add(FlowerHead,glm::scale(translate(p)*facing*turn(a*4.1f),vec3(radius)),hue,Petal);
        return;
    }
    // Cupped, pointed petals built from two curved tiers.
    int count=lotus?15:7;
    for(int j=0;j<count;++j){
        bool inner=lotus&&j>=9;
        float angle=lotus?(inner?(j-9)*PI/3+.27f:j*PI*2/9):j*PI*2/7;
        float length=radius*(inner?.56f:1.f);
        vec3 d=radial(angle),side=radial(angle+PI*.5f)*radius*(inner?.235f:.369f);
        vec3 tip=p+d*length+up(radius*(inner?.96f:lotus?.49f:.23f)+.05f*radius*sinf(4.6f*j));
        vec3 heart=p+up(radius*(inner?.23f:.05f));
        vec3 middle=glm::mix(heart,tip,.59f)+up(radius*(lotus?-.16f:.045f));
        vec3 left=middle-side+up(radius*.085f),right=middle+side+up(radius*.085f);
        vec3 c=hue*(.89f+.067f*cosf(j*2.31f));
        panel(heart,left,middle,middle,c,Petal);
        panel(heart,middle,right,right,c*1.08f,Petal);
        panel(left,tip,middle,middle,glm::mix(c,vec3(1),.18f),Petal);
        panel(middle,tip,right,right,glm::mix(c,vec3(1),.32f),Petal);
    }
    if(lotus)oval(p+up(radius*.45f),vec3(.303f,.244f,.303f)*radius,rgb(0xffc54c),Petal);
    else{
        // Tiny flower centres only subtend a few pixels. A raised star has
        // the same highlight without a full sphere underneath every bloom.
        vec3 center=p+up(radius*.396f);
        for(int k=0;k<7;k++){
            auto rim=[&](int j){return p+up(radius*.113f)+radial(2*PI*j/7)*radius*.317f;};
            panel(rim(k),rim(k+1),center,center,rgb(0xf9be51),Petal);
        }
    }
}
void World::vase(vec3 p,float size,bool withPlant){
    Frame local(*this,p);
    frame=glm::scale(frame,vec3(size));
    int style=(int(std::abs(p.z)+p.x+17)%3+3)%3;
    const vec3 glazes[]={rgb(0x42686e),rgb(0x447868),rgb(0x3e5670)};
    vec3 glaze=withPlant?glazes[style]:style==1?rgb(0xa1785b):rgb(0x975538);
    // Wheel-thrown body, rolled lip, hollow neck and a low foot ring.
    constexpr vec2 profile[]={{.178f,0},{.207f,.004f},{.213f,.027f},{.207f,.054f},
        {.251f,.102f},{.314f,.21f},{.345f,.32f},{.354f,.421f},{.344f,.51f},
        {.318f,.56f},{.274f,.607f},{.237f,.642f},{.234f,.664f},{.264f,.671f},
        {.274f,.69f},{.269f,.711f},{.25f,.723f},{.227f,.719f},{.215f,.702f},
        {.214f,.64f},{.237f,.603f}};
    constexpr int levels=int(std::size(profile))-1;
    smoothGrid(*this,up(.35f),levels,28,glaze,Porcelain,[&](int i,int j){
        vec2 q=profile[j],slope=profile[std::min(j+1,levels)]-profile[std::max(j-1,0)];
        vec3 axis=radial(i*PI/14);
        return PointNormal{axis*q.x+up(q.y),axis*slope.y-up(slope.x)};
    });
    beam(up(.57f),up(.636f),.228f,rgb(0x352920),Bark);
    if(withPlant){
        for(int i=0;i<16;i++){
            vec3 p=radial(i*2.4f)*rnd(.17f,.46f)+up(rnd(.83f,1.24f));
            beam(up(.61f),p,.005f,rgb(0x548554),Grass,true);
            vec3 leaf=moss*rnd(.73f,1.1f);
            for(int k=0;k<3;k++){
                float a=i*2.4f+(k-1)*1.51f;
                vec3 start=glm::mix(up(.7f),p,.51f+.19f*k);
                vec3 forward=radial(a),across=radial(a+PI*.5f);
                float blade=.204f+.034f*sinf(i*6.74f+k);
                smoothGrid(*this,start,4,2,leaf,Grass,[&](int col,int row){
                    float u=col-1.f,t=row*.25f,curve=sinf(t*PI);
                    float width=.002f+.053f*curve;
                    vec3 center=start+forward*(blade*t)+up(t*(.12f-.046f*k)+curve*.04f);
                    vec3 n=up(1)-forward*(.56f-.209f*k+.57f*cosf(t*PI))+across*(.34f*u);
                    return PointNormal{center+across*(width*u)-up(width*u*u*.19f),n};
                });
            }
            if(i%2==0)flower(p,.107f,i%4?rgb(0xff8a9c):rgb(0xffecab));
        }
    }
    // The profile defines both the low hand contact and the walking edge.
    // This frame already includes the scale of this particular pot.
    barrier(up(.3615f),{.708f,.723f,.708f});
}
void World::stall(vec3 p,float angle){
    Frame local(*this,p,angle);
    // The west arcade has less depth between curb and columns.
    if(p.x<0)frame=glm::scale(frame,vec3(1,1,.824f));
    wall(vec3(0),2.68f,p.x<0?.84f:1.02f,0,1.02f);
    box({0,.48f,0},{2.61f,.94f,1},oak,Wood);
    box({0,.97f,0},{2.78f,.09f,1.18f},pale,Wood);
    for(float s:{-1.f,1.f}){
        for(int i=0;i<6;i++)
            box({s*1.31f,.077f+i*.153f,0},{.041f,.139f,.977f},i%2?oak*.91f:pale*.89f,Wood);
        for(float z:{-.47f,.47f})box({s*1.33f,.47f,z},{.073f,.96f,.079f},dark,Wood);
        box({s*1.375f,.52f,0},{.02f,.361f,.369f},rgb(0xa23522),Cloth);
        sign({s*1.394f,.52f,0},vec2(.325f),6,rgb(0xffd18a),s*PI*.5f);
    }
    for(int i=0;i<12;i++)box({i*.22f-1.22f,.48f,.52f},{.029f,.89f,.026f},dark,Wood);
    for(float x:{-1.24f,1.24f}){
        box({x,1.34f,-.38f},{.1f,2.7f,.11f},dark,Wood);
        faceBarrier({x,1.34f,-.38f},{.1f,2.7f,.11f});
        roofBeam({x,2.63f,-.48f},{x,2.31f,.89f},.052f,oak,Wood);
        // Hang under the rear half of the awning, clear of the footway.
        lantern({x,2.401f,.337f},.409f,true,PlumSpray);
    }
    beam({-1.47f,2.316f,.785f},{1.47f,2.316f,.785f},.038f,dark,Wood);
    beam({-1.47f,2.721f,-.612f},{1.47f,2.721f,-.612f},.033f,dark,Wood);
    vec3 fabric=p.z>14?rgb(0x59776f):p.z<-14?rgb(0x3c6070):p.z<0?rgb(0xc38135):rgb(0xaa4932);
    for(int i=0;i<8;i++){
        float x=1.45f*(i/4.f-1);
        vec3 c=i%2==1?rgb(0xe8d8b5):fabric;
        auto canopy=[&](float u,float v){
            float drape=sinf(u*2*PI)*.013f-.055f*sinf(v*PI);
            return vec3(x+.3625f*u,2.351f+.399f*v+drape,.792f-1.417f*v);
        };
        auto scallop=[&](float u){return vec3(x+.3625f*u,2.149f-.071f*sinf(u*PI),.833f+.021f*sinf(u*PI));};
        for(int j=0;j<6;j++){
            float u=j/6.f,v=(j+1)/6.f;
            for(int r=0;r<3;r++){
                vec3 a=canopy(u,r/3.f),b=canopy(v,r/3.f);
                vec3 end=canopy(v,(r+1)/3.f),start=canopy(u,(r+1)/3.f);
                panel(a,b,end,start,c,Cloth);
                roofQuad(pos(a),pos(b),pos(end),pos(start));
            }
            vec3 a=scallop(u),b=scallop(v);
            panel(a,b,canopy(v,0),canopy(u,0),c,Cloth);
            panel(a+dz(.006f),b+dz(.006f),b+up(.018f)+dz(.006f),a+up(.018f)+dz(.006f),
                  rgb(0xcda367),Cloth);
        }
    }
    for(int j=-1;j<=1;j++){
        vec3 q(j*.83f,1.02f,0);
        smoothGrid(*this,q,1,24,pale,Wicker,[&](int i,int j){
            vec3 axis=radial(i*PI/12);
            return PointNormal{q+axis*(.286f+.089f*j)+up(.18f*j),axis-up(.494f)};
        });
        for(int n=0;n<3;n++){
            float r=.308f+.036f*n;
            branch(q+up(.03f+.071f*n),q+up(.051f+.072f*n),r,r+.009f,rgb(0x9b6032),Wood,16);
        }
        for(int n=0;n<16;n++){
            vec3 d=radial(2*PI*n/16.f);
            beam(q+d*.284f,q+up(.189f)+d*.375f,.009f,rgb(0xc79c64),Blind,true);
        }
        oval(q+up(.16f),vec3(.369f,.068f,.369f),dark);
        for(int i=0;i<17;i++){
            vec3 v=q+radial(2.4f*i)*(.081f*sqrtf(float(i)))+up(.36f-.007f*i);
            vec3 c=j==-1?rgb(0xffad44):j==0?rgb(0xbf3b29):rgb(0xa5b55f);
            float scale=.95f+.078f*cosf(1.83f*i+j);
            oval(v,vec3(.085f,j==0?.084f:.096f,.085f)*scale,c*rnd(.83f,1.08f),Peel,i*1.73f,Fruit);
            vec3 t=radial(i*2.4f),u=radial(i*2.4f+1.57f);
            vec3 leaf=v+up(.101f*scale)+t*.008f;
            beam(v+up(.057f),leaf,.0035f,dark,Wood,true);
            if((3*i+j+1)%5<2){
                vec3 mid=leaf+t*.047f+up(.021f),tip=leaf+t*.101f+up(.009f);
                for(float s:{-1.f,1.f}){
                    vec3 rim=mid+u*(s*.022f)-up(.011f);
                    panel(leaf,mid,rim,leaf,rgb(0x728839),Grass);
                    panel(mid,tip,rim,mid,rgb(0x5f7833),Grass);
                }
            }
        }
    }
}
void World::landscape(){
    for(float s:{-1.f,1.f}){
        // The paving, shallow drainage channel and granite coping form
        // one walking grade. There is deliberately no surface in the canal.
        land::plane(*this,{s*(bank+14),lane,0},28,101);
        box({s*(bank+14),-.32f,0},{28,2.48f,101},rgb(0x7d8281),Bricks);
        box({s*(bank+14.38f),.924f,0},{27.23f,.152f,101},rgb(0xadb0a9),Paving);
        for(int i=-50;i<=50;i++){
            coping(*this,s,i,rgb(0xbfc0b7)*rnd(.87f,1.07f));
            if(i%2==0){
                box({s*(bank+.05f),.55f,i+.5f},{.16f,.094f,2},stone,Rock);
            }
        }
        for(float z:{-49.f,49.f}){
            box({s*14,1.82f,z},{21,1.64f,.32f},rgb(0xe8e0cc),Plaster);
            box({s*14,2.72f,z},{21,.18f,.51f},rgb(0x465369),Trim);
            barrier({s*14,1.905f,z},{21,1.81f,.42f});
        }
        for(float z:docks){
            if(z==9.8f&&s>0)continue;
            // Six granite treads and the lip of the quay form one run.
            steps.push_back({{s*(bank-1.32f),.23f,z},{s,0},2.83f,.22f,.11f,7,"浣花埠"});
            for(int i=0;i<6;i++){
                float y=.89f-.11f*i;
                box({s*(bank-.11f-.22f*i),.5f*(y-.094f),z},{.22f,y+.094f,2.83f},stone*rnd(.98f,1.27f),Rock);
            }
            for(float v:{z-1.52f,z+1.52f}){
                beam({s*2.41f,-.28f,v},{s*2.41f,.78f,v},.132f,dark);
                for(int i=0;i<3;i++)
                    beam({s*2.41f,.55f+i*.055f,v},{s*2.41f,.591f+i*.055f,v},.143f,rgb(0xc59967));
            }
        }
    }
    for(float z:{-54.f,54.f}){
        land::box(*this,{0,-1,z},{30,4,7},stone,Bricks);
        // The ridges now skirt the exposed granite plinths. Leave the
        // approaches and the lower galleries clear of the uneven crown.
        mound(*this,{z<0?-4.7f:6.4f,1,z*1.10f},z<0?3.47f:2.04f);
    }
}
void World::details(){
    // A catenary of hand-strung lanterns at the approaches to the bridges.
    for(float z:{-37.6f,-22.6f,-7.9f,7.3f,20.76f,37.2f}){
        bool high=z>20&&z<22;
        auto point=[&](float t){
            float lift=z==-22.6f?.974f*glm::smoothstep(.25f,1.f,-t):
                       high?.82f*glm::smoothstep(.25f,.91f,t):0.f;
            return vec3(6.076f*t,(high?5.93f:4.72f)+1.43f*t*t+lift,z+.63f*t-(high?1.58f:0.f));
        };
        for(int j=0;j<24;j++){
            float t=j/12.f-1;
            beam(point(t),point(t+1/12.f),.014f,dark,Wood,true);
            if(j%2==0&&j>0&&!(high&&j==12))
                lantern(point(t),j%4==0?.86f:.68f,j%6==2,j%4==0?PlumSpray:PlainPaper);
        }
        // Each end is tensioned on an iron bracket fixed to the masonry
        // or to a short mast over a single-storey eave.
        for(float s:{-1.f,1.f}){
            vec3 a=point(s);
            bool window=(s<0&&z==-22.6f)||(s>0&&high);
            float anchor=window?7.027f:(s<0&&z==7.3f)?3.814f:std::min(a.y-.278f,6.685f);
            vec3 b{6.513f*s,anchor,a.z};
            beam(a,b+up(a.y-b.y),.031f,dark,Metal);
            beam(b,b+up(a.y-b.y+.076f),.029f,dark,Metal);
            float mount=window?(s<0?6.587f:6.811f):7.684f;
            if(z==-7.9f)mount=6.603f;
            if(z==7.3f&&s>0)mount=7.765f;
            if(high&&s<0)mount=6.866f;
            beam(b,{mount*s,b.y,b.z},.031f,dark,Metal);
            beam(b+up(.298f),b+dx(s*std::min(.647f,mount-6.52f)),.019f,dark,Metal);
        }
    }
    for(int side:{-1,1}){
        float s=float(side);
        for(float z:{-44.f,-33.f,-23.f,-11.f,-5.f,5.5f,13.7f,19.7f,35.f,41.f}){
            if((s<0&&z==19.7f)||(s>0&&z==13.7f))continue;
            vec3 p(s*(bank+.17f),lane,z+s*.52f);
            wall(p,.26f,.26f,0,2.9875f);
            box(p+up(1.43f),{.14f,2.89f,.14f},dark,Wood);
            box(p+up(.2f),{.31f,.4f,.31f},stone,Rock);
            box(p+vec3(-s*.37f,2.72f,0),{1.22f,.11f,.094f},oak,Wood);
            faceBarrier(p+vec3(-s*.37f,2.72f,0),{1.22f,.11f,.094f});
            beam(p+up(2.14f),p+vec3(-s*.56f,2.73f,0),.048f,dark,Wood,true);
            box(p+up(2.94f),{.24f,.095f,.24f},rgb(0xe4a24d),Gold);
            int motif=z<-14?LotusMark:z<14?PlumSpray:RiverWaves;
            lantern(p+vec3(-.85f*s,2.67f,0),1.05f,false,motif);
        }
        for(float z:{-41.f,-20.14f,-7.12f,7.63f,15.79f,23.31f,39.41f}){
            if(s<0&&z==-20.14f)z+=.423f; // Leave the full doorway of the wine shop clear.
            float x=s>0&&z==7.63f?6.96f:6.29f;
            // Preserve the approach to the open shopfronts. The smaller
            // jar shares the flower pot's offset and stays out of the sill.
            if(z==-41.f)z+=1.15f;
            if(z==7.63f)z+=s>0?.90f:.5f;
            if(z==23.31f&&s<0)z+=.42f;
            vase({s*x,lane,z},rnd(.74f,1.1f),true);
            vase({s*(x-.02f),lane,z-.65f},.71f,false);
        }
        for(int i=0;i<3;i++){
            vec3 t(s*(i==1?15.82f:15.3f),1,i*20.f-14.f);
            // Leave a clear path from the tea house's back door to the
            // southern trailhead, including the turn around the last stool.
            if(s<0&&i==1)t={-15.37f,lane,4.20f};
            parasol(t,1.52f,(i+side+1)%3);
            branch(t+up(.724f),t+up(.831f),.796f,.834f,oak,Wood,20);
            for(int j=0;j<20;j++){
                auto rim=[&](int k){return t+up(.831f)+radial(k*PI/10)*.834f;};
                panel(t+up(.831f),rim(j+1),rim(j),rim(j),oak,Wood);
            }
            beam(t,t+up(.75f),.14f,dark);
            wall(t,1.41f,1.41f,0,.831f);
            teapot(*this,t+up(.835f)+dx(.359f*s),PI*.5f);
            for(int k=0;k<4;k++){
                vec3 v=t+radial(k*PI*.5f)*1.12f;
                beam(v,v+up(.44f),.175f,oak);
                beam(v+up(.43f),v+up(.51f),.254f,dark);
                wall(v,.45f,.45f,0,.51f);
                vec3 cup=t+radial(k*PI*.5f)*.62f+up(.831f);
                branch(cup,cup+up(.069f),.032f,.054f,rgb(0xf8f4ed),Lacquer,10);
                beam(cup+up(.055f),cup+up(.062f),.05f,rgb(0xb16b31),Lacquer);
            }
        }
    }
    for(vec3 p:{vec3(5.97f,1,10.1f),vec3(-5.836f,1,17.41f),vec3(-5.863f,1,-9.989f),vec3(6.08f,1,-35.98f)})
        stall(p,p.x>0?-PI*.5f:PI*.5f);
    umbrellaStand(*this,{-5.916f,1,12.142f},PI*.5f,0);
    umbrellaStand(*this,{6.107f,1,-15.671f},-PI*.5f,1);
    boat({2.25f,.01f,15.05f},-.093f,true);
    // Centre the cargo boat in the bay. Keep both the stone arch and
    // the first step at Taohua clear for a wader passing either end.
    boat({-2.25f,.01f,4.94f},.08f,false);
    boat({2.19f,.01f,-9.2f},3.19f,true);
    // Leave room for a swimmer between the outer gunwale and the quay.
    boat({-2.17f,.01f,-21.4f},.11f,true);
    boat({-2.18f,.01f,39.92f},3.14f,true);
    boat({2.28f,.01f,-44.5f},.08f,false);
    // Small floating wish lights among water lilies.
    for(int i=0;i<18;i++){
        float x=(i%2?1.f:-1.f)*rnd(1.24f,2.86f),z=rnd(-40,44);
        if(std::abs(z)<3||std::abs(z-27)<3||std::abs(z+28)<3)continue;
        bool blocked=false;
        for(const auto& hull:hulls)if(hull.contains({x,z},.672f))blocked=true;
        for(float dock:docks)if(std::abs(z-dock)<1.731f&&std::abs(x)>2.167f)blocked=true;
        if(blocked)continue;
        // Leave room for a float to pass the outer mooring post.
        for(float dock:docks)if(std::abs(x)>2.f&&std::abs(z-dock)<1.95f)
            z=dock+glm::sign(z-dock)*2.36f;
        vec3 p(x,.053f,z);
        Frame pad(*this,p,i*2.39996f);
        // Keep all folds, the reed base and the light on one anchor.
        hook=pos(vec3(0));hook.y=-2.f;
        motion=100;
        // A reed float crosses the waterline. Two offset crowns of folded
        // paper cup the light, with a darker crease along each fold.
        beam(up(-.107f),up(.006f),.149f,rgb(0x644732),Wood);
        beam(up(-.011f),up(.008f),.154f,rgb(0xb68645),Cloth);
        beam(up(0),up(.106f),.052f,rgb(0xe9ab60),Lacquer);
        oval(up(.144f),{.038f,.075f,.038f},rgb(0xffedab),Glow);
        for(int ring=0;ring<2;ring++)for(int k=0;k<8;k++){
            float a=k*PI*.25f+ring*PI*.125f;
            vec3 outward=radial(a),side=radial(a+PI*.5f);
            vec3 color=ring?rgb(0xffbc66):i%3==1?rgb(0xfc9871):rgb(0xf36c57);
            float tip=ring?.178f:.108f;
            float spread=ring?.075f:.191f;
            smoothGrid(*this,up(.1f),4,2,color*(.966f+.031f*sinf(7.5f*k)),Glow,[&](int c,int j){
                float u=c-1.f,t=j*.25f;
                float width=.013f*(1-t)+.002f+(ring?.056f:.084f)*sinf(t*PI);
                float radius=.038f+spread*t;
                float h=.008f+tip*(.48f*t+.52f*t*t)+width*.293f*u*u;
                vec3 q=outward*radius+side*(u*width)+up(h);
                vec3 n=up(spread)-outward*tip*(.48f+1.04f*t)-side*(.72f*u*spread);
                return PointNormal{q,n};
            });
        }
        light(up(.146f),.47f);
        motion=0;hook=vec3(0);
    }
}

void World::tree(vec3 p,float h,int variant){
    Frame local(*this,p);
    const bool willow=variant==1,flower=variant==0,far=variant==3;
    const bool waterside=std::abs(p.x)<6;
    if(!far)wall(vec3(0),.48f,.48f,0,.68f*h);
    if(waterside)treePit(*this,p,h);
    vec3 bark=rgb(0x554237)*rnd(.87f,1.18f);
    const vec3 leaf=flower?rgb(0xf3b8b9):willow?rgb(0x85a358):rgb(0x598449);
    const Surface type=flower?Blossom:willow?Willow:Leaves;
    // Work in units of tree height. Lean waterside trunks over the quay,
    // leaving a consistent pedestrian clearance on the landward side.
    frame=glm::scale(frame,vec3(h));
    float phase=rnd(0,2*PI);
    vec3 lean=waterside?glm::normalize(dx(p.x<0?1:-1)+dz(rnd(-.71f,.71f))):radial(phase);
    vec3 bend=radial(phase+PI*.5f)*.028f;
    vec3 a=up(.232f)+lean*.031f,b=up(.437f)+lean*.067f+bend;
    vec3 c=up(.681f)+lean*.055f-bend,e=up(.851f)+lean*.071f;
    if(far){
        land::trunk(*this,vec3(0),b,.041f,.026f);
        land::trunk(*this,b,c,.026f,.018f);
        branch(vec3(0),b,.041f,.026f,bark,Bark,6);
        branch(b,c,.026f,.018f,bark,Bark,5);
        for(int i=0;i<5;i++){
            vec3 tip=c+radial(i*2.399f+phase)*rnd(.134f,.247f)+up(i*.078f-.126f);
            branch(b,tip,.015f,.007f,bark,Bark,4);
            vec3 shade=leaf*rnd(.71f,.97f);
            oval(tip,{.294f,rnd(.152f,.263f),.282f},shade,Leaves,i,Sprigs);
        }
        return;
    }
    // Continuous fluted trunk with a flared root collar. Reuse ring vertices
    // at bends so that looking up from ground level never exposes a seam.
    const vec3 points[]={up(-.012f),a*.037f,a*.123f,a*.361f,a*.609f,a,b,c,e};
    const float radius[]={.067f,.054f,.046f,.039f,.036f,.032f,.025f,.016f,.007f};
    limb(*this,points,radius,bark,waterside?16:11,waterside,true);
    for(int i=0;i<6;i++){
        float angle=2*PI*i/6;
        vec3 root=radial(angle)*std::min(rnd(.064f,.091f),.487f/h);
        if(waterside){
            vec3 q[]={root-up(.009f),root*.736f+up(.007f),
                      root*.56f+up(.029f),root*.36f+up(.072f)};
            float r[]={.006f,.011f,.012f,.008f};
            limb(*this,q,r,bark,6);
        }
    }
    auto leafSpray=[&](vec3 tip,float angle,float scale){
        vec3 size=vec3(rnd(.117f,.195f),rnd(.083f,.143f),rnd(.131f,.187f))*scale;
        vec3 shade=leaf*rnd(.66f,1.13f);
        oval(tip,size,shade,type,angle,Sprigs);
        if(!willow)return;
        // Drooping twigs vary in length and taper. Keep their lowest point
        // above a walker's eye even when the wind bends them towards shore.
        for(int i=0;i<5;i++){
            float t=angle+rnd(-1.9f,1.9f);
            vec3 root=tip+radial(t)*size.z*rnd(.38f,.9f);
            float len=std::min(root.y-2.19f/h,rnd(.136f,.374f));
            if(len<.062f)continue;
            vec3 reach=radial(t)*rnd(.021f,.062f);
            vec3 width=radial(t+rnd(.68f,2.39f))*rnd(.005f,.012f);
            auto twig=[&](float f){return root-up(f*len)+reach*sqrtf(f);};
            for(int j=0;j<3;j++){
                float v=j/3.f;
                vec3 x=twig(v),y=twig(v+1/3.f);
                vec3 u=width*(1-v*.31f),w=width*(.897f-v*.31f);
                panel(x-u,x+u,y+w,y-w,shade,Foliage,{1,1/3.f},{0,v});
            }
        }
    };
    int limbs=waterside?9:7;
    for(int i=0;i<limbs;i++){
        float f=i/float(limbs);
        float angle=phase+2.39996f*i+rnd(-.41f,.41f);
        vec3 dir=radial(angle);
        if(waterside){
            // Keep the long view down the centre of the river open.
            dir.x*=std::abs(p.x)<5?.71f:.88f;
            dir.z*=1.11f;
            // Train the riverside willow away from the covered walkway.
            if(willow&&p.z<-30.f&&dir.z>0)dir.z*=.285f;
            // Keep willow tips to one side of the upper gallery sight line.
            // Its trunk stays between the mooring steps and the market.
            if(willow&&p.x<0&&p.z>0&&dir.z>0)dir.z*=.38f;
        }
        vec3 start=f<.25f?glm::mix(a,b,.584f+1.62f*f):f<.76f?glm::mix(b,c,1.89f*(f-.25f)):glm::mix(c,e,3.19f*(f-.76f));
        vec3 knee=start+dir*rnd(.061f,.137f)+up(rnd(.059f,.126f));
        vec3 mid=knee+dir*rnd(.066f,.126f)+up(rnd(.01f,.092f));
        vec3 tip=mid+dir*.078f+up(rnd(.071f,.154f));
        vec3 path[]={start,knee,mid,tip};
        float widths[]={.021f-.008f*f,.014f-.005f*f,.007f,.001f};
        limb(*this,path,widths,bark,waterside?8:6,waterside);
        leafSpray(tip,angle,1.15f);
        // Small opaque interiors carry cast shadows. Their extent stays
        // inside a branching, porous silhouette made up of separate sprays.
        vec3 core=glm::mix(mid,tip,.785f);
        oval(core,{.071f,rnd(.033f,.059f),.068f},leaf*rnd(.78f,.98f),type,angle,Crown);
        for(int j:{-1,1}){
            vec3 fork=j<0?mid:knee+(mid-knee)*.49f;
            float t=angle+j*rnd(.57f,1.56f);
            vec3 joint=fork+radial(t)*rnd(.055f,.119f)+up(rnd(.018f,.082f));
            vec3 end=joint+radial(t-j*.63f)*rnd(.042f,.082f)+up(rnd(.044f,.118f));
            vec3 twig[]={fork,joint,end};
            const float taper[]={.007f,.004f,.001f};
            limb(*this,twig,taper,bark,5);
            leafSpray(end,t,rnd(.73f,1.08f));
            if(waterside){
                vec3 point=joint+radial(t+j*.774f)*.063f+up(.049f);
                branch(joint,point,.003f,.0006f,bark,Bark,4);
                leafSpray(point,t+.611f,.65f);
            }
        }
    }
    leafSpray(e,phase,1.07f);
}
#include "west_path.inl"

void World::garden(){
    // Open gaps in the canopy on the canal axis keep the tower and moon visible.
    tree({-4.13f,1,20.2f},6.17f,0);
    tree({4.17f,1,24.05f},5.84f,1);
    tree({-4.14f,1,11.46f},5.43f,1);
    tree({4.07f,1,7.11f},5.86f,0);
    tree({-5.927f,1,-4.61f},7.7f,0);
    tree({4.32f,1,-8.22f},6.93f,1);
    tree({-4.12f,1,-13.86f},6.62f,2);
    tree({4.13f,1,-20.75f},6.4f,0);
    tree({-4.11f,1,-31.81f},7.17f,1);
    tree({4.36f,1,39.43f},7.22f,2);
    tree({-4.1f,1,34.05f},6.87f,0);
    for(float side:{-1.f,1.f}){
        for(int i=0;i<9;i++){
            float z=i*10.74f-42;
            bambooBed(*this,side,z);
            // A pair of clumps leaves a clear ring around the tree.
            // Plant smaller varieties under the bowed upper balconies.
            bool sheltered=std::any_of(decks.begin(),decks.end(),[&](const Deck& d){
                return d.height>3.f&&d.height<5.8f&&d.area.contains({side*18.413f,z},.43f);
            });
            float h=rnd(5.6f,9.1f);
            tree({side*18.413f,1,z},sheltered?2.25f+.053f*h:h,i%3==0?0:2);
            for(int k=0;k<10;k++){
                float row=k<5?1.336f:-1.336f;
                vec3 p(side*rnd(18.31f,18.66f),1,z+row+rnd(-.156f,.156f));
                vec3 stem=radial(rnd(0,6.28f))*.284f+up(rnd(3.f,6.63f));
                stem.x=side*glm::clamp(side*(p.x+stem.x),18.16f,18.79f)-p.x;
                if(sheltered)stem.y*=.374f;
                vec3 col=rgb(0x789656)*rnd(.76f,1.1f);
                beam(p,p+stem,.047f,col,Bamboo);
                land::trunk(*this,p,p+stem,.047f,.047f);
                for(int j=0;j<4;j++){
                    float a=2.4f*j+k;
                    vec3 end=p+stem*(.542f+.148f*j);
                    vec3 tuft=end+radial(a)*rnd(.468f,.805f)+up(rnd(.22f,.705f));
                    branch(end,tuft,.018f,.005f,col,Bamboo,4);
                    for(int n=-1;n<=1;n++){
                        vec3 root=glm::mix(end,tuft,n*.15f+.775f);
                        vec3 tip=root+radial(a+n*.91f)*rnd(.334f,.79f)-up(rnd(.214f,.56f));
                        vec3 line=tip-root,side=glm::normalize(glm::cross(line,up(1)));
                        vec3 normal=glm::normalize(glm::cross(side,line));
                        float span=.229f+.033f*sinf(k*3.61f+n);
                        mat4 basis(vec4(side*span,0),vec4(line,0),vec4(normal*span,0),vec4(root,1));
                        add(BambooSpray,basis,col*(.917f+.088f*n),Grass);
                    }
                }
            }
        }
        for(int i=0;i<320;i++){
            float z=rnd(-47,47);
            if(std::abs(z)<2||std::abs(z-27)<2||std::abs(z+28)<2)continue;
            // The granite slabs are 986 mm long on a one-metre pitch.
            // Put the roots in the 14 mm joints, or along the wet channel.
            vec3 p(side*rnd(bank+.028f,bank+.323f),.991f,floorf(z)+.5f);
            if(i%3==0){
                float bed=roundf((z+42.f)/10.74f)*10.74f-42.f;
                p={side*rnd(18.12f,18.89f),1.207f,bed+glm::clamp(z-bed,-1.91f,1.91f)};
            }else if(i%3==2){
                p={side*(bank+.382f),.982f,z};
            }
            vec3 color=reed*rnd(.54f,1.03f);
            oval(p,vec3(.154f,rnd(.114f,.364f),.156f),color,Grass,i,Tuft);
            if(i%4==0)looseStone(*this,p+dz(.271f),i,stone*rnd(.7f,.94f));
            if(i%5==0){
                beam(p,p+up(.24f),.007f,moss,Grass,true);
                flower(p+up(.24f),.071f,rgb(0xffecab));
            }
        }
        for(float z:{-42.f,-18.6f,-6.f,3.01f,12.02f,19.4f,30.f,42.f}){
            for(int i=0;i<15;i++){
                vec3 p(side*rnd(2.56f,3.46f),rnd(.012f,.042f),z+rnd(-1.16f,1.16f));
                float r=rnd(.093f,.286f);
                lilyPad(p,r,i,rgb(0x6f9d59)*rnd(.78f,1.17f));
                if(i%5==0){
                    vec3 t=p+up(rnd(.14f,.34f));
                    beam(p,t,.012f,moss,WaterPlant,true);
                    flower(t,.152f,rgb(0xff96b4),true);
                }
            }
        }
    }
    for(int i=0;i<54;i++){
        vec3 p=radial(i*2.399f);
        p=vec3(32*p.x,0,62*p.z);
        if(std::abs(p.x)<14.f)p.x+=p.x<0?-14.f:14.f;
        if(p.x< -26.f&&p.z> -32.f&&p.z<11.f){
            p.x=-38.75f+1.4f*sinf(p.z);
            // The eastern face of Qiyun Peak occupies the old treeline.
            // Preserve the procedural sequence and grow these three trees
            // on either side of the cliff, away from the climbing holds.
            if(std::abs(p.z-ridge::summitZ)<10.f){
                p.x=-35.94f;
                p.z=p.z<ridge::summitZ-5.f?-26.17f:p.z<ridge::summitZ?-21.87f:2.35f;
            }
            p.y=west::slope(-p.x,p.z)-.61f;
        }
        tree(p,rnd(7.f,13.3f),3);
    }
    for(float side:{-1.f,1.f}){
        gutter(*this,side);
        // Wind-blown leaves collect in the edges of the gutter. Keep the
        // bridge ramps and landings clear, including the path to each boat.
        for(int k=0;k<89;k++){
            float z=-44.f+1.008f*k+.283f*cosf(k*5.13f);
            if(std::abs(z)<2||std::abs(z+28)<2||std::abs(z-27)<2)continue;
            for(int i=0;i<(k%6==1?7:2);i++){
                float a=k*2.41f+i*5.3f;
                float x=i==0?3.897f:4.443f+.102f*i+.078f*sinf(a);
                vec3 q{x*side,1.009f,z+.21f*sinf(a*3)};
                litter(*this,q,.044f+.009f*sinf(a),a*2,k+i);
            }
        }
        gardenFence(*this,side);
        for(float z:{-43.f,-33.f,-23.f,-11.43f,-5.82f,4.82f,13.96f,21.33f,29.44f,37.51f,44.32f})
            mooring(*this,side,z+side*.62f);
        int k=side>0?0:2;
        for(float z:{-36.f,-30.79f,-20.f,-12.11f,-4.1f,5.24f,12.47f,18.14f,24.02f,35.92f,42.15f}){
            bankFlowers(*this,side,z+side*.544f,k%4);
            k+=3;
        }
    }
    endGardens(*this);
    auto saved=gen;
    gen.seed(516319);
    west::build(*this);
    gen=saved;
}
#include "foothills.inl"

void World::hills(){
    Woodland wood;
    // Rounded rectangular contours keep the slopes outside even the furthest
    // houses. Staggered foothills and overlapping crests close the horizon
    // from the roofline as well as from a walking camera.
    for(int layer=0;layer<3;layer++){
        int segments=layer==0?416:320;
        int bands=layer==0?13:9;
        // From the summit we can look down behind the two nearest ridges.
        // Continue their contours down to the next range, using wider bands
        // on the far slope. Keep the original uphill samples unchanged.
        int extent=bands+(layer<2?5:0);
        auto point=[&](int i,int j){
            float a=2*PI*((i+segments)%segments)/segments;
            float t=j<=bands?j/float(bands):1.f+.12f*(j-bands);
            float s=sinf(a),c=cosf(a);
            float shape=powf(sq(c*c*c)+sq(s*s*s),-1.f/6.f);
            float ca=c*shape,sa=s*shape;
            float phase=layer*2.073f;
            float fold=.089f*sinf(6*a+phase)+.041f*cosf(11*a-phase)+.013f*sinf(23*a+t);
            float r=27.5f+layer*27.f+(31.f+7.f*layer)*t+fold*(19*t+layer*13);
            float relief=1+.281f*cosf(5*a+phase+.82f*t)+.147f*sinf(11*a-phase+1.77f*t)
                           +.068f*cosf(19*a+4.f*t)+.033f*sinf(42*a+5.4f*t);
            float height=(14.8f+11.5f*layer)*relief;
            float profile=powf(std::max(.005f,sinf(1.967f*t)),1.49f);
            float valley=1-.681f*powf(std::abs(s),12.f);
            float h=height*profile*valley+(layer==0?.44f:-2.6f);
            vec3 p{ca*r,h,sa*(r+26.f)};
            // Leave a cutting by the plinth. Without the clearance between
            // contour rows a corner of the ridge grows through the south
            // gallery, right at the outer corner of its lower balcony.
            if(layer==0&&p.z>50.f){
                const auto& plan=pagoda::south;
                float skirt=std::max(std::abs(p.x-plan.center.x)-plan.width(0),
                                     p.z-plan.center.y-plan.rear(0));
                float cut=1.f-glm::smoothstep(.84f,4.76f,skirt);
                p.y=glm::mix(h,std::min(h,plan.base-.42f),cut);
            }
            return p;
        };
        // Smooth vertex normals across adjacent triangles, including the
        // seam at the end of a ring and the renderer's culling-block edges.
        auto sample=[&](int i,int j){
            vec3 p=point(i,j);
            vec3 along=point(i+1,j)-point(i-1,j);
            vec3 across=point(i,j+1)-point(i,j-1);
            vec3 n=glm::normalize(glm::cross(along,across));
            vec3 tint=glm::mix(rgb(0x496f59),rgb(0x71868c),layer*.41f);
            tint*=.921f+.079f*n.y+.027f*sinf(.153f*p.x+.136f*p.z);
            return Vertex{p,n,{p.x,p.z},vec4(tint,float(Hill))};
        };
        std::vector<Vertex> previous(extent+1),next(extent+1);
        for(int j=0;j<=extent;j++)previous[j]=sample(0,j);
        for(int i=0;i<segments;i++){
            for(int j=0;j<=extent;j++)next[j]=sample(i+1,j);
            for(int j=0;j<extent;j++){
                land::patch(*this,previous[j],next[j],next[j+1],previous[j+1]);
            }
            float eddy=.813f*sinf(.212f*i)+.572f*cosf(.131f*i+layer);
            if(layer==0){
                // Keep the existing procedural sequence for the town and
                // gates built after the hillside. The grove has its own seed.
                if(i%3&&std::abs(previous[10].p.x)>13)gen.discard(2);
                if(i%2==0)wood.stand(*this,0,1.79f+eddy,previous,next);
                if(i%3==0)wood.stand(*this,0,5.76f+1.76f*eddy,previous,next);
                if(i%3==2)wood.stand(*this,0,9.83f+eddy,previous,next);
            }else{
                if(layer==1&&i%5==2)wood.stand(*this,1,4.15f+eddy,previous,next);
                if(i%(3+layer)==1)wood.stand(*this,layer,6.93f+.77f*eddy,previous,next);
            }
            previous.swap(next);
        }
    }
}
}


