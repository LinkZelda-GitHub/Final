// A repeat of woven water ripples is 60 mm wide. Each lower row hides
// the bottom of the next set of arcs. Fade the fine lines before they
// become smaller than a pixel, especially on the receding shoulder.
float wovenWave(vec2 uv,float footprint){
    vec2 p=uv/.060;
    float row=floor(4.*p.y);
    float x=p.x+.5*row;
    float y=.25*fract(p.y*4.);
    float d=length(vec2(fract(x)-.5,y));
    float lower=length(vec2(fract(x+.5)-.5,y+.25));
    if(lower<.50)d=lower;
    float edge=abs(fract(d*6.+.5)-.5);
    float aa=clamp(47.*footprint,.014,.208);
    float arc=1.-smoothstep(.113-aa,.113+aa,edge);
    return arc*(1.-smoothstep(.0023,.0052,footprint));
}

// uv is measured in metres on the unposed surface, with U around a lock
// of hair or sleeve and V along it. Derive the two axes from the animated
// positions so that small highlights follow the actual fabric and hair.
void travelerFinish(inout Finish f,int material,vec2 uv,vec3 tint,float dist){
    vec3 n=f.normal;
    float spray=max(0.,-dot(n.xz,flow.xy))*rain;
    float damp=wetness*(.29+.53*sat(n.y+.19)+.18*spray);
    // Broad darkening along the actual waterline survives leaving the
    // canal. The same wet hem appears in direct light and reflections.
    float hem=worldPos.y-playerInfo.y-swimState.x;
    damp=max(damp,swimState.w*(1.-smoothstep(-.11,.12,hem)));
    if(material==Gold){
        f.metallic=.79;
        f.rough=.343-.062*damp;
        return;
    }
    if(material==ActorSkin){
        // Face colours already include the softer occlusion under the
        // brow and jaw. Leave the skin smooth and the eye highlights clear.
        float skin=smoothstep(.37,.75,tint.r)*(1.-smoothstep(.78,.97,tint.b));
        f.rough=mix(.385,.613,skin)-.076*damp;
        f.albedo*=mix(vec3(1.),vec3(1.063,1.041,1.028),skin);
        return;
    }
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    vec3 px=dFdx(worldPos),py=dFdy(worldPos);
    float footprint=max(length(dx),length(dy));
    float side=sign(dx.x*dy.y-dy.x*dx.y);
    vec3 u=(px*dy.y-py*dx.y)*side;
    vec3 v=(py*dx.x-px*dy.x)*side;
    u-=n*dot(u,n);
    v-=n*dot(v,n);
    u*=inversesqrt(max(1.e-16,dot(u,u)));
    v*=inversesqrt(max(1.e-16,dot(v,v)));
    float nearDetail=1.-smoothstep(3.,6.,dist);

    if(material==ActorHair){
        vec3 streak=texture(surface,uv*vec2(7.6,.47)).rgb-.5;
        float close=1.-smoothstep(.0015,.004,footprint);
        float comb=uv.x*182.+.28*sin(uv.y*26.)+.057*sin(uv.y*43.+uv.x*37.);
        float strand=cos(tau*comb)*close;
        float glint=cos(tau*(comb*1.8+.3*streak.g))*(1.-smoothstep(.0008,.0021,footprint));
        vec3 halfDir=normalize(key.xyz+normalize(eye-worldPos)+1.e-6);
        float lobe=pow(sat(1.-abs(dot(v,halfDir))),4.);
        f.normal=normalize(n+u*(.142*streak.r+.051*strand+.028*glint));
        f.albedo=mix(tint,vec3(.191,.098,.064),.098)*
                 (1.+.51*streak.r+.197*strand+.137*glint+.197*lobe-.108*damp);
        f.rough=.611-.086*lobe-.096*damp+.198*streak.g;
        return;
    }
    vec3 grain=texture(surface,uv*4.79).rgb-.5;
    if(material==Wood||material==Metal||material==Lacquer){
        // Small bamboo ribs, polished grip and brass ferrules of the kite.
        f.rough=(material==Wood?.59:.36)+.062*grain.r-.13*damp;
        f.metallic=material==Metal?.61:.01;
        f.albedo*=1.+.09*grain.g-.08*damp;
        return;
    }
    if(material==ActorPlate){
        // Beaten blue steel: scattered nicks cross the long brushed grain.
        vec3 polish=texture(surface,uv*vec2(.74,5.83)+.054*grain.rg).rgb-.5;
        float scratch=smoothstep(.185,.325,polish.g+.39*polish.x);
        float wear=.23+nearDetail*(.31*grain.y+.28*scratch);
        f.albedo=mix(tint,vec3(.604,.656,.661),.41*wear);
        f.metallic=.612+.232*wear;
        f.rough=.365+.081*grain.r+.047*polish.r-.101*damp;
        f.normal=normalize(n+nearDetail*(.072*grain.x*u+(.099*polish.y+.053*grain.g)*v));
        return;
    }
    if(material==ActorBone||material==ActorFur){
        bool fur=material==ActorFur;
        vec2 fibers=texture(surface,uv*vec2(fur?9.41:4.81,.465)).rg-.5;
        float rim=pow(1.-sat(dot(n,normalize(eye-worldPos))),2.);
        f.normal=normalize(n+nearDetail*(fur?.23:.091)*(u*fibers.x+v*grain.y));
        f.albedo=tint*(1.+(fur?.351:.231)*fibers.y+.117*grain.r-.092*damp);
        if(fur){
            // Irregular bands follow a lock of fur. Fade each frequency
            // separately before it can alias on the distant shoulders.
            float phase=uv.x*128.+.22*sin(uv.y*43.)+.087*fibers.x;
            float plume=sin(tau*phase)*(1.-smoothstep(.0018,.0053,footprint));
            float strand=sin(tau*(phase*2.71+.09*grain.g))*(1.-smoothstep(.0008,.0021,footprint));
            f.normal=normalize(f.normal+u*(.038*plume+.043*strand));
            f.albedo*=1.+.063*plume+.083*strand+.156*rim;
        }else f.albedo*=1.+.036*rim;
        f.rough=(fur?.82:.426)+.063*fibers.r-.122*damp;
        return;
    }
    if(material==ActorLeather||material==ActorBoot){
        bool boot=material==ActorBoot;
        float jade=boot?0.:smoothstep(.045,.167,tint.g-tint.r);
        vec2 crimp=texture(surface,uv*vec2(7.42,9.19)+grain.gr*.061).rg-.5;
        float worn=smoothstep(.198,.476,grain.g+.59*crimp.x);
        f.normal=normalize(n+(.162-.137*jade)*nearDetail*
                           (u*(grain.r+.39*crimp.x)+v*(grain.g+.73*crimp.y)));
        f.albedo*=1.+(.138-.093*jade)*grain.g-(boot?.065:.134)*damp*(1.-jade);
        f.albedo+=vec3(.063,.044,.033)*worn*(1.-jade)*nearDetail;
        f.rough=mix(.523+.142*grain.r-.159*damp-.086*worn,.229,jade);
        return;
    }

    // Blue-green silk carries a tone-on-tone jacquard. Red ribbons have
    // a satin face, while the indigo trouser cloth has a much wider lobe.
    float green=smoothstep(.77,.977,tint.g/max(.02,tint.b))*
                (1.-smoothstep(.42,.76,tint.r/max(.02,tint.g)));
    float ribbon=smoothstep(.102,.272,tint.r-tint.g);
    float silk=max(green,ribbon);
    float wave=green*wovenWave(uv,footprint);
    float warp=sin(tau*uv.x*280.)*(1.-smoothstep(.00073,.0021,footprint));
    float weft=sin(tau*uv.y*235.)*(1.-smoothstep(.00098,.0024,footprint));
    vec2 fiber=vec2(warp,weft)*.036+grain.rg*.067;
    vec3 view=normalize(eye-worldPos);
    float sheen=pow(1.-sat(dot(n,view)),2.)*silk;
    f.normal=normalize(n+nearDetail*(u*fiber.x+v*fiber.y));
    f.albedo=paleStone(tint,.91)*(1.+.088*grain.g+.119*wave+.082*sheen-.184*damp);
    f.rough=.811-.215*silk-.117*wave-.109*sheen+.042*grain.r-.121*damp;
}
