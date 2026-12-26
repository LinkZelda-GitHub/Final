// Head in bind space, facing -Z. Fine details follow the same height field as
// the skull, including the moving eyelids. Distances are in metres.
constexpr std::array<Row,19> skull{{
    {1.471f,.008f,.014f,-.064f},{1.474f,.019f,.026f,-.058f},
    {1.482f,.033f,.045f,-.048f},{1.496f,.047f,.063f,-.031f},
    {1.514f,.060f,.074f,-.023f},{1.532f,.068f,.081f,-.017f},
    {1.548f,.073f,.088f,-.012f},{1.565f,.077f,.091f,-.009f},
    {1.582f,.076f,.094f,-.006f},{1.604f,.077f,.098f,-.004f},
    {1.624f,.079f,.099f,-.003f},{1.643f,.080f,.097f,-.001f},
    {1.661f,.077f,.092f,.001f},{1.675f,.071f,.086f,.003f},
    {1.690f,.060f,.072f,.004f},{1.701f,.044f,.056f,.006f},
    {1.710f,.030f,.038f,.007f},{1.714f,.014f,.018f,.006f},
    {1.715f,.004f,.007f,.005f}
}};
Row faceRow(float y){return profile(skull,y);}
float cheekField(float x,float y,float mx,float my,float wx,float wy){
    return expf(-sq((std::abs(x)-mx)/wx)-sq((y-my)/wy));
}
float faceZ(float x,float y){
    Row r=faceRow(y);
    auto bump=[=](float mx,float my,float wx,float wy){
        return cheekField(x,y,mx,my,wx,wy);
    };
    float roundness=powf(std::max(0.f,1-sq(x/r.w)),.394f);
    // Rounded tip and alae, shallow recesses at the inner brow and lip corners.
    float relief=.0118f*bump(0,1.569f,.0101f,.027f)+.0149f*bump(0,1.549f,.0116f,.0105f)
                +.0069f*bump(.0107f,1.544f,.0057f,.0061f)
                -.0059f*bump(.031f,1.585f,.024f,.0126f)
                -.0019f*bump(.016f,1.579f,.008f,.023f)
                +.0031f*bump(.032f,1.601f,.026f,.011f)
                +.0044f*bump(.043f,1.561f,.026f,.020f)
                +.0018f*bump(.005f,1.531f,.0046f,.010f)
                +.0066f*bump(0,1.518f,.024f,.0103f)
                -.0014f*bump(.019f,1.519f,.006f,.009f)
                +.0031f*bump(0,1.488f,.021f,.011f)
                -.0016f*bump(0,1.503f,.017f,.005f);
    return r.z-r.d*roundness-relief;
}
void Model::face(){
    static constexpr float levels[]={1.471f,1.474f,1.478f,1.482f,1.489f,1.496f,1.502f,
        1.507f,1.512f,1.517f,1.521f,1.525f,1.531f,1.535f,1.538f,1.541f,1.543f,1.546f,
        1.549f,1.552f,1.556f,1.561f,1.566f,1.571f,1.575f,1.578f,1.582f,1.586f,
        1.589f,1.593f,1.597f,1.601f,1.605f,1.610f,1.615f,1.625f,1.643f,1.661f,
        1.675f,1.690f,1.701f,1.710f,1.715f};
    size_t first=mesh.v.size();
    constexpr int front=68;
    patch(Head,ActorSkin,skin,front+14,int(std::size(levels))-1,true,false,
          [](float,float,int i,int j){
        float y=levels[j];
        Row r=faceRow(y);
        float a=i<=front?(float(i)/front-.5f)*PI:(.5f+(i-front)/14.f)*PI;
        vec3 p=r.at(a);
        if(i<=front)p.z=faceZ(p.x,y);
        return p;
    });
    for(size_t i=first;i<mesh.v.size();i++){
        auto& v=mesh.v[i];
        float x=v.p.x,y=v.p.y;
        float mask=ease(.98f,.68f,std::abs(x)/faceRow(y).w)*ease(1.475f,1.497f,y);
        if((i-first)%(front+15)>front||mask<=0)continue;
        constexpr float e=.0023f;
        vec3 n=unit({faceZ(x+e,y)-faceZ(x-e,y),faceZ(x,y+e)-faceZ(x,y-e),-2*e});
        bind[i].n=v.n=unit(glm::mix(v.n,n,mask*.87f));
        auto tint=[=](float mx,float my,float wx,float wy){return mask*cheekField(x,y,mx,my,wx,wy);};
        float cheek=tint(.042f,1.557f,.024f,.014f);
        float socket=tint(.032f,1.591f,.022f,.0115f);
        float tear=tint(.029f,1.578f,.020f,.006f);
        float lip=tint(0,1.507f,.016f,.0048f);
        float nose=tint(.010f,1.557f,.006f,.021f)+.84f*tint(.012f,1.581f,.007f,.013f);
        float wing=tint(.010f,1.541f,.009f,.004f)+.41f*tint(.015f,1.546f,.003f,.006f);
        float ridge=tint(.001f,1.566f,.004f,.024f)+.61f*tint(0,1.551f,.008f,.005f);
        float temple=tint(.059f,1.601f,.022f,.052f);
        vec3 tone=glm::mix(rgb(skin),rgb(0xea947e),.61f*cheek+.24f*tint(0,1.548f,.013f,.007f));
        tone*=vec3(1)-vec3(.151f,.221f,.211f)*(.92f*socket+.32f*tear+.69f*lip+.43f*temple);
        tone*=vec3(1)-vec3(.111f,.157f,.162f)*(nose+1.16f*wing);
        tone+=vec3(.037f,.054f,.056f)*(ridge+.68f*tint(.034f,1.568f,.019f,.0045f));
        v.tint=vec4(tone,float(ActorSkin));
    }
    for(float s:{-1.f,1.f}){
        auto portrait=[=](float x,float y,float lift){return vec3(s*x,y,faceZ(x,y)-lift);};
        auto eye=[&](float u,float v,float lift){
            float width=powf(std::max(.005f,1-u*u),.85f);
            float x=.0316f+.0162f*u;
            float y=1.5827f+.00174f*u+width*glm::mix(-.00415f,.00757f-.00092f*u,v);
            return portrait(x,y,lift+.0014f+.0036f*width*(.71f+v*(1-v)));
        };
        uint32_t sclera=uint32_t(mesh.v.size());
        patch(Head,ActorSkin,0xf0dfd3,18,6,false,s<0,
            [&](float u,float v,int,int){return eye(2*u-1,v,0);});
        for(size_t i=sclera;i<mesh.v.size();i++){
            auto& col=mesh.v[i].tint;
            float u=float((i-sclera)%19)/9.f-1,v=float((i-sclera)/19)/6.f;
            col*=vec4(glm::mix(vec3(.977f,.976f,1.f),vec3(.777f,.703f,.695f),
                     .53f*sq(u)+.49f*sq(v)),1);
        }
        // A curved iris with a dark limbal ring. Layer a radial amber gradient
        // and a broken lower crescent underneath the small reflection of the sky.
        vec3 iris=eye(-.077f,.508f,.00024f);
        M3 irisAxis=Y(-s*.301f);
        oval(Head,ActorSkin,0x42292a,iris,{.00673f,.0061f,.00184f},18,6,irisAxis);
        size_t irisStart=mesh.v.size();
        oval(Head,ActorSkin,0x9b6137,iris+irisAxis*vec3(0,-.0005f,-.00112f),
             {.00556f,.00529f,.00125f},18,7,irisAxis);
        for(size_t i=irisStart;i<mesh.v.size();i++){
            float t=glm::clamp((mesh.v[i].p.y-iris.y)*110+.64f,0.f,1.f);
            mesh.v[i].tint=vec4(glm::mix(rgb(0xe6a146),rgb(0x4d251d),t),float(ActorSkin));
        }
        oval(Head,ActorSkin,0x1c1821,iris+irisAxis*vec3(0,.0002f,-.00216f),
             {.00357f,.00398f,.00084f},13,5,irisAxis);
        for(int k=0;k<2;k++){
            vec3 p=iris+irisAxis*(k?vec3(.0028f,-.0017f,-.00289f):vec3(-.00169f,.00168f,-.00307f));
            oval(Head,ActorSkin,k?0xf5c589:0xfff8ed,p,k?vec3(.00066f):vec3(.00156f,.00129f,.00062f),8,4,irisAxis);
        }
        std::vector<Node> top,bottom,lid,brow;
        for(int i=0;i<=18;i++){
            float t=i/18.f,u=2*t-1;
            float width=std::max(.0f,sinf(t*PI));
            top.push_back({eye(u,1,.00079f),.00026f+.00101f*width+.00041f*t});
            bottom.push_back({eye(u,0,.00032f),.00021f+.00029f*t});
            lid.push_back({eye(u,1,-.0007f)+up(.0032f*width),.00014f+.00022f*width});
            float x=.0122f+.0422f*t;
            float y=1.5999f+.00741f*sinf(t*2.85f)+.00049f*s-.00081f*t;
            brow.push_back({portrait(x,y,.00148f),.00236f*(.31f+.69f*ease(0,.17f,t))*(1-t*t)});
        }
        top.push_back({portrait(.052f,1.587f,.00176f),.00014f});
        uint32_t liner=uint32_t(mesh.v.size());
        sweep(Head,ActorHair,0x2e2222,top,6,1);
        uint32_t lowerLine=uint32_t(mesh.v.size());
        sweep(Head,ActorSkin,0x994e47,bottom,5,1);
        sweep(Head,ActorSkin,0xae6954,lid,4,1);
        for(int i=0;i<6;i++){
            vec3 p=eye(.22f+.139f*i,1,.00113f);
            sweep(Head,ActorHair,0x412520,{{p,.00049f},
                {p+vec3(s*(.00095f+.00033f*i),.0017f+.000089f*i,-.0018f),.00012f}},4,1);
        }
        for(uint32_t i=sclera;i<mesh.v.size();i++){
            vec3 p=mesh.v[i].p;
            float u=glm::clamp((s*p.x-.0316f)/.0162f,-1.f,1.19f);
            bool upper=i>=liner&&i<lowerLine;
            float y=1.5824f+.00148f*u-.00221f*(1-u*u);
            y+=upper?(p.y-eye(u,1,0).y)*.83f:(p.y-1.584f)*.072f;
            float z=faceZ(p.x,y)+(i<liner?.0016f:-.0017f);
            blink.push_back({i,vec3(p.x,y,z)-p});
        }
        sweep(Head,ActorHair,0x543529,brow,7,1,.61f,up(1));
        for(int i=1;i<=13;i++){
            vec3 start=brow[i].p+vec3(0,-brow[i].r,-.00044f);
            vec3 tip=brow[i+2].p+vec3(0,brow[i+2].r*.87f,-.00059f);
            sweep(Head,ActorHair,i%2?0x5c3925:0x3e2b23,{{start,.00045f},{tip,.00014f}},4,1);
        }
        // The colour at the nostril softens into the side of the nose.
        sweep(Head,ActorSkin,0x9c5649,{{portrait(.005f,1.5412f,.00027f),.00032f},
            {portrait(.008f,1.5418f,.00054f),.00093f},{portrait(.0116f,1.542f,.00014f),.00021f}},6,3);
        for(int k=0;k<11;k++){
            float x=.0195f+.0261f*frac(k*.391f+.054f*s+.9f);
            float y=1.561f+.0042f*sinf(k*1.387f+.7f*s)+.0023f*(k%3);
            float r=.00044f+.00034f*frac(k*.341f);
            oval(Head,ActorSkin,k%3?0xd79071:0xc8876c,portrait(x,y,.00019f),{r,r,.00031f},5,3);
        }
        // Helix, lobe and suspended jade earring.
        vec3 lobe(s*.079f,1.564f,.003f);
        oval(Head,ActorSkin,ear,lobe,{.012f,.026f,.014f},11,7,X(-.23f));
        oval(Head,ActorSkin,0xbe7761,lobe+dx(s*.010f),{.003f,.013f,.007f},9,5);
        std::vector<Node> helix;
        for(int k=0;k<=9;k++){
            float a=.72f+4.93f*k/9.f;
            helix.push_back({lobe+vec3(s*.009f,.018f*sinf(a)+.002f,.010f*cosf(a)),
                             .0012f+.0023f*sinf(k*PI/9)});
        }
        sweep(Head,ActorSkin,ear,helix,6,1);
        sweep(Head,ActorSkin,ear,{{lobe+vec3(.011f*s,-.005f,-.006f),.003f},
            {lobe+vec3(.012f*s,.001f,-.002f),.0024f},
            {lobe+vec3(.010f*s,.008f,.003f),.0012f}},5,2);
        vec3 earPin=lobe+vec3(.004f*s,-.021f,-.006f);
        oval(Head,Gold,gold,earPin,{.0056f,.0052f,.005f},8,5);
        cord(Head,Gold,gold,.0015f,{earPin,earPin-up(.017f)},5);
        oval(Head,ActorLeather,jade,earPin-up(.021f),{.0052f,.008f,.0055f},9,5);
    }
    auto lips=[](float u,float v){
        float x=u*.0221f,b=std::max(.009f,1-u*u),a=std::abs(u);
        float y=1.5185f+.00394f*u*u+.00031f*cosf(PI*3*u)+.00036f*u;
        float h=v>0?.00679f-.00239f*expf(-sq(a/.241f)):.00697f;
        y+=v*h*b;
        float roll=.00149f*b+.00168f*b*(1-v*v)-.00056f*v;
        return vec3(x,y,faceZ(x,y)-.00039f-roll);
    };
    for(int i=0;i<2;i++){
        size_t firstLip=mesh.v.size();
        patch(Head,ActorSkin,0xd67d68,26,4,false,false,
            [&](float u,float v,int,int){return lips(2*u-1,v+i-1.f);});
        for(size_t j=firstLip;j<mesh.v.size();j++){
            float u=float((j-firstLip)%27)/13.f-1,v=float((j-firstLip)/27)/4.f;
            float d=std::abs(v+i-1.f);
            vec3 lip=glm::mix(rgb(0xb6504a),rgb(i?0xd0685a:0xeb947d),ease(0,.69f,d));
            mesh.v[j].tint=vec4(glm::mix(lip,rgb(skin),.32f*sq(d)+.19f*sq(u)),float(ActorSkin));
        }
    }
    std::vector<Node> smile;
    for(int i=0;i<=18;i++){
        float u=i/9.f-1;
        smile.push_back({lips(u,0)-dz(.00028f),.00031f+.00037f*(1-u*u)});
    }
    sweep(Head,ActorSkin,0x773733,smile,5,1);
}

void Model::headdress(){
    // Hairline follows the temples and ears. Sweep the crown toward a high
    // leather tie, leaving shorter flyaways free at the cheek and hairline.
    auto cap=[](float a,float t,float offset=0.f){
        float ca=cosf(a);
        float edge=.523f*ca-.147f+.071f*cosf(3*a+.35f)+.029f*sinf(7*a+.52f);
        float b=glm::mix(edge,1.569f,t);
        float r=cosf(b),m=.0017f*sinf(13*a+3*t)+.0012f*cosf(21*a-4*t)+offset;
        r*=1.f-.29f*ease(-.08f,-.95f,ca)*ease(.172f,0,t);
        return vec3((.092f+m)*r*sinf(a),1.608f+.117f*sinf(b),
                    -.001f-(.112f+m)*r*ca+.011f*t);
    };
    patch(Head,ActorHair,ebony,58,19,true,false,
        [&](float u,float v,int,int){return cap(u*tau,v);});
    // Tuck the low hairline against the nape beneath the ponytail.
    loft(Head,ActorHair,ebony,{{1.506f,.034f,.017f,.024f},
        {1.518f,.053f,.027f,.037f},{1.542f,.065f,.038f,.044f},
        {1.565f,.071f,.048f,.049f},{1.596f,.076f,.053f,.051f},
        {1.625f,.064f,.043f,.055f}},24);
    for(float s:{-1.f,1.f}){
        for(int i=0;i<3;i++){
            float k=float(i);
            sweep(Head,ActorHair,i==1?hair:0x432b22,{
                {{s*(.009f+.009f*k),1.506f+.006f*k,.033f},.002f},
                {{s*(.018f+.014f*k),1.529f+.008f*k,.069f-.003f*k},.009f},
                {{s*(.032f+.017f*k),1.568f+.01f*k,.098f-.007f*k},.011f},
                {{s*(.041f+.016f*k),1.610f+.007f*k,.106f-.010f*k},.013f},
                {{s*(.037f+.008f*k),1.650f,.103f-.005f*k},.010f},
                {{s*.027f,1.685f,.092f},.005f}},6,2,.62f);
        }
        // Asymmetric part, broad locks swept back over the temples. Narrow
        // intervening locks break the specular highlight before it looks solid.
        // The edge of the cap follows the ear. Cover the join with lower hair.
        oval(Head,ActorHair,ebony,{s*.068f,1.628f,.003f},{.023f,.047f,.053f},16,9);
        float part=.024f;
        for(int i=0;i<5;i++){
            float k=float(i);
            float f=s<0?1.f:0.f;
            sweep(Head,ActorHair,i%3?hair:0x52342b,{
                {{part+s*.009f,1.694f+.0031f*k,-.056f+.011f*k},.011f},
                {{part+s*(.029f+.004f*k),1.671f+.0071f*k,-.086f+.011f*k+.012f*s},.018f},
                {{s*(.063f+.004f*k),1.622f+.0137f*k-.009f*f,-.079f+.014f*k},.017f},
                {{s*(.083f+.001f*k),1.604f+.0127f*k-.01f*f,-.016f+.011f*k},.018f},
                {{s*.078f,1.624f+.011f*k,.049f},.018f},
                {{s*.045f,1.665f+.007f*k,.091f},.013f},
                {{s*.012f,1.681f,.110f},.003f}},9,3,.664f,up(1));
        }
        sweep(Head,ActorHair,hair,{{{s*.062f,1.660f,-.059f},.014f},
            {{s*.078f,1.614f,-.056f},.012f},{{s*.076f,1.578f,-.048f},.010f},
            {{s*.068f,1.534f,-.056f},.008f},{{s*.077f,1.503f+.009f*s,-.045f},.0046f},
            {{s*.089f,1.497f+.009f*s,-.034f},.00035f}},9,4,.651f,dz(1));
        sweep(Head,ActorHair,lock,{{{s*.073f,1.627f,-.046f},.004f},
            {{s*.081f,1.587f,-.035f},.0041f},{{s*.078f,1.553f,-.038f},.0025f},
            {{s*.085f,1.536f,-.043f},.00029f}},7,3,.483f);
        sweep(Head,ActorHair,ebony,{{{s*.061f,1.641f,-.079f},.006f},
            {{s*.071f,1.599f,-.064f},.0036f},{{s*.068f,1.565f,-.067f},.0023f},
            {{s*.062f,1.538f,-.076f},.00021f}},5,3);
    }
    // Looser long fringe on the left, shorter swept pieces over the right brow.
    for(int i=0;i<6;i++){
        float k=float(i);
        float fall=.013f*sinf(k*2.71f);
        sweep(Head,ActorHair,i==1?lock:i%2?hair:0x40271f,{
            {{.028f-.001f*k,1.696f,-.045f+.003f*k},.007f},
            {{.014f-.003f*k,1.704f-.004f*k,-.077f+.0025f*k},.012f},
            {{-.012f-.005f*k,1.682f-.005f*k,-.099f+.001f*k},.014f},
            {{-.039f-.005f*k,1.647f-.0031f*k,-.100f+.0033f*k},.010f},
            {{-.059f-.002f*k,1.626f+fall,-.082f+.003f*k},.006f},
            {{-.076f+.003f*k,1.598f+.72f*fall,-.065f-.0031f*k},.00021f}},9,3,.565f);
    }
    for(int i=0;i<4;i++){
        float k=float(i);
        sweep(Head,ActorHair,i&1?hair:0x482c22,{
            {{.023f,1.701f,-.051f},.009f},
            {{.041f+.0031f*k,1.684f-.004f*k,-.076f+.004f*k},.012f},
            {{.057f+.0031f*k,1.658f-.005f*k,-.082f+.006f*k},.011f},
            {{.069f+.003f*k,1.624f-.005f*k,-.074f+.005f*k},.006f},
            {{.073f+.003f*k,1.594f-.006f*k,-.062f+.004f*k},.00031f}},9,3,.54f);
    }
    // Shorter strands taper across the part. Each follows a different arc
    // and crosses the denser locks before separating at the temple.
    for(int i=0;i<9;i++){
        float k=i/8.f,wave=sinf(i*5.17f);
        float y=1.699f-.024f*k;
        sweep(Head,ActorHair,i%3==0?0x7b4c35:0x532f23,{
            {{.023f-.006f*k,y+.003f,-.075f},.00041f},
            {{-.006f-.024f*k,y-.01f+.004f*wave,-.107f+.006f*k},.00127f},
            {{-.028f-.028f*k,y-.045f-.013f*k,-.109f+.010f*k+.002f*wave},.00112f},
            {{-.054f-.023f*k,y-.072f-.006f*k,-.095f+.020f*k},.00065f},
            {{-.079f-.007f*k,1.602f+.012f*wave,-.050f},.00014f}},4,4,.65f);
    }
    // Loose locks do not all end on the same line. They turn back toward
    // the temple, leaving the inner brows and the high part of the forehead open.
    sweep(Head,ActorHair,0x4c2e22,{
        {{.023f,1.692f,-.071f},.004f},{{.006f,1.674f,-.100f},.0102f},
        {{-.006f,1.642f,-.111f},.009f},{{-.023f,1.621f,-.105f},.0051f},
        {{-.046f,1.614f,-.093f},.00022f}},10,4,.52f);
    sweep(Head,ActorHair,0x513025,{
        {{.011f,1.682f,-.091f},.004f},{{.002f,1.658f,-.106f},.0044f},
        {{-.005f,1.630f,-.111f},.0028f},{{-.019f,1.61f,-.105f},.00026f}},7,4,.52f);
    sweep(Head,ActorHair,hair,{
        {{.004f,1.672f,-.095f},.003f},{{-.017f,1.642f,-.108f},.0051f},
        {{-.037f,1.624f,-.102f},.003f},{{-.059f,1.622f,-.089f},.00021f}},7,4,.46f);
    sweep(Head,ActorHair,0x5d3c2e,{
        {{.037f,1.679f,-.077f},.0031f},{{.041f,1.648f,-.096f},.004f},
        {{.048f,1.623f,-.091f},.0034f},{{.046f,1.605f,-.088f},.00026f}},6,4,.57f);
    for(float side:{-1.f,1.f})for(int i=0;i<3;i++){
        float a=float(i);
        sweep(Head,ActorHair,i%2?0x624236:hair,{
            {{.021f,1.692f,-.074f},.0018f},
            {{side*(.044f+.009f*a),1.664f-.008f*a,-.100f+.012f*a},.0017f},
            {{side*(.079f+.004f*a),1.620f-.009f*a,-.065f+.008f*a},.0015f},
            {{side*(.092f+.003f*a),1.604f-.007f*a,-.011f},.0011f},
            {{side*.066f,1.622f+.009f*a,.052f},.00021f}},5,4,.82f);
    }
    for(int i=0;i<18;i++){
        float a=(i+.47f)*tau/18;
        std::vector<Node> ridge;
        for(int j=0;j<=8;j++){
            float t=j*.113f;
            vec3 p=cap(a+.137f*sinf(t*3.7f+.3f*i),t,.0019f);
            ridge.push_back({p,.0003f+.0018f*sinf(PI*j/8)});
        }
        sweep(Head,ActorHair,i%3==0?lock:hair,ridge,5,1,.59f);
    }

    // A tied crest opens into a tapered, multi-strand tail. Blend all lower
    // vertices to the secondary joint, keeping the roots attached to the head.
    oval(Head,ActorHair,ebony,{0,1.676f,.088f},{.058f,.052f,.058f},18,10);
    auto knot=[](float a,float t){
        float r=.045f+.0037f*cosf(3*PI*t);
        return vec3(sinf(a)*r,1.684f+.023f*t+r*cosf(a),.095f+.033f*t-.018f*cosf(a));
    };
    patch(Head,ActorLeather,walnut,28,6,true,true,[&](float u,float v,int,int){return knot(u*tau,v);});
    for(float t:{.11f,.78f}){
        std::vector<vec3> ring;
        for(int i=0;i<=23;i++)ring.push_back(knot(tau*i/23,t));
        cord(Head,Gold,brass,.0033f,ring,6);
    }
    for(int i=-4;i<=4;i++){
        float k=float(i)/4,side=std::abs(k);
        float wave=sinf(4.71f*i+.6f);
        float tip=1.339f+.084f*side+.037f*sinf(i*3.7f);
        std::vector<Node> lockPath{
            {{.027f*k,1.691f,.117f},.017f},
            {{.039f*k,1.731f-.029f*side,.146f+.005f*wave},.023f},
            {{.051f*k,1.709f-.031f*side,.187f+.009f*wave},.026f},
            {{.063f*k+.007f,1.646f,.219f+.019f*wave},.026f},
            {{.067f*k-.003f,1.578f,.231f+.022f*wave},.023f},
            {{.057f*k-.019f,1.512f+.016f*side,.213f+.016f*wave},.022f},
            {{.055f*k-.014f,1.461f+.032f*side,.200f+.012f*wave},.016f},
            {{.052f*k+.003f,(tip+1.47f+.02f*side)*.5f,.201f+.021f*wave},.0102f},
            {{.048f*k+.019f+.018f*wave,tip,.216f+.027f*wave},.00038f}};
        unsigned shade=std::abs(i)%3==1?0x503126:i%2?0x36231f:0x432b25;
        sweep(HairTie,ActorHair,shade,lockPath,9,3,.656f);
        for(size_t j=0;j<lockPath.size();j++){
            auto& node=lockPath[j];
            node.p+=vec3(.005f*k,.0009f*wave,node.r*.673f);
            node.r*=.137f;
        }
        sweep(HairTie,ActorHair,i%2?lock:0x654332,lockPath,5,2,.49f);
    }
    // A small brass slide, two kingfisher feathers and a wind-driven tassel.
    vec3 pin(.071f,1.686f,.099f),hook(.126f,1.716f,.118f);
    sweep(Head,Gold,brass,{{{-.087f,1.63f,.078f},.00055f},{pin,.0038f},{hook,.0029f}},8,2);
    for(int i=0;i<2;i++){
        float a=.78f+.42f*i;
        vec3 shaft(cosf(a),sinf(a),.14f),barb(-sinf(a),cosf(a),0);
        auto plume=[&](float u,float v,float d){
            float width=(.0145f-.002f*i)*powf(std::max(0.f,sinf(v*PI)),.639f);
            return pin+shaft*((.104f+.015f*i)*v)+barb*(width*u-.018f*v*v)+
                dz(.007f*(1-u*u)*sinf(PI*v)+d);
        };
        patch(Head,ActorCloth,i?patina:aqua,6,12,false,false,[&](float u,float v,int,int){
            return plume(u*2-1,v,0);
        });
        std::vector<vec3> spine;
        for(int j=0;j<=6;j++)spine.push_back(plume(0,j/6.f,.001f));
        cord(Head,ActorBone,lining,.00125f,spine,5);
    }
    oval(Head,Gold,brass,pin+dz(.003f),{.017f,.016f,.009f},11,5);
    oval(Head,ActorLeather,jade,pin+dz(.011f),{.011f,.011f,.006f},11,5);
    oval(Head,Gold,paleGold,hook,{.006f,.006f,.006f},8,4);
    cord(Drop,Gold,brass,.0013f,{hook,hook-up(.063f)},5);
    oval(Drop,ActorLeather,jade,hook-up(.037f),{.0058f,.008f,.0056f},8,5);
    oval(Drop,Gold,paleGold,hook-up(.055f),{.0047f,.005f,.005f},8,4);
    sweep(Drop,ActorCloth,flame,{{hook-up(.057f),.0048f},{hook-up(.068f),.0041f},
        {hook-up(.103f),.008f},{hook-up(.108f),.001f}},7,1);
}
