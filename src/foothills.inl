// Paired tree profiles on the sampled slope. Cross the profiles at
// slightly different angles, so the skyline remains porous both along
// the valley and across it. No close foliage instances or additional pass.
namespace {
struct Woodland {
    std::mt19937 rng{711349};
    float random(float low,float high){
        return low+(high-low)*float(rng()>>8)/16777216.f;
    }
    // From high on the western escarpment we look down on the treetops
    // and the trunks. A crossed silhouette and even a single conical cap
    // lose their thickness at this angle. Round the crown over three rings,
    // taper its base to the stem and sink the trunk below the sampled bank.
    void upland(World& w,vec3 root,vec3 tip,vec3 tint,float h,float r,bool cedar,float phase){
        Mesh& mesh=w.block(root).mesh;
        vec3 foot=root-up(h*.32f),fork=glm::mix(root,tip,.47f);
        w.branch(foot,fork,r*.084f,r*.043f,rgb(0x4b392c),Bark,4);
        land::trunk(w,foot,fork,r*.084f,r*.043f);
        constexpr int sides=6;
        Vertex rings[3][sides];
        for(int k=0;k<3;k++)for(int i=0;i<sides;i++){
            float a=phase+i*(2*PI/sides)+.39f*k;
            float wave=.064f*sinf(3*a+phase)+.031f*cosf(5*a-2*phase);
            float y=(k==0?.293f:k==1?.529f:.799f)+wave;
            float radius=cedar?(k==0?.856f:k==1?.714f:.421f):(k==0?.685f:k==1?.916f:.695f);
            radius*=1+.161f*sinf(4*a-1.17f*phase);
            vec3 d=radial(a);
            vec3 p=glm::mix(root,tip,y)+d*(radius*r);
            vec3 n=glm::normalize(d+up(k==0?-.117f:k==1?.373f:1.08f));
            vec3 col=tint*(.74f+.147f*k+wave);
            rings[k][i]={p,n,{radius*.827f,4.f+y},vec4(col,float(Pine))};
        }
        Vertex peak{tip,up(1),{0,5},vec4(tint,float(Pine))};
        Vertex base{glm::mix(root,tip,.16f),-up(1),{0,4},vec4(.7f*tint,float(Pine))};
        for(int i=0;i<sides;i++){
            int j=(i+1)%sides;
            mesh.tri(rings[2][i],peak,rings[2][j]);
            for(int k=0;k<2;k++)
                mesh.quad(rings[k][i],rings[k+1][i],rings[k+1][j],rings[k][j]);
            mesh.tri(rings[0][i],rings[0][j],base);
            // The understorey breaks the intersection with the hillside
            // even when the grove lies outside the sun-shadow cascade.
            if(root.x> -54.f&&std::abs(root.z-ridge::summitZ)<35.f){
                auto fringe=[&](int k){
                    float a=phase+k*(2*PI/sides);
                    vec3 d=radial(a);
                    vec3 p=root+d*(r*(.367f+.139f*cosf(3*a)))-up(r*(.092f+.061f*sinf(2*a)));
                    return Vertex{p,glm::normalize(d+up(.48f)),{.69f,4.17f},vec4(tint*.71f,float(Pine))};
                };
                Vertex under{root-up(r*.62f),-up(1),{0,4},vec4(tint*.37f,float(Pine))};
                Vertex tuft{root+up(r*.223f),up(1),{.14f,4.36f},vec4(tint*.66f,float(Pine))};
                mesh.tri(tuft,fringe(j),fringe(i));
                mesh.tri(under,fringe(i),fringe(j));
            }
        }
    }
    void crown(World& w,vec3 root,float h,float r,bool cedar){
        Mesh& m=w.block(root).mesh;
        float phase=random(0,2*PI),v=cedar?2.f:0.f;
        vec3 tint=glm::mix(cedar?rgb(0x2e5442):rgb(0x537b45),rgb(0x8b9a4c),random(.07f,.673f));
        vec3 tip=root+up(h)+radial(phase)*random(.01f,.239f);
        if(root.x< -29.f&&root.x> -71.f&&std::abs(root.z-ridge::summitZ)<54.f){
            upland(w,root,tip,tint,h,r,cedar,phase);
            return;
        }
        // From the upper galleries we can look down onto the nearest
        // canopies. Give these trees an actual uneven, closed crown. The
        // profiles below are reserved for the distant layers of the ridge.
        if(std::abs(root.x)<43.f&&std::abs(root.z)<70.f){
            bool close=sceneInside({root.x,root.z});
            if(close){
                vec3 foot=root-up(h*.28f),fork=glm::mix(root,tip,.54f);
                w.branch(foot,fork,r*.086f,r*.044f,rgb(0x493628),Bark,5);
                land::trunk(w,foot,fork,r*.086f,r*.044f);
            }
            int sides=cedar?5:6;
            auto ring=[&](int i,int k){
                float angle=phase+2*PI*float(i%sides)/sides+.38f*k;
                float wave=sinf(angle*3+phase*1.36f);
                float y=(cedar?(k?.49f:.171f):(k?.739f:.325f))+.081f*wave;
                if(close&&!k)y+=cedar?.109f:.084f;
                float radius=(cedar?(k?.456f:.813f):(k?.627f:.862f))*(1.f+.146f*cosf(5*angle));
                vec3 n=radial(angle);
                vec3 pos=glm::mix(root,tip,y)+n*(radius*r);
                vec3 normal=glm::normalize(n+up(k?.86f:.144f));
                return Vertex{pos,normal,{radius,4.f+y},vec4(tint,float(Pine))};
            };
            Vertex peak{tip,up(1),{0,5},vec4(tint,float(Pine))};
            Vertex base{root+up(h*(close?.171f:-.143f)),-up(1),{0,4},vec4(.7f*tint,float(Pine))};
            for(int i=0;i<sides;i++){
                auto a=ring(i,0),b=ring(i,1),c=ring(i+1,1),d=ring(i+1,0);
                m.tri(b,peak,c);
                m.quad(a,b,c,d);
                m.tri(a,d,base);
            }
            return;
        }
        for(int k=0;k<2;k++){
            float angle=phase+k*1.52f;
            vec3 axis=radial(angle);
            auto vertex=[&](vec3 center,float u,float y){
                // The two profiles meet on the stem. Give their centres
                // the same normal to avoid a hard seam through the crown.
                vec3 normal=glm::normalize(axis*u*.616f+up(.823f+.646f*y));
                return Vertex{center+axis*(u*r),normal,{u,v+y},vec4(tint,float(Pine))};
            };
            vec3 base=root-up(.319f*h);
            m.quad(vertex(base,-1,-.319f),vertex(base,1,-.319f),vertex(tip,1,1),vertex(tip,-1,1));
        }
    }
    void stand(World& w,int layer,float level,const std::vector<Vertex>& left,const std::vector<Vertex>& right){
        int trees=int(random(5.f,9.f));
        for(int k=0;k<trees;k++){
            float t=glm::clamp(level+random(-1.132f,1.354f),0.f,float(left.size())-1.04f);
            int j=int(t);
            float u=random(-.81f,1.842f);
            vec3 a=glm::mix(left[j].p,right[j].p,u);
            vec3 b=glm::mix(left[j+1].p,right[j+1].p,u);
            vec3 p=glm::mix(a,b,t-j);
            if(std::abs(p.x)<11.43f&&std::abs(p.z)<65.49f)continue;
            if(p.x< -24&&p.x> -38.5f&&p.z> -32.f&&p.z<11.f)continue;
            bool cedar=random(0,1)<(.408f+.116f*layer);
            float scale=(1+.145f*layer)*random(.636f,1.357f);
            float h=scale*(cedar?3.992f:2.491f);
            float width=scale*(cedar?1.134f:1.652f);
            crown(w,p,h,width,cedar);
        }
    }
};
}
