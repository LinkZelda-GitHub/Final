// Paired tree profiles on the sampled slope. Cross the profiles at
// slightly different angles, so the skyline remains porous both along
// the valley and across it. No close foliage instances or additional pass.
namespace {
struct Woodland {
    std::mt19937 rng{711349};
    float random(float low,float high){
        return low+(high-low)*float(rng()>>8)/16777216.f;
    }
    void crown(World& w,vec3 root,float h,float r,bool cedar){
        Mesh& m=w.block(root).mesh;
        float phase=random(0,2*PI),v=cedar?2.f:0.f;
        vec3 tint=glm::mix(cedar?rgb(0x2e5442):rgb(0x537b45),rgb(0x8b9a4c),random(.07f,.673f));
        vec3 tip=root+up(h)+radial(phase)*random(.01f,.239f);
        // From the upper galleries we can look down onto the nearest
        // canopies. Give these trees an actual uneven, closed crown. The
        // profiles below are reserved for the distant layers of the ridge.
        if(std::abs(root.x)<43.f&&std::abs(root.z)<70.f){
            int sides=cedar?5:6;
            auto ring=[&](int i,int k){
                float angle=phase+2*PI*float(i%sides)/sides+.38f*k;
                float wave=sinf(angle*3+phase*1.36f);
                float y=(cedar?(k?.49f:.171f):(k?.739f:.325f))+.081f*wave;
                float radius=(cedar?(k?.456f:.813f):(k?.627f:.862f))*(1.f+.146f*cosf(5*angle));
                vec3 n=radial(angle);
                vec3 pos=glm::mix(root,tip,y)+n*(radius*r);
                vec3 normal=glm::normalize(n+up(k?.86f:.144f));
                return Vertex{pos,normal,{radius,4.f+y},vec4(tint,float(Pine))};
            };
            Vertex peak{tip,up(1),{0,5},vec4(tint,float(Pine))};
            Vertex base{root-up(h*.143f),-up(1),{0,4},vec4(.7f*tint,float(Pine))};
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
