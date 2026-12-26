// Model member definitions. Included only by traveler.cpp inside its private namespace.
// Each plate is a continuous curved panel plus a bevelled rim. The relief
// callback takes transverse position [-1,1], height [0,1] and offset in metres.
// Winding is derived once, so the mirrored pair shares an outward-facing edge.
void Model::plate(Joint j,Surface mat,unsigned enamel,Surface edge,unsigned rim,
                  int nx,int ny,const Relief& point){
    vec3 tangent=point(.1f,.5f,0)-point(-.1f,.5f,0);
    vec3 rise=point(0,.61f,0)-point(0,.39f,0);
    vec3 normal=point(0,.5f,.001f)-point(0,.5f,0);
    bool reverse=glm::dot(glm::cross(rise,tangent),normal)<0;
    constexpr float across=.926f,along=.055f;
    patch(j,mat,enamel,nx,ny,false,reverse,[&](float a,float b,int,int){
        return point(across*(2*a-1),along+(1-2*along)*b,.0026f);
    });
    int count=2*(nx+ny);
    patch(j,edge,rim,count,3,true,!reverse,[&](float,float,int i,int row){
        // Counterclockwise perimeter in panel coordinates, from left to right
        // at the bottom. Fold the trim back behind the face for a solid edge.
        float u=-1,v=0;
        if(i<nx)u+=2.f*i/nx;
        else if(i<nx+ny){u=1;v=float(i-nx)/ny;}
        else if(i<2*nx+ny){u=1-2.f*(i-nx-ny)/nx;v=1;}
        else v=1-float(i-2*nx-ny)/ny;
        constexpr float profile[4]={0,.41f,.98f,1.f};
        constexpr float relief[4]={.0026f,.0039f,.0012f,-.0038f};
        float t=profile[row];
        return point(u*glm::mix(across,1.f,t),glm::mix(along+(1-2*along)*v,v,t),relief[row]);
    });
}

// Preserve the contact hull used by Foot::lockGround. Build the welt, the
// stiffened toe and the counter up from it, all rotating about the same ankle.
void Model::boots(float s){
    Joint sole=s<0?SoleL:SoleR,leg=s<0?LegL:LegR;
    float x=hipX*s;
    auto last=[=](vec3 p,float a,float){
        p.x=x+p.x*(1.f+.184f*cosf(a));
        p.y+=.016f*ease(-.128f,-.198f,p.z)+.006f*ease(.042f,.070f,p.z);
        return p;
    };
    loft(sole,ActorBoot,0x442e28,{{.000f,.002f,.002f,-.067f},{.000f,.045f,.126f,-.067f},
        {.007f,.049f,.132f,-.067f},{.014f,.052f,.132f,-.065f}},28,last);
    loft(sole,ActorBoot,0xb27a49,{{.011f,.052f,.132f,-.065f},{.016f,.054f,.133f,-.065f},
        {.022f,.054f,.133f,-.065f},{.029f,.052f,.131f,-.065f}},28,last);
    loft(sole,ActorBoot,0xffcf85,{{.019f,.0545f,.1335f,-.065f},{.026f,.055f,.134f,-.065f},
        {.029f,.054f,.133f,-.065f},{.031f,.049f,.127f,-.065f}},28,last);
    constexpr std::array<Row,9> upper{{
        {.026f,.052f,.130f,-.065f},{.046f,.053f,.129f,-.064f},
        {.057f,.052f,.121f,-.058f},{.068f,.050f,.107f,-.046f},
        {.081f,.048f,.091f,-.031f},{.096f,.046f,.076f,-.016f},
        {.112f,.045f,.063f,-.005f},{.129f,.044f,.053f,.001f},{.147f,.043f,.052f,.001f}
    }};
    auto shape=[&](float a,float y,float depth){
        vec3 p=last(profile(upper,y).at(a),a,0);
        return p+depth*vec3(sinf(a),0,-cosf(a));
    };
    patch(sole,ActorBoot,saddle,28,13,true,false,[&](float u,float v,int,int){
        float a=tau*u,y=.026f+.121f*v;
        float crease=.0014f*sinf(99*y+3*a)*ease(.03f,.104f,y);
        return shape(a,y,crease);
    });
    // A rounded toe cap with a horn-coloured leading edge and two steel studs.
    auto toe=[&](float u,float v,float d){
        float a=u*(1.16f-.41f*v);
        float y=.03f+(.052f-.016f*sq(u))*v;
        return shape(a,y,.0015f+d)+up(v*v*d*1.7f);
    };
    plate(sole,ActorBoot,0x96613c,ActorBone,lining,12,5,toe);
    for(float side:{-1.f,1.f})
        oval(sole,Gold,paleGold,toe(.77f*side,.78f,.005f),{.0039f,.004f,.004f},7,4);
    // A second piece wraps around the heel. The light chevron is visible when
    // walking away from the camera, even with the entire lane in shade.
    auto heel=[&](float u,float v,float d){
        float a=PI+1.29f*u;
        float y=.029f+(.064f+.021f*sq(1-u*u))*v;
        return shape(a,y,.0017f+d);
    };
    plate(sole,ActorBoot,0xbb7340,ActorBoot,rawhide,12,5,heel);
    auto backstay=[&](float u,float v,float d){
        float a=PI+u*(.32f-.09f*sinf(v*PI));
        return shape(a,.032f+.099f*v,.0078f+d);
    };
    plate(sole,ActorBoot,walnut,ActorBoot,honey,6,5,backstay);
    for(float side:{-1.f,1.f}){
        cord(sole,ActorBone,bone,.0034f,{heel(.78f*side,.69f,.005f),heel(.49f*side,.6f,.007f),
            heel(.31f*side,.48f,.006f),backstay(.08f*side,.32f,.005f)},5,2);
        oval(sole,Gold,paleGold,heel(.52f*side,.32f,.006f),{.004f,.005f,.004f},7,4);
    }
    oval(sole,Gold,brass,backstay(0,.62f,.005f),{.0088f,.009f,.004f},9,5);
    oval(sole,ActorBone,bone,backstay(0,.62f,.008f),{.005f,.005f,.003f},8,4);
    // Overlapping tongue and diagonally crossed leather lacing.
    auto tongue=[&](float u,float v,float d){
        float a=u*(.47f+.082f*sinf(PI*v));
        return shape(a,.081f+.059f*v,.003f+d)+up(d);
    };
    plate(sole,ActorBoot,walnut,ActorBoot,honey,6,5,tongue);
    for(int i=0;i<3;i++){
        for(float side:{-1.f,1.f}){
            float v=.11f+.25f*i;
            cord(sole,ActorBoot,i==1?bone:rawhide,.0026f,{tongue(.92f*side,v,.005f),
                tongue(0,v+.094f,.007f+(side>0?.002f:0.f)),tongue(-.92f*side,v+.201f,.005f)},5,2);
        }
    }
    // Flexible leather at the moving ankle, folded over the boot shaft.
    auto center=[=](vec3 p,float a,float){
        return p+dx(x)+up(.004f*sinf(2*a+.28f));
    };
    loft(leg,ActorBoot,walnut,{{.083f,.045f,.060f,-.006f},{.107f,.052f,.063f,-.003f},
        {.119f,.056f,.067f,-.003f},{.132f,.057f,.064f,-.001f},
        {.147f,.056f,.061f,.001f},{.154f,.048f,.057f}},22,center);
    loft(leg,ActorBoot,honey,{{.118f,.057f,.068f,-.003f},{.134f,.059f,.067f,-.001f},
        {.137f,.056f,.062f,-.001f}},22,center);
    vec3 buckle{x+s*.056f,.127f,-.019f};
    cord(leg,Gold,paleGold,.0031f,{buckle+vec3(0,-.011f,-.013f),buckle+vec3(0,.011f,-.013f),
        buckle+vec3(.002f*s,.011f,.013f),buckle+vec3(.002f*s,-.011f,.013f),
        buckle+vec3(0,-.011f,-.013f)},6);
}

void Model::greaves(float s){
    Joint leg=s<0?LegL:LegR;
    float x=hipX*s;
    constexpr std::array<Row,10> shaft{{
        {.102f,.039f,.051f,-.001f},{.132f,.047f,.052f},{.17f,.052f,.057f,.002f},
        {.227f,.051f,.058f,.004f},{.294f,.057f,.066f,.011f},{.33f,.065f,.081f,.012f},
        {.386f,.076f,.093f,.013f},{.423f,.075f,.09f,.009f},{.46f,.071f,.082f,.003f},
        {.479f,.067f,.077f}
    }};
    auto calf=[&](float a,float y,float r){
        vec3 p=profile(shaft,y).at(a);
        return p+dx(x)+r*vec3(sinf(a),0,-cosf(a));
    };
    patch(leg,ActorBoot,0x835034,22,20,true,false,[&](float u,float v,int,int){
        float a=u*tau,y=.102f+.377f*v;
        float bunch=.0038f*ease(.26f,.16f,y)*sinf(y*173+1.1f*cosf(a+.71f));
        return calf(a,y,bunch);
    });
    auto band=[&](float y,float high,float slant,float r,Surface mat,unsigned color){
        patch(leg,mat,color,24,2,true,false,[&](float u,float v,int,int){
            float a=u*tau;
            return calf(a,y+v*high+slant*sinf(a*s+.3f),r+.0016f*sinf(v*PI));
        });
    };
    band(.142f,.035f,.009f,.004f,ActorBoot,saddle);
    band(.153f,.006f,.009f,.006f,ActorBoot,lining);
    band(.233f,.032f,-.044f,.004f,ActorBoot,walnut);
    band(.236f,.004f,-.044f,.005f,ActorBoot,rawhide);
    band(.306f,.031f,.043f,.005f,ActorBoot,saddle);
    band(.329f,.004f,.043f,.007f,ActorBoot,rawhide);
    band(.389f,.028f,.003f,.006f,ActorBoot,walnut);
    band(.397f,.006f,.003f,.008f,ActorBoot,rawhide);
    band(.421f,.037f,-.006f,.004f,ActorFur,lining);
    band(.444f,.012f,-.006f,.005f,ActorFur,wool);
    // Overlapping fluted shin plates, lower down the ankle and wider at the knee.
    for(int i=0;i<3;i++){
        auto lamella=[&](float u,float v,float d){
            float y=.144f+i*.085f+.114f*v+.037f*u*u-.009f*i*u*u;
            float a=(1.018f+.11f*v+.042f*i)*u;
            float ridge=.012f*sq(1-std::abs(u));
            return calf(a,y,.008f+.012f*(1-v)+ridge+d);
        };
        plate(leg,ActorPlate,i==1?scute:steel,i==2?Gold:ActorPlate,i==2?brass:nickel,10,5,lamella);
        for(float side:{-1.f,1.f})
            oval(leg,Gold,paleGold,lamella(side*.78f,.23f,.004f),{.004f,.004f,.004f},7,3);
    }
    // Back seam and retaining studs are readable from the chase camera.
    auto spine=[&](float u,float v,float d){
        return calf(PI+u*(.348f-.128f*v),.146f+.265f*v,.0068f+d);
    };
    plate(leg,ActorBoot,saddle,ActorBoot,rawhide,6,8,spine);
    for(int level=0;level<3;level++){
        vec3 spot=spine(0,.131f+.378f*level,.005f);
        oval(leg,Gold,brass,spot,{.0081f,.0081f,.0037f},8,4);
        oval(leg,ActorBone,bone,spot+dz(.0032f),{.004f,.004f,.002f},6,3);
    }
    auto knee=[&](float u,float v,float d){
        float arc=u*(.54f+.59f*sinf(v*PI));
        float y=.431f+.149f*v+.045f*u*u*(1-1.43f*v);
        float bulge=sinf(PI*v);
        float radius=.081f+.008f*bulge+.017f*sq(1-std::abs(u))*bulge+d;
        return vec3(x+.002f*s+sinf(arc)*radius,y,-.009f-radius*cosf(arc));
    };
    plate(leg,ActorPlate,blued,Gold,brass,12,9,knee);
    for(float dir:{-1.f,1.f}){
        sweep(leg,ActorBone,bone,{{knee(.82f*dir,.64f,.006f),.002f},
            {knee(.51f*dir,.477f,.007f),.008f},{knee(.09f*dir,.311f,.005f),.002f}},6,4,.43f,up(1));
        oval(leg,Gold,paleGold,knee(.73f*dir,.79f,.006f),{.004f,.004f,.004f},7,3);
    }
}

// The non-dominant side carries a flared three-tier pauldron. Keep the other
// shoulder lighter. The sleeve weights let the crown follow the collarbone.
void Model::armour(float s){
    Joint upper=s<0?SleeveL:SleeveR,fore=s<0?ForeL:ForeR,hand=s<0?HandL:HandR;
    float x=armX*s;
    bool high=s<0;
    int layers=high?3:2;
    for(int i=0;i<layers;i++){
        int tier=layers-1-i;
        auto cap=[&](float u,float v,float d){
            float a=u*(1.67f+.13f*v);
            float scallop=.013f*sq(cosf(PI*u*1.48f))*(1-v);
            float width=.088f-.008f*tier+(high?.008f:0.f)-.012f*v*v;
            float h=1.317f-.048f*tier-.024f*(1-u*u)*(1-v)-scallop;
            float crown=tier==0?v*v*v:0.f;
            float radius=width+d+.009f*(1-v)+.006f*(1-std::abs(u));
            return vec3(x+s*(radius*cosf(a)-.056f*crown),h+
                        (.109f-.017f*tier-.025f*u*u)*v+d*crown,
                        (radius+.014f-.051f*crown)*sinf(a)-.005f*tier);
        };
        unsigned color=tier==0?patina:tier==1?blued:steel;
        plate(upper,ActorPlate,color,tier==1?ActorPlate:Gold,tier==1?nickel:brass,18,8,cap);
        for(float sign:{-1.f,1.f}){
            oval(upper,Gold,paleGold,cap(.815f*sign,.232f,.004f),{.0052f,.0053f,.0051f},8,4);
            if(tier>0)continue;
            std::vector<Node> ridge;
            for(int j=0;j<=7;j++){
                float t=j/7.f;
                ridge.push_back({cap((.086f+.67f*t)*sign,.241f+.382f*t,.004f),
                                 .001f+.0045f*sinf(PI*t)});
            }
            sweep(upper,ActorBone,lining,ridge,6,1,.65f,up(1));
        }
        if(tier==0){
            // A three-sided ivory feather bezel around a polished green cabochon.
            for(int k=-1;k<=1;k++){
                auto blade=[&](float u,float v,float d){
                    float f=(k==0?.126f:.106f)*(.19f+.81f*sinf(v*PI));
                    float angle=.387f*k*v+f*u;
                    return cap(angle,.19f+(.68f-.142f*std::abs(k))*v,.0047f+.006f*sq(1-u*u)+d);
                };
                plate(upper,ActorBone,k?lining:bone,Gold,brass,4,5,blade);
            }
            vec3 stud=cap(0,.198f,.015f);
            oval(upper,Gold,brass,stud,{.006f,.014f,.014f},9,5);
            oval(upper,ActorLeather,jade,stud+dx(.005f*s),{.005f,.009f,.009f},9,5);
        }
    }
    if(high){
        // Two swept points of carved horn make the silhouette asymmetric.
        for(int i=0;i<2;i++){
            float h=.025f*i;
            vec3 anchor{s*(armX+.079f),1.336f+h,.043f-.054f*i};
            sweep(upper,ActorBone,lining,{{anchor,.023f},
                {anchor+vec3(.024f*s,.017f,.009f),.021f},
                {anchor+vec3(.04f*s,.042f,.017f),.011f},
                {anchor+vec3(.039f*s,.073f-.018f*i,.039f),.00054f}},10,3,.60f,dz(1));
            oval(upper,Gold,brass,anchor,{.017f,.013f,.025f},10,5,Z(s*.42f));
        }
    }
    // Leather forearm guards, chased steel lames and a half glove. The glove
    // ends just before the finger hinges so flexion remains visible.
    auto center=[=](vec3 p,float,float){return p+dx(x);};
    loft(fore,ActorLeather,walnut,{{.829f,.026f,.03f},{.835f,.034f,.036f},
        {.865f,.037f,.042f},{.928f,.046f,.052f},{.982f,.054f,.058f},
        {1.001f,.051f,.054f},{1.003f,.044f,.048f}},20,center);
    for(int i=0;i<3;i++){
        float y=.834f+i*.069f,r=.037f+.0094f*i;
        auto cuff=[=](vec3 p,float a,float){return p+dx(x)+up((.006f-.003f*i)*sinf(a));};
        loft(fore,ActorLeather,i==0?rawhide:saddle,{{y,r,r+.006f},
             {y+.004f,r+.0018f,r+.007f},{y+.021f,r+.0028f,r+.008f},
             {y+.024f,r+.0008f,r+.006f}},18,cuff);
        loft(fore,Gold,brass,{{y+.015f,r+.003f,r+.0086f},{y+.019f,r+.0038f,r+.009f}},18,cuff);
    }
    for(int tier=0;tier<2;tier++){
        auto gauntlet=[&](float u,float v,float d){
            float a=u*1.14f;
            float r=.046f+tier*.01f+.007f*v+.008f*(1-std::abs(u))+d;
            float y=.806f+.081f*tier+.107f*v+.032f*sq(u)*(1-v);
            return vec3(x+s*r*cosf(a),y,(r+.007f)*sinf(a)+.004f);
        };
        plate(fore,ActorPlate,tier?patina:steel,Gold,brass,10,6,gauntlet);
        for(float sign:{-1.f,1.f})
            oval(fore,Gold,paleGold,gauntlet(.758f*sign,.32f,.005f),{.004f,.004f,.004f},7,3);
    }
    loft(hand,ActorLeather,0x563829,{{.75f,.014f,.032f,-.004f},
        {.753f,.02f,.039f,-.005f},{.776f,.025f,.041f,-.005f},
        {.799f,.023f,.037f,-.004f},{.825f,.02f,.03f},{.845f,.027f,.033f}},16,center);
    loft(hand,ActorLeather,honey,{{.751f,.019f,.038f,-.005f},
        {.759f,.023f,.041f,-.005f}},16,center);
    auto glove=[&](float u,float v,float d){
        return vec3(x+s*(.024f-.006f*u*u+d),.764f+.058f*v-.007f*u*u,
                    -.003f+(.029f-.012f*v)*u);
    };
    plate(hand,ActorLeather,saddle,ActorLeather,lining,6,4,glove);
    for(int i=-1;i<=1;i++)
        oval(hand,Gold,paleGold,glove(i*.64f,.24f,.0031f),{.003f,.0032f,.0032f},6,3);
}

// A short, lined mantle sits above the coat, outside the moving arm plates.
// Long clumps establish the outline. Smaller split tips vary in length and
// rake around the collar, and share the same tangent as the underlying fur.
void Model::mantle(){
    auto fold=[](float a,float t,float bias){
        float ca=cosf(a),sa=sinf(a),crest=sinf(PI*t);
        float point=ease(.75f,.993f,ca);
        float dip=point*(.072f+.011f*sinf(4*a+.5f));
        float y=1.395f+.066f*t-.012f*cosf(a+.29f)-dip*(1-t);
        y+=(.0078f*sinf(3*a+.8f*t)-.0047f*cosf(5*a-2.6f*t))*(1-.39f*t);
        float r=.093f+.015f*crest-.022f*t+.021f*ca*ca*(1-t);
        float h=.0039f*cosf(5.2f*PI*t+2*a-.52f*sinf(3*a));
        return vec3((r+h+bias)*sa,y,-.006f-(r+.043f*point*(1-t)+h+bias)*ca);
    };
    patch(Chest,ActorCloth,vermilion,40,21,true,false,
          [&](float u,float v,int,int){return fold(tau*u,v,0);});
    // Turn the top edge under the neck. The shaded inner roll closes
    // the shell even when the head tips forward or the camera looks down.
    patch(Chest,ActorCloth,0x973623,48,6,true,false,
        [&](float u,float v,int,int){
            float a=tau*u;
            vec3 inner(.035f*sinf(a),1.453f,-.005f-.038f*cosf(a));
            return glm::mix(fold(a,1,0),inner,v)+up(.0075f*sinf(v*PI));
        });
    for(int i=0;i<2;i++){
        std::vector<Node> ridge;
        for(int j=0;j<=40;j++){
            float a=j*tau/40;
            float v=.219f+.355f*i+.097f*sinf(2*a+.29f+i);
            ridge.push_back({fold(a,v,.0015f),.0087f+.0028f*cosf(3*a+i)});
        }
        sweep(Chest,ActorCloth,i?0xcf5433:0xae3b24,ridge,7,1,.71f,up(1));
    }
    std::vector<vec3> seam;
    for(int i=0;i<=48;i++)seam.push_back(fold(tau*i/48,.064f,.0019f));
    cord(Chest,ActorCloth,lining,.0026f,seam,5);
    auto pelt=[](float u,float v,float depth){
        float a=.276f+u*(tau-.552f);
        float front=std::max(0.f,cosf(a)),back=std::max(0.f,-cosf(a));
        float rough=.0035f*sinf(13*a)+.0029f*cosf(9*a+.8f);
        // Describe a sloping shawl in section. The top rolls smoothly down
        // from the neck instead of having the profile of a vertical tube.
        float muscle=ease(0.f,1.f,v);
        float width=.217f-.026f*front+.018f*sinf(3*a+.27f);
        float w=glm::mix(width,.067f,muscle)+depth+rough*(1-v);
        float d=glm::mix(.104f+.084f*front+.036f*back,.071f,muscle)+depth+rough*(1-v);
        float bottom=1.365f+.017f*sq(sinf(a))-.034f*front-.069f*back+rough;
        float top=1.464f+.009f*cosf(2*a+.31f)-.012f*front;
        float height=glm::mix(bottom,top,v)+.017f*sinf(v*PI)+.004f*sinf(5*a+2*v);
        return vec3(w*sinf(a),height,-d*cosf(a));
    };
    patch(Chest,ActorFur,0xb29168,50,8,false,false,
          [&](float u,float v,int,int){return pelt(u,v,0);});
    for(int tier=0;tier<3;tier++){
        int count=tier==0?43:tier==1?39:32;
        for(int i=0;i<count;i++){
            float f=frac(.6180339f*(i+1)+tier*.32f);
            float wave=sinf(7.371f*i+2.14f*tier);
            float u=(i+.33f+.24f*wave)/count;
            float a=.276f+u*(tau-.552f);
            float slide=.014f*sinf(2*a+.61f)+.0089f*wave;
            vec3 axis(sinf(a),0,-cosf(a)),across(cosf(a),0,sinf(a));
            float h=tier*.205f+.05f;
            float jitter=.067f*sinf(11.72f*i+.4f);
            vec3 root=pelt(u,.441f+h+jitter,.002f);
            vec3 mid=pelt(u+slide*.52f,.209f+h+jitter,.011f+.004f*tier);
            mid+=up(.005f+.004f*wave+.007f*tier);
            vec3 end=pelt(u+slide,.026f+h+jitter*.41f,.008f+.005f*tier);
            end+=axis*(.011f+.014f*f)+across*(.006f*wave);
            end-=up((.011f+.024f*f)*(1-.18f*tier));
            float r=(.021f+.0095f*f)*(1-.098f*tier);
            unsigned tint=tier==0?(i%4==0?0xc59a69:0xd5b181):i%4==0?0xf1dbb4:tier==1?0xe5c99b:wool;
            size_t start=mesh.v.size();
            vec3 crown=glm::mix(root,mid,.61f)+up(.007f)+axis*.001f;
            vec3 bend=glm::mix(mid,end,.59f)+axis*.0037f+up(.0045f);
            sweep(Chest,ActorFur,tint,{{root,.012f},{crown,r*.88f},{mid,r},
                  {bend,r*.68f},{end,.0019f}},7,2,.763f,across);
            // The silhouette follows separate locks, but light turns gently
            // over the underlying mass of fur, including the split ends.
            auto groom=[&](size_t offset,int width,int rows,float soften){
                for(size_t ix=offset;ix<mesh.v.size();ix++){
                    float v=float((ix-offset)/width)/rows;
                    float u=float((ix-offset)%width)/(width-1);
                    auto& vert=mesh.v[ix];
                    vec3 pile=unit(axis*(.55f+.52f*v)+up(1.01f-.79f*v));
                    vert.n=bind[ix].n=unit(glm::mix(vert.n,pile,soften));
                    float m=.782f+.298f*ease(.04f,.81f,v)+.075f*sinf(tau*u+.51f*wave);
                    vert.tint*=vec4(m,m,m,1);
                }
            };
            groom(start,8,8,.688f);
            for(int k=-1;k<=1;k++){
                float rake=sinf(i*2.31f+k*4.17f+tier*.417f);
                vec3 lift=up(.003f+.003f*tier)+axis*(r*.624f);
                vec3 tip=end+up(.004f*wave+.011f*rake)-axis*(.0034f*rake-.005f)
                         +across*(.012f*k+.007f*wave);
                vec3 p=mid+across*(r*.57f*k);
                vec3 q=bend+across*(r*.419f*k+.003f*rake);
                size_t base=mesh.v.size();
                sweep(Chest,ActorFur,k!=1?tint:0xf0d9b1,
                      {{crown,.0034f},{p+lift,.0053f},{q+lift,.0042f},
                       {glm::mix(q+lift,tip,.65f)+up(.0025f),.0024f},{tip,.00019f}},3,1,.463f,across);
                groom(base,4,4,.758f);
            }
        }
    }
    vec3 pin(-.060f,1.341f,-.185f);
    M3 axes=Y(.23f)*X(-.36f);
    oval(Chest,ActorLeather,walnut,pin,{.036f,.035f,.013f},15,6,axes);
    oval(Chest,Gold,brass,pin-axes*dz(.009f),{.032f,.032f,.009f},16,6,axes);
    oval(Chest,ActorPlate,blued,pin-axes*dz(.014f),{.027f,.026f,.008f},16,6,axes);
    for(int i=0;i<8;i++){
        float a=i*PI*.25f;
        oval(Chest,Gold,paleGold,pin+axes*vec3(.021f*cosf(a),.021f*sinf(a),-.02f),
             {.0029f,.0049f,.0023f},7,3,axes*Z(a));
    }
    oval(Chest,ActorLeather,jade,pin-axes*dz(.021f),{.012f,.014f,.007f},13,6,axes);
}

// A shallow leather cuirass follows the tailored waist instead of a cylinder.
// The cross-body strap rides above the lacing and splits at the shoulder.
void Model::cuirass(){
    auto girdle=[](float a,float v,float d){
        float y=1.013f+(.148f+.036f*sq(cosf(a)))*v+.019f*cosf(2*a-.23f)*v;
        return jacket(a,y,.0055f+.004f*sinf(PI*v)+d,.26f);
    };
    patch(Trunk,ActorLeather,0x70412d,40,9,true,false,
          [&](float u,float v,int,int){return girdle(tau*u,v,0);});
    for(float v:{.21f,.914f,.993f}){
        std::vector<vec3> edge;
        for(int i=0;i<=40;i++)edge.push_back(girdle(i*tau/40,v,.002f));
        cord(Trunk,ActorLeather,v<.97f?rawhide:saddle,v<.97f?.0018f:.0049f,edge,5);
    }
    for(float sign:{-1.f,1.f}){
        auto facing=[&](float u,float v,float d){
            float a=sign*(.158f+.83f*(u*.5f+.5f)+.067f*sinf(v*PI));
            return girdle(a,.226f+.656f*v,.003f+d);
        };
        plate(Trunk,ActorLeather,0x96532f,ActorLeather,0xc88d5b,9,6,facing);
        auto guard=[&](float u,float v,float d){
            float a=sign*(1.31f+.223f*u);
            return girdle(a,.17f+.716f*v,.0024f+d);
        };
        plate(Trunk,ActorPlate,blued,Gold,brass,7,5,guard);
        for(int i=0;i<3;i++){
            vec3 stud=girdle(sign*.162f,.275f+.258f*i,.0067f);
            oval(Trunk,Gold,brass,stud,{.0064f,.0064f,.0031f},8,4);
            if(i==2)continue;
            cord(Trunk,ActorLeather,lining,.0026f,{stud-dz(.001f),
                girdle(.012f,.404f+.258f*i,sign>0?.009f:.012f),
                girdle(-sign*.162f,.533f+.258f*i,.008f)},5,2);
        }
    }
    // The upper breast guards are bound at the ribs, leaving a strip of
    // patterned silk visible along the front of the fitted coat.
    for(float sign:{-1.f,1.f}){
        auto breast=[&](float u,float v,float d){
            float f=.5f+.5f*u;
            float a=sign*(.223f+.984f*f+.152f*v);
            float low=1.175f+.063f*f-.024f*sinf(f*PI);
            float y=glm::mix(low,1.354f-.038f*f,v);
            return jacket(a,y,.012f+d+.006f*sinf(f*PI)*sinf(PI*v),.29f);
        };
        plate(Trunk,ActorPlate,scute,Gold,brass,10,9,breast);
        std::vector<vec3> fillet;
        for(int i=0;i<=10;i++)fillet.push_back(breast(i/5.f-1,.17f,.0031f));
        cord(Trunk,ActorPlate,nickel,.0019f,fillet,4);
        for(float u:{-.71f,.76f})
            oval(Trunk,Gold,paleGold,breast(u,.258f,.004f),{.004f,.004f,.004f},7,4);
    }
    // Reinforce the original red waist sash, with an articulated brass clasp.
    auto belt=[](float a,float t,float d){
        float y=.972f+.054f*t+.007f*sinf(a+.23f);
        return Row{y,.19f-.02f*t+d,.145f-.016f*t+d}.at(a);
    };
    patch(Pelvis,ActorLeather,walnut,38,3,true,false,
          [&](float u,float v,int,int){return belt(tau*u,v,.003f*sinf(v*PI));});
    for(float v:{.058f,.931f}){
        std::vector<vec3> line;
        for(int i=0;i<=38;i++)line.push_back(belt(tau*i/38,v,.0018f));
        cord(Pelvis,ActorLeather,honey,.0022f,line);
    }
    for(int i=0;i<12;i++){
        float a=tau*i/12+.414f;
        vec3 b=belt(a,.5f,.005f);
        oval(Pelvis,Gold,brass,b,{.005f,.005f,.005f},7,4);
    }
    auto clasp=[&](float u,float v,float d){
        return belt(.311f*u,-.11f+1.22f*v,.0057f+d);
    };
    plate(Pelvis,ActorPlate,blued,Gold,paleGold,12,5,clasp);
    oval(Pelvis,Gold,brass,clasp(0,.5f,.006f),{.02f,.023f,.006f},12,6);
    oval(Pelvis,ActorLeather,jade,clasp(0,.5f,.01f),{.014f,.016f,.005f},12,6);
    for(float sign:{-1.f,1.f}){
        for(float t:{.243f,.743f})
            oval(Pelvis,Gold,paleGold,clasp(.722f*sign,t,.005f),{.0038f,.0038f,.0038f},7,3);
        patch(Pelvis,ActorLeather,saddle,4,3,false,false,[&](float u,float v,int,int){
            return belt(.475f*sign+.085f*(2*u-1),v*1.198f-.098f,.007f+.004f*sinf(PI*v));
        });
    }
}

// Bound map scroll on the lower back, a small gourd against the front of
// the left skirt. Both travel with their support rather than the world axes.
void Model::fieldKit(){
    M3 roll=Z(.114f)*Y(-.062f);
    auto map=[&](float x,float y,float z){return vec3(-.012f,1.126f,.164f)+roll*vec3(x,y,z);};
    auto paper=[&](float a,float t,float r){
        float x=.296f*(t-.5f);
        float radius=.042f+.0024f*sinf(3*a+x*8)+.0016f*sinf(6*a-x*12);
        radius+=r-.0028f*expf(-sq((std::abs(x)-.091f)/.019f));
        return map(x,radius*sinf(a),radius*cosf(a));
    };
    patch(Trunk,ActorCloth,0xc7aa74,24,14,true,false,
          [&](float u,float v,int,int){return paper(tau*u,v,0);});
    for(float s:{-1.f,1.f}){
        float t=s>0?1.f:0.f;
        patch(Trunk,ActorBone,bone,24,2,true,s>0,[&](float u,float v,int,int){
            return glm::mix(paper(tau*u,t,0),map(.149f*s,0,0),v);
        });
        std::vector<vec3> spiral;
        for(int i=0;i<=36;i++){
            float r=.038f-.00092f*i,a=i*.44f;
            spiral.push_back(map(.1498f*s,r*sinf(a),r*cosf(a)));
        }
        cord(Trunk,ActorLeather,0xa87140,.0017f,spiral,4);
        float band=.5f+s*.307f;
        patch(Trunk,ActorLeather,walnut,20,3,true,false,[&](float u,float v,int,int){
            return paper(tau*u,band+(v-.5f)*.104f,.004f);
        });
        for(float edge:{-1.f,1.f}){
            std::vector<vec3> trim;
            for(int i=0;i<=20;i++)trim.push_back(paper(tau*i/20,band+edge*.047f,.0042f));
            cord(Trunk,ActorLeather,honey,.0017f,trim,5);
        }
        std::vector<vec3> ring;
        for(int i=0;i<=16;i++){
            float a=i*tau/16;
            ring.push_back(map(.091f*s+.0168f*copysignf(powf(std::abs(sinf(a)),.4f),sinf(a)),
                .013f*copysignf(powf(std::abs(cosf(a)),.4f),cosf(a)),.046f));
        }
        cord(Trunk,Gold,brass,.0039f,ring,6);
        cord(Trunk,Gold,paleGold,.0024f,{map(.091f*s,-.013f,.046f),map(.091f*s,.013f,.05f)},5);
        vec3 attach=map(.091f*s,.013f,-.037f);
        sweep(Trunk,ActorLeather,walnut,{{attach-up(.017f),.010f},
            {attach+up(.047f)-dz(.032f),.014f},
            {attach+up(.117f)-dz(.038f),.015f}},6,2,.31f);
    }
    // A glazed gourd is fastened by the neck to the leather belt.
    M3 axis=Z(-.167f)*X(-.158f);
    vec3 center(-.13f,.882f,-.173f);
    auto flask=[&](vec3 p,float,float){return center+axis*p;};
    loft(CoatL,ActorLeather,0x538b7e,{{-.069f,.006f,.005f},{-.067f,.022f,.017f},
        {-.058f,.034f,.029f},{-.042f,.045f,.037f},{-.018f,.049f,.041f},
        {.001f,.044f,.037f},{.018f,.028f,.026f},{.026f,.022f,.019f},
        {.039f,.032f,.028f},{.057f,.029f,.024f},{.066f,.016f,.015f},{.078f,.014f,.013f}},18,flask);
    loft(CoatL,Gold,brass,{{.065f,.019f,.019f},{.069f,.022f,.021f},
        {.08f,.021f,.02f},{.082f,.016f,.016f}},14,flask);
    loft(CoatL,ActorLeather,walnut,{{.078f,.012f,.012f},{.092f,.014f,.014f},
        {.094f,.002f,.002f}},12,flask);
    for(float h:{-.025f,-.017f,.023f,.029f}){
        std::vector<vec3> twine;
        for(int i=0;i<=18;i++){
            float r=h>0?.026f:.05f;
            twine.push_back(flask(Row{h,r,r*.848f}.at(tau*i/18),0,0));
        }
        cord(CoatL,ActorLeather,h>0?rawhide:walnut,.0035f,twine,6);
    }
    vec3 collar=flask({0,.029f,-.023f},0,0);
    cord(CoatL,ActorLeather,0xb68146,.0042f,{collar,collar+vec3(-.028f,.024f,.009f),
        {-.139f,.982f,-.133f},{-.127f,1.005f,-.115f}},6,3);
    oval(CoatL,Gold,paleGold,flask({0,-.021f,-.043f},0,0),{.009f,.014f,.004f},8,4,axis);
}
