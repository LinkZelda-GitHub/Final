// World-space impressions share the same landing samples in all four styles.
// The broad phase keeps distant streets and other storeys out of the loop.
bool nearTrack(vec2 p){
    return leftSole.w>0. && all(greaterThanEqual(p,trackBounds.xy)) &&
           all(lessThanEqual(p,trackBounds.zw));
}
float compressedSnow(vec3 p,float dist){
    if(passID!=0||dist>12.||!nearTrack(p.xz))return 0.;
    float depth=0.;
    for(int i=0;i<int(leftSole.w);i++){
        vec3 d=p-tracks[i*2].xyz;
        if(abs(d.y)>.066||dot(d.xz,d.xz)>.029)continue;
        vec4 boot=tracks[i*2+1];
        vec2 local=vec2(dot(d.xz,vec2(-boot.y,boot.x)),dot(d.xz,boot.xy))/ACTOR_SCALE;
        // Mirror the narrow inside arch, the round toe and the squared
        // heel for the two feet. The tread fades before it gets subpixel.
        float arch=1.-smoothstep(.0,.046,abs(local.y+.033));
        float toe=smoothstep(-.066,.05,local.y);
        float halfWidth=.038+.012*toe-.010*arch;
        float lateral=local.x*sign(boot.w)-.008*arch+.0025*toe;
        float rounding=.019+.022*toe;
        vec2 q=vec2(abs(lateral)-halfWidth,abs(local.y-.002)-.119)+rounding;
        float edge=length(max(q,vec2(0.)))+min(0.,max(q.x,q.y))-rounding;
        float blur=.002+.0015*dist;
        float inside=1.-smoothstep(-blur,blur,edge);
        float chevron=abs(fract((local.y+.48*abs(lateral))*39.)-.5);
        float tread=(1.-smoothstep(.06,.21,chevron))*(1.-smoothstep(2.,5.8,dist));
        float sole=(1.-.34*arch)*(.97-.28*tread);
        depth=max(depth,abs(boot.w)*inside*sole);
    }
    return depth*(1.-smoothstep(7.,12.,dist));
}
vec3 bootRings(vec3 p,float dist){
    if(dist>10.||!nearTrack(p.xz))return vec3(0.);
    vec3 rings=vec3(0.);
    for(int i=0;i<int(leftSole.w);i++){
        vec4 boot=tracks[i*2+1];
        if(boot.z<=0.)continue;
        vec4 mark=tracks[i*2];
        vec2 d=p.xz-mark.xz;
        if(abs(p.y-mark.y)>.051||dot(d,d)>.28)continue;
        vec2 v=d-boot.xy*clamp(dot(d,boot.xy),-.062*ACTOR_SCALE,.065*ACTOR_SCALE);
        float r=length(v);
        float phase=r-mark.w;
        float width=.012+.0016*dist;
        if(phase>width||phase<-.09)continue;
        float crest=1.-smoothstep(0.,width,abs(phase));
        float trough=1.-smoothstep(0.,width,abs(phase+.026));
        float echo=1.-smoothstep(0.,width*1.12,abs(phase+.057));
        float openSky=1.-smoothstep(.15,.68,topAt(mark.xz)-mark.y);
        float strength=boot.z*openSky*smoothstep(.022,.084,r);
        rings+=strength*vec3(v/max(.001,r)*(.42*crest-.25*trough+.15*echo),
                             .66*crest+.25*echo);
    }
    return rings*(1.-smoothstep(6.,10.,dist));
}
