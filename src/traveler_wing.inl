// A bamboo swallow kite. The embroidery follows the cloth vertices and
// both sides of the sail share the same gently scalloped silhouette.
struct Wing {
    Mesh mesh;
    M3 basis{1};
    vec3 hub{},scale{};
    vec2 billow{},flutter{};
    float open=0,time=0,crossWind=0;
    using Index=uint32_t;
    static constexpr int bays=6,spanSteps=8,panelsPerBay=16;
    Index cursor=0;
    bool build=false;

    void fold(){
        mesh.v.clear();
        mesh.idx.clear();
    }
    // The motion-vector pass reuses the previous frame's vertices by
    // index. Keep the pattern, materials and strand topology immutable
    // throughout deployment and only move points and normals.
    Index add(vec3 p,vec3 n,vec2 uv,vec3 color,Surface mat){
        if(build)mesh.v.push_back(Vertex{p,n,uv,vec4(color,float(mat))});
        else{
            auto& v=mesh.v[cursor];
            v.p=p;
            v.n=n;
        }
        return cursor++;
    }
    void stitch(Index a,Index b,Index c,Index d){
        if(build)mesh.idx.insert(mesh.idx.end(),{a,b,c,a,c,d});
    }
    void spar(vec3 a,vec3 b,float radius,unsigned color,Surface mat=Wood,int sides=5){
        // Precompute the cross-sections of the bamboo, cords and fittings.
        static const auto rings=[](){
            std::array<std::array<vec2,7>,8> rings{};
            for(int k=4;k<=7;k++)
                for(int j=0;j<k;j++)
                    rings[k][j]={cosf(j*tau/k),sinf(j*tau/k)};
            return rings;
        }();
        vec3 axis=unit(b-a);
        vec3 x=unit(glm::cross(axis,mat==Cloth?basis[2]:basis[1]),basis[0]);
        vec3 y=glm::cross(axis,x);
        Index first=cursor;
        vec3 tint=rgb(color);
        for(int k=0;k<sides;k++){
            vec2 angle=rings[sides][k];
            vec3 n=x*angle.x+y*angle.y;
            float u=float(k)/sides;
            add(a+radius*n,n,{u,0},tint,mat);
            add(b+radius*n,n,{u,1},tint,mat);
            Index i=first+2*k,j=k+1==sides?first:i+2;
            stitch(i,j,j+1,i+1);
        }
    }
    // u runs outboard. v runs down the chord from the leading edge.
    // Factor sin(time + phase) into a per-frame pair and a fixed pair
    // at each sample. This also works for differences along the seam.
    struct Mark {
        vec3 base;
        float fold;
        vec2 lift,sweep;
    };
    static Mark sample(float s,float u,float v){
        float arc=sq(sinf(PI*bays*u)),release=v*v;
        float nose=-.861f+.95f*u*(.49f+.51f*u);
        float split=.339f*expf(-sq((u-.168f)/.113f));
        float trailing=.635f+.176f*u+split-.484f*sq(sq(sq(u)));
        float z=glm::mix(nose,trailing,v)+sq(release)*.074f*arc;
        float camber=(.19f*(.91f-.45f*u)+.031f*arc)*sinf(PI*v);
        float y=.09f+.117f*u-.435f*sq(u)-v*(.381f-.206f*u)+camber;
        auto wave=[](float phase){return vec2(cosf(phase),sinf(phase));};
        return {{s*2.17f*u,y,z},u*(.44f+.079f*arc),
                .039f*(.28f*u+release)*wave(3.25f*s*u-5.1f*v),
                .026f*sq(release)*wave(4.f*s*u-5.f*v)};
    }
    vec3 local(const Mark& q) const {
        vec3 p=q.base;
        p.y+=glm::dot(billow,q.lift);
        p.z+=glm::dot(flutter,q.sweep);
        return scale*p+up((1-open)*q.fold);
    }
    struct Row {
        float u,bow;
        std::array<float,panelsPerBay+1> v;
        std::array<Mark,panelsPerBay+1> points,tangents;
    };
    // Lay out the complete cutting pattern once for all instances. Cache
    // the span derivative at fixed v so that changing embroidery widths
    // along the chord cannot introduce shading seams.
    struct Pattern {
        Row rows[bays][spanSteps+1];
        Mark leading[2*bays+1],ribs[bays+1][7],lace[2][2],tip;
        Pattern(float s){
            for(int b=0;b<bays;b++){
                for(int step=0;step<=spanSteps;step++){
                    auto& row=rows[b][step];
                    float t=float(step)/spanSteps;
                    float u=row.u=(b+t)/bays;
                    float bow=row.bow=step==0||step==spanSteps?0:sinf(PI*t);
                    float edge=.33f+.26f*bow;
                    float heart=.736f+.085f*bow;
                    float fleck=.005f+.03f*sq(sq(sq(bow)));
                    row.v={0,.024f,.054f,.121f,.158f+.067f*bow,.204f+.119f*bow,
                           edge-.058f,edge,.456f+.224f*bow,.512f+.201f*bow,
                           .626f+.148f*bow,heart-fleck,heart+fleck,.82f+.063f*bow,.907f,.95f,1.f};
                    for(int k=0;k<=panelsPerBay;k++){
                        float v=row.v[k];
                        row.points[k]=sample(s,u,v);
                        auto a=sample(s,std::min(1.f,u+.003f),v);
                        auto z=sample(s,std::max(0.f,u-.003f),v);
                        row.tangents[k]={a.base-z.base,a.fold-z.fold,a.lift-z.lift,a.sweep-z.sweep};
                    }
                }
            }
            for(int i=0;i<=2*bays;i++)leading[i]=sample(s,i/(2.f*bays),0);
            for(int i=0;i<=bays;i++){
                float u=float(i)/bays;
                ribs[i][0]=sample(s,u,.13f);
                for(int j=1;j<=6;j++)ribs[i][j]=sample(s,u,j/6.f);
            }
            for(int i=0;i<2;i++){
                float u=(i?5.f:2.f)/bays;
                lace[i][0]=sample(s,u,.049f);
                lace[i][1]=sample(s,u,.74f);
            }
            tip=sample(s,1,.74f);
        }
    };
    void panels(float s,const Pattern& pattern){
        constexpr unsigned band[]={indigo,paleGold,teal,blue,aqua,ivory,
                                    flame,vermilion,paleGold,patina,blue,paleGold,blue,indigo,paleGold,vermilion};
        static_assert(std::size(band)==panelsPerBay);
        for(int bay=0;bay<bays;bay++){
            // The first two bays form a forked vermilion tail. The four
            // outer ones fan into overlapping kingfisher-blue feathers.
            for(int step=0;step<=spanSteps;step++){
                const auto& row=pattern.rows[bay][step];
                vec3 pos[panelsPerBay+1],normals[panelsPerBay+1];
                for(int k=0;k<=panelsPerBay;k++)pos[k]=hub+basis*local(row.points[k]);
                for(int k=0;k<=panelsPerBay;k++){
                    vec3 a=basis*local(row.tangents[k]);
                    vec3 b=pos[std::min(k+1,panelsPerBay)]-pos[k?k-1:0];
                    normals[k]=unit(s*glm::cross(b,a));
                }
                for(int k=0;k<panelsPerBay;k++){
                    unsigned shade=band[k];
                    if(k==6||k==7)shade=bay<2?(k==6?rose:vermilion):(k==6?jade:teal);
                    if(k==9&&bay==0)shade=vermilion;
                    if((k==10||k==12)&&bay==0)shade=ruby;
                    if(k==4&&bay==0)shade=coral;
                    if(k==15&&bay>=2)shade=indigo;
                    auto point=[&](int j){
                        vec3 color=rgb(shade);
                        if(k==11){
                            // One embroidered gold fleck along each feather.
                            float glint=ease(.75f,.948f,row.bow);
                            color=glm::mix(rgb(bay==0?ruby:blue),color,glint);
                        }
                        color*=.89f+.121f*row.bow+.042f*(1.f-row.v[j]);
                        return add(pos[j],normals[j],{s*2.17f*row.u,1.805f*row.v[j]},color,
                                   k==1||k==8||k==14?Satin:Cloth);
                    };
                    Index a=point(k),b=point(k+1);
                    if(step&&build){
                        constexpr Index n=2*panelsPerBay;
                        if(s>0)stitch(a-n,b-n,b,a);
                        else stitch(a-n,a,b,b-n);
                    }
                }
            }
        }
    }
    void banner(float s,vec3 start){
        // Split tips stream aft. Only the free ends respond fully to a
        // crosswind. The root stays attached to the gilded end cap.
        float power=std::min(1.f,open*1.56f);
        for(int k=0;k<=14;k++){
            float t=k/14.f;
            float phase=time*8.8f-6.3f*t+1.32f*s;
            float wave=sinf(phase)+.32f*sinf(2.2f*phase+.87f);
            float roll=.67f*cosf(phase)-.19f*s;
            float width=(.049f+.009f*sinf(PI*t)-.030f*sq(t))*(.32f+.68f*power);
            vec3 axis=basis*vec3(cosf(roll),sinf(roll),0);
            vec3 n=basis*vec3(-sinf(roll),cosf(roll),0);
            vec3 p=start+basis*vec3((s*.133f+crossWind*.065f)*t+.061f*t*wave,
                    (-.447f+.129f*wave)*t,.932f*t)*power;
            auto pair=[&](float from,float to,unsigned shade){
                vec3 color=rgb(shade);
                auto a=add(p+axis*(width*from),n,{0,t},color,Satin);
                auto b=add(p+axis*(width*to),n,{1,t},color,Satin);
                if(k)stitch(a-6,a,b,b-6);
            };
            pair(-1,-.76f,paleGold);pair(-.76f,.76f,k<13?coral:cream);pair(.76f,1,ruby);
        }
    }
    void frame(float s,vec3 end,const Pattern& pattern){
        auto at=[&](const Mark& q){return hub+basis*local(q);};
        vec3 previous=at(pattern.leading[0]);
        for(int j=1;j<=2*bays;j++){
            vec3 current=at(pattern.leading[j]);
            spar(previous,current,.019f,j%2?walnut:saddle);
            previous=current;
        }
        for(int i=s>0?0:1;i<=bays;i++){
            vec3 band=at(pattern.leading[2*i]);
            vec3 a=band;
            for(int j=1;j<=6;j++){
                vec3 b=at(pattern.ribs[i][j])-basis[1]*(.021f*open);
                spar(a,b,(i?.010f:.017f)*(.74f+.26f*open),i?rawhide:walnut);
                a=b;
            }
            vec3 cap=band+unit(at(pattern.ribs[i][0])-band)*.049f;
            spar(band,cap,.022f,brass,Gold,6);
        }
        for(const auto& pair:pattern.lace){
            for(const Mark& q:pair){
                vec3 p=at(q)-basis[1]*(.019f*open);
                vec3 mid=glm::mix(end,p,.46f)+basis[2]*(.021f*open);
                spar(end,mid,.0042f,dark,Cloth,4);
                spar(mid,p,.0042f,dark,Cloth,4);
                spar(mid,glm::mix(mid,p,.136f),.007f,rawhide,Cloth,4);
            }
        }
        vec3 tip=at(pattern.tip);
        spar(tip,tip+basis[0]*(.027f*s),.026f,brass,Gold,7);
        banner(s,tip);
    }
    void draw(const Gait& gait,float deployed,float bank){
        if(deployed<=.004f){fold();return;}
        static const Pattern shapes[]={Pattern(-1),Pattern(1)};
        cursor=0;
        build=mesh.v.empty();
        if(build){
            mesh.v.reserve(5376);
            mesh.idx.reserve(15360);
        }
        open=ease(0,1,deployed);
        time=gait.time;
        float trim=gait.change.trim,slip=gait.change.drift;
        float gust=glm::clamp(.66f+.12f*glm::length(gait.air)+.21f*trim,.54f,1.28f);
        scale={.049f+.951f*open,.178f+.822f*open,.182f+.818f*open};
        billow=gust*vec2(sinf(5.7f*time),cosf(5.7f*time));
        flutter=gust*vec2(sinf(9.7f*time),cosf(9.7f*time));
        M3 heading=Y(-gait.heading);
        crossWind=glm::clamp(glm::dot(heading[0],vec3(gait.air.x,0,gait.air.y))-slip,-2.f,2.f);
        float lift=.019f*sinf(time*3.76f)+.009f*sinf(time*7.89f);
        // The leading edge dips under a forward load and flares before
        // touchdown. Keep both halves of the sail on one continuous spar.
        float pitch=.024f+lift-.126f*trim+.091f*gait.change.flare;
        basis=heading*Z(-.321f*bank+.013f*crossWind)*X(pitch);
        float rising=ease(0,.37f,open);
        hub=gait.root*travelerScale+up(1.84f+.28f*rising+.294f*open+lift)
            +heading*vec3(-.125f*bank,-.071f*std::abs(trim),.018f-.047f*trim);
        auto grip=[&](int i){return gait.pose[i?HandR:HandL](Gait::armGrip(i))*travelerScale;};
        vec3 a=grip(0),b=grip(1),axis=unit(b-a,heading[0]);
        spar(a,b,.0125f,steel,Metal,7);
        for(int i=0;i<2;i++){
            float s=i?1.f:-1.f;
            vec3 center=i?b:a;
            vec3 end=center+s*axis*.119f;
            spar(center-s*axis*.072f,end,.017f,walnut,Wood,7);
            for(float p:{.072f,.104f})
                spar(center+axis*(p*s),center+axis*((p+.017f)*s),.0195f,paleGold,Gold,7);
            panels(s,shapes[i]);
            frame(s,end,shapes[i]);
        }
    }
};
