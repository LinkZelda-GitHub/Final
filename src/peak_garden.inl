// Included inside peak.cpp. Every plant takes root on the same clipping
// polygons used by the character. Leave a clear run up the fault and a
// clear sight line from the wind dial back towards the river.
float ledgeAt(World& w,vec3 p){
    float y=0;
    for(const auto& d:w.decks)
        if(d.height>y&&d.area.contains({p.x,p.z},.0001f))y=d.height;
    return y;
}
vec3 perch(World& w,float x,float z){
    vec3 p{x,0,axis+z};
    p.y=ledgeAt(w,p);
    return p;
}

// Broken horizontal tiers of needles. Dome, apron and ragged rim share the
// same silhouette, including when looking down through the crown in flight.
void needles(World& w,vec3 centre,vec3 reach,vec3 col){
    auto& mesh=w.block(centre).mesh;
    auto vertex=[&](vec3 dir,float spread,float lift){
        vec3 point=dir*spread+up(lift);
        vec3 normal=glm::normalize(dir*(.64f*spread)+up(lift));
        return Vertex{centre+point*reach,normal,{spread,4.31f+.57f*lift},vec4(col,float(Pine))};
    };
    Vertex top=vertex({},0,1),bottom=vertex({},0,-.54f);
    const int n=8;
    Vertex rim[n],ring[n];
    float phase=w.rnd();
    for(int i=0;i<n;i++){
        vec3 d=radial(phase+i*(2*PI/n))*w.rnd(.84f,1.17f);
        rim[i]=vertex(d,.997f,w.rnd(-.26f,.19f));
        ring[i]=vertex(d,.56f,w.rnd(.44f,.86f));
    }
    for(int i=0;i<n;i++){
        int j=(i+1)%n;
        mesh.tri(top,ring[j],ring[i]);
        mesh.quad(ring[i],ring[j],rim[j],rim[i]);
        mesh.tri(rim[i],rim[j],bottom);
    }
}

void pine(World& w,vec3 p,float h,float azimuth){
    vec3 lean=radial(azimuth),side=radial(azimuth+PI*.5f);
    float r=.044f*h;
    vec3 green=rgb(0x405d39)*w.rnd(.82f,1.12f);
    for(int i=0;i<6;i++){
        vec3 d=radial(i*PI/3)*r;
        vec3 joint=p+d*1.48f+up(.47f*r);
        vec3 end=joint+d*w.rnd(1.12f,2.9f)-up(.59f*r);
        if(ledgeAt(w,end)!=p.y)continue;
        w.branch(p+up(1.13f*r),joint,r*.62f,r*.39f,bark,Bark,5);
        w.branch(joint,end,r*.4f,r*.09f,bark,Bark,5);
    }
    float sway=w.rnd(.34f,.82f);
    vec3 base=p-up(.083f),bend=p+up(h*.327f)+lean*(r*.73f);
    vec3 elbow=p+h*(up(.56f)+lean*sway*.468f+side*.052f);
    vec3 fork=p+h*(up(.79f)+lean*sway*.571f);
    vec3 tip=p+h*(up(.98f)+lean*sway*.843f-side*.059f);
    vec3 trunk[]={base,bend,elbow,fork,tip};
    for(int i=0;i<4;i++){
        vec3 d=glm::normalize(trunk[i+1]-trunk[i])*(.52f*r);
        float first=r*(1.19f-.25f*i),last=r*(.87f-.22f*i);
        w.branch(trunk[i]-d,trunk[i+1]+d,first,last,bark);
        land::trunk(w,trunk[i],trunk[i+1],first,last);
    }
    // A wind-broken lower bough and two forks reaching beyond the wall.
    vec3 snag=bend+(.17f*side+lean*.115f+up(.106f))*h;
    w.branch(bend,snag,.44f*r,.092f*r,bark,Bark,5);
    w.branch(glm::mix(bend,snag,.76f),snag+(.065f*lean+up(.038f))*h,.17f*r,.04f*r,bark,Bark,5);
    for(int i=0;i<6;i++){
        float a=azimuth+(i%2==0?1.f:-1.f)*w.rnd(.63f,2.f);
        vec3 direction=radial(a),lateral=radial(a+PI*.5f);
        float extent=(i==5?.094f:w.rnd(.276f,.469f))*h;
        vec3 anchor=glm::mix(trunk[1+i/2],trunk[2+i/2],i%2==0?.164f:.634f);
        vec3 d=direction*extent+lean*h*.068f;
        vec3 joint=anchor+.617f*d+up(h*w.rnd(-.064f,.009f));
        vec3 cap=anchor+d+up(h*(.075f-.003f*i));
        w.branch(anchor,joint,.524f*r,.287f*r,bark,Bark,5);
        w.branch(joint,cap,.315f*r,.148f*r,bark,Bark,5);
        float radius=h*w.rnd(.224f,.387f);
        vec3 reach{radius,.321f*radius,radius*w.rnd(.76f,1.13f)};
        needles(w,cap,reach,green*(.74f+.066f*i));
        vec3 spur=joint+lateral*.211f*h+up(.093f*h);
        w.branch(joint,spur,.18f*r,.049f*r,bark,Bark,5);
        needles(w,spur,reach*.714f,green*.91f);
        if(i%2)w.oval(cap,reach*.78f,green,Willow,0,Crown);
    }
    needles(w,tip,{.33f*h,.107f*h,.295f*h},green*1.12f);
}

void pineGarden(World& w){
    const struct {float x,z,h,angle;} garden[]={
        {-48.57f,-2.77f,4.48f,-1.38f}, {-50.85f, 2.74f,3.64f, 2.12f},
        {-47.35f, 5.25f,3.82f, 1.09f}, {-44.86f,-4.59f,3.47f,-.97f},
        {-42.74f,-6.62f,4.83f,-.36f}, {-51.15f,-6.69f,3.92f,-2.26f},
        {-42.32f, 3.52f,3.73f, .46f},  {-44.63f, 6.71f,4.81f, 1.34f},
        {-39.26f,-3.72f,3.01f,-.54f},  {-40.12f, 5.64f,2.78f, .63f},
        {-40.24f,-10.23f,4.14f,-.73f}, {-49.17f,-9.29f,4.31f,-1.58f},
        {-52.84f,-.93f,5.43f, 2.68f},  {-51.13f, 8.15f,4.11f,1.41f},
        {-38.81f, 7.59f,4.62f, 1.12f}, {-37.54f,-5.22f,3.24f,-.27f},
        {-36.79f, 4.15f,3.87f, .63f},  {-46.42f,11.73f,5.11f,1.21f},
        {-38.81f,-11.90f,4.47f,-.46f}, {-50.72f,-13.12f,4.12f,-2.11f},
        {-40.62f, 11.61f,5.73f,1.17f}, {-45.14f,14.68f,4.26f, 1.38f},
    };
    for(auto tree:garden){
        vec3 p=perch(w,tree.x,tree.z);
        if(p.y>0)pine(w,p,tree.h,tree.angle);
    }
}
// Curved fern fronds. The same leaf material as the valley floor cuts the
// individual pinnae, follows the wind and changes colour with the seasons.
void fern(World& w,vec3 p,float size,float angle){
    for(int i=0;i<6;i++){
        float a=angle+i*2.4f;
        vec3 dir=radial(a)*w.rnd(.28f,.96f)*size;
        vec3 wing=radial(a+PI*.5f)*(.166f*size);
        vec3 c=lichen*w.rnd(.82f,1.36f);
        float height=size*w.rnd(.32f,.74f);
        auto leaf=[&](float t,float side){
            float spread=.134f+.82f*sinf(PI*powf(t,.78f));
            return p+wing*(side*spread)+dir*t+up(height*t*(2.48f-1.68f*t));
        };
        for(int j=0;j<4;j++){
            float t=.25f*j;
            w.panel(leaf(t,-1),leaf(t,1),leaf(t+.25f,1),leaf(t+.25f,-1),c,Foliage,{1,.25f},{0,t});
        }
    }
}

// Fresher fractures along a worn lip. Keep these small enough to step over
// without disturbing the animation or hiding the character's boots.
void flake(World& w,vec3 p,vec3 size,float angle){
    const int n=6;
    vec3 top=p+up(size.y),brick=granite*w.rnd(.84f,1.19f);
    vec3 a[n],b[n];
    for(int i=0;i<n;i++){
        vec3 off=radial(angle+i*(2*PI/n))*size*w.rnd(.77f,1.08f);
        a[i]=p+off-up(size.y*.81f);
        b[i]=p+off*w.rnd(.44f,.81f)+up(size.y*w.rnd(.41f,.93f));
    }
    for(int i=0;i<n;i++){
        int j=(i+1)%n;
        w.panel(a[i],b[i],b[j],a[j],brick,Crag,{1,1},{-2,0});
        facet(w,b[i],top,b[j],brick*1.09f,Crag);
        // A flake can overhang an exposed cliff. Keep its facets above
        // the underlying ground so they can be stood on from either side.
        w.roofQuad(a[i],b[i],b[j],a[j]);
        w.roofQuad(b[i],top,b[j],b[j]);
    }
}

void undergrowth(World& w){
    for(int i=0;i<385;i++){
        float x=w.rnd(-54.8f,-36.09f),z=w.rnd(-14.7f,14.7f);
        if(std::abs(z)<1.29f||(x>-43.2f&&std::abs(z+8.86f)<.77f))continue;
        vec3 p=perch(w,x,z);
        if(p.y<12)continue;
        float a=w.rnd(0,2*PI),s=w.rnd(.58f,1.23f);
        if(i%5==0)fern(w,p,s*.66f,a);
        if(i%3==0)flake(w,p,vec3(.39f,.121f,.31f)*s,a);
        if(i%8==1){
            vec3 r=vec3(.69f,.53f,.63f)*s;
            w.oval(p+up(r.y*.54f),r,lichen,i%24==1?Blossom:Willow,a,Sprigs);
        }
        for(int j=0;j<3;j++){
            vec3 point=p+radial(a+j*2.4f)*(j*.217f);
            if(ledgeAt(w,point)==p.y)
                w.oval(point,vec3(.196f,w.rnd(.114f,.382f),.213f)*s,lichen*w.rnd(.84f,1.41f),Grass,a+j,Tuft);
        }
    }
}
// A bedding seam has a sunlit shelf, a broken face and a darker underside.
// On the direct route the projection is limited to finger depth. Larger
// ledges off the route catch small patches of soil and saxifrage.
void seam(World& w,vec3 p,vec3 out,float half,float height,float depth,float slope){
    vec3 tangent=glm::cross(out,up(1));
    vec3 tint=granite*w.rnd(.83f,1.182f);
    std::array<vec3,4> last;
    for(int i=0;i<=6;i++){
        float u=(i-3)/3.f;
        float shape=sqrtf(std::max(0.f,1-u*u));
        vec3 q=p+tangent*(u*half)+up(slope*half*u+w.rnd(-.119f,.132f)*height);
        float edge=depth*w.rnd(.872f,1.067f)*shape;
        std::array<vec3,4> line{{
            q+up(height*.418f)-out*.118f,
            q+up(height*.324f)+out*edge,
            q-up(height*.013f)+out*(edge*.813f),
            q-up(height*w.rnd(.42f,.87f))-out*.112f
        }};
        if(i==0||i==6)line.fill(q-out*.128f);
        if(i>0){
            for(int k=0;k<3;k++){
                vec3 col=tint*(1.243f-.238f*k)*w.rnd(.87f,1.11f);
                if(i==1)facet(w,last[k],line[k],line[k+1],col,Crag);
                else if(i==6)facet(w,last[k],line[k],last[k+1],col,Crag);
                else w.panel(last[k],line[k],line[k+1],last[k+1],col,Crag,{1,1},{-2,0});
            }
        }
        last=line;
    }
}

void saxifrage(World& w,vec3 p,vec3 out,float size){
    vec3 tangent=glm::cross(out,up(1));
    vec3 tint=w.rnd()<.47f?rgb(0xffe4bf):rgb(0xf5a5ab);
    for(int i=0;i<6;i++){
        float a=i*(2*PI/6);
        vec3 d=tangent*cosf(a)+out*sinf(a);
        vec3 wing=glm::cross(d,up(1))*(size*.17f);
        vec3 tip=p+(d*.61f+up(.32f))*size;
        vec3 middle=glm::mix(p,tip,.57f)+up(.19f*size);
        vec3 green=lichen*w.rnd(.79f,1.36f);
        w.panel(p,middle-wing,tip,middle+wing,green,Willow);
    }
    for(int i=0;i<3;i++){
        vec3 head=p+size*(tangent*((i-1)*.39f)+up(w.rnd(.64f,.983f))+out*w.rnd(.08f,.45f));
        vec3 stem=tangent*(.027f*size);
        w.panel(p-stem,p+stem,head+stem,head-stem,lichen,Willow);
        for(int k=0;k<5;k++){
            float a=k*(2*PI/5)+i;
            vec3 upright=up(.86f)-out*.51f;
            vec3 d=tangent*cosf(a)+upright*sinf(a),side=upright*cosf(a)-tangent*sinf(a);
            vec3 tip=head+size*(d*.184f+out*.072f),wing=side*(size*.072f);
            vec3 mid=glm::mix(head,tip,.67f);
            w.panel(head,mid-wing,tip,mid+wing,tint,Petal);
        }
        vec3 bead=head+out*(size*.028f);
        facet(w,bead-stem*2.f,bead+stem*2.f,bead+up(.069f*size),rgb(0xe6ad38),Petal);
    }
}

void trailingIvy(World& w,vec3 p,vec3 out,float length){
    vec3 tangent=glm::cross(out,up(1));
    float phase=w.rnd(-PI,PI),bend=w.rnd(-.34f,.34f);
    vec3 last=p;
    int count=int(length*9)+3;
    for(int i=1;i<=count;i++){
        float t=i/float(count);
        float width=(.076f-.036f*t)*w.rnd(.81f,1.18f);
        vec3 q=p+out*(.047f+.052f*sinf(PI*t))-up(length*t)+
               tangent*(.057f*sinf(t*6.11f+phase)+length*t*bend);
        vec3 stem=tangent*.007f;
        w.panel(last-stem,last+stem,q+stem,q-stem,lichen*.76f,Willow);
        vec3 d=tangent*(i%2==0?1.f:-1.f)+up(w.rnd(-.43f,.27f));
        vec3 mid=q+(d*.93f+out*.63f)*width;
        vec3 tip=mid+(d*.73f-up(1.04f))*width,side=(d*.38f+up(.68f))*width;
        vec3 colour=lichen*w.rnd(.76f,1.41f);
        vec3 l=mid-side,r=mid+side,base=q+up(.03f);
        vec3 left=glm::mix(base,l,.52f)-side*.35f;
        vec3 right=glm::mix(base,r,.52f)+side*.34f;
        w.panel(q,left,l,tip,colour*.91f,Willow);
        w.panel(q,tip,r,right,colour,Willow);
        last=q;
    }
}

void cliffGarden(World& w,const std::vector<CliffEdge>& edges){
    for(auto edge:edges){
        vec3 tangent=glm::normalize(edge.b-edge.a),out=glm::cross(up(1),tangent);
        float width=glm::length(edge.b-edge.a);
        for(float d=w.rnd(.21f,.81f);d<width-.12f;d+=w.rnd(.68f,1.62f)){
            vec3 p=edge.a+tangent*d;
            if(std::abs(p.z-axis)<1.f||std::abs(p.z-ridge::stream-.72f)<1.28f)continue;
            if(ledgeAt(w,p-out*.24f)!=p.y||ledgeAt(w,p+out*.23f)>p.y-.65f)continue;
            vec3 root=p-out*.157f;
            float size=w.rnd(.61f,1.23f);
            flake(w,root,{.338f*size,.137f*size,.369f*size},d);
            if(w.rnd()<.76f){
                w.oval(root+up(.061f),vec3(.274f,.266f,.236f)*size,lichen,Grass,d,Tuft);
                trailingIvy(w,p+up(.049f),out,w.rnd(.269f,1.397f));
            }
            if(w.rnd()<.47f)saxifrage(w,root+up(.068f),out,.188f*size);
            float drop=w.rnd(.437f,4.7f);
            vec3 joint=p-up(drop);
            if(ledgeAt(w,joint+out*.233f)>joint.y-.24f)continue;
            seam(w,joint,out,w.rnd(.214f,.69f),.32f*size,.153f*size,w.rnd(-.32f,.19f));
            if(w.rnd()<.42f)fern(w,joint+up(.075f)+out*.083f,.397f*size,d);
        }
    }
    // The large quartz beds continue through the climbable strip in small
    // broken flakes. Change their direction and spacing from ledge to ledge.
    float bottom=ridge::top;
    for(auto ledge:ledges){
        int k=0;
        for(float y=bottom+.475f;y<ledge.top-.28f;y+=w.rnd(.438f,.879f)){
            float offset=(k++%2?1.f:-1.f)*w.rnd(.119f,.456f);
            float slope=w.rnd(-.418f,.093f);
            vec3 p={ledge.face,y,axis+offset};
            seam(w,p,dx(1),w.rnd(.136f,.373f),w.rnd(.064f,.154f),w.rnd(.037f,.061f),slope);
            if(k%3==0)continue;
            vec3 shoulder=p+dz(copysignf(w.rnd(.58f,.79f),offset))+up(slope*.63f);
            seam(w,shoulder,dx(1),w.rnd(.231f,.446f),.168f,.107f,slope);
            vec3 pocket=shoulder+dx(.063f)+up(.046f);
            if(w.rnd()<.33f)trailingIvy(w,pocket,dx(1),w.rnd(.341f,.784f));
            if(w.rnd()<.51f)saxifrage(w,pocket,dx(1),w.rnd(.127f,.207f));
            else w.oval(pocket,vec3(.129f,.178f,.134f),lichen,Grass,y,Tuft);
        }
        bottom=ledge.top;
    }
}
