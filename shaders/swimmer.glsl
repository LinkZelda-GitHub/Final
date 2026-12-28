// Localised displaced normals, a broken foam line and the shadow beneath
// the swimmer. Nothing changes outside the small disc left by a stroke.
// Feed these slopes into both the illustrated and the photographic mirrors.
vec2 swimmerWater(vec3 p,float grain,inout vec2 slope){
    if(swimWater.y<=0.&&waterImpact.w<=0.&&swimState.z<.5)return vec2(0.);
    if(abs(p.y-swimWater.x)>.034)return vec2(0.);
    vec2 diff=p.xz-playerInfo.xz;
    float foam=0.,contact=0.;
    float dist=distance(eye,p);
    float scale=clamp(dist*.0018,.002,.019);
    // Use two bands of advected detail to tear the crest into beads and
    // short arcs. Keep its features large enough to survive the resolve.
    vec2 detail=vec2(0.);
    if(dot(diff,diff)<11.||distance(p.xz,waterImpact.xz)<1.9){
        float lod=clamp(log2(max(.9,dist*.75)),0.,4.2);
        vec2 uv=p.xz+vec2(.067,-.118)*seconds;
        detail=textureLod(surface,uv*1.76,lod).rg-.5;
        detail+=.53*(textureLod(surface,(p.zx-.25*uv)*4.42,lod+.91).gb-.5);
    }
    float bubble=smoothstep(-.11,.174,detail.x+.21*grain+.12*detail.y);
    if(dot(diff,diff)<10.8&&swimWater.y>.001){
        vec2 f=swimMotion.xy,r=vec2(-f.y,f.x);
        vec2 rel=vec2(dot(diff,r),dot(diff,f));
        float reach=swimWater.z;
        float pace=smoothstep(.08,2.46,swimMotion.z);
        float pulse=.5-.5*cos(tau*(swimMotion.w-.16));
        // Narrow leg contact becomes a longer hull as the torso tips.
        vec2 q=vec2(rel.x,rel.y-clamp(rel.y,-.12-.53*pace*reach,.078+.22*reach));
        float radius=length(q);
        contact=1.-smoothstep(.08,.51+.12*reach,radius);
        float edge=radius-.175-.05*reach-.014*sin(seconds*3.7);
        float pattern=18.*edge-seconds*3.16+grain*1.85;
        float ring=exp(-6.6*abs(edge));
        float breathing=.16+.29*pulse+.49*pace;
        slope+=(q.x*r+q.y*f)*(.153*cos(pattern)*breathing*ring/max(radius,.008));
        // Separate, slightly asymmetric pressure wave in front of the arms.
        float u=abs(rel.x)-.23-.327*max(0.,-rel.y);
        float aft=(1.-smoothstep(.42,2.74,-rel.y))*smoothstep(-.18,.54,-rel.y);
        float crest=exp(-10.8*abs(u+.053*grain))*aft*pace;
        slope+=(sign(rel.x)*r+.31*f)*(.166*crest*cos(27.*u+2.*grain));
        float hands=length(vec2(abs(rel.x)-(.22+.28*pulse),rel.y-(.41-.33*pulse)));
        float catchPulse=reach*(.25+.75*pace)*exp(-7.2*hands)*pulse;
        slope+=r*(.126*sign(rel.x)*catchPulse);
        float froth=(1.-smoothstep(.003,.04+scale,abs(edge+.041*grain+.093*detail.y)))*breathing;
        float flecks=smoothstep(.076,.23,detail.x)*exp(-7.3*abs(edge+.09));
        foam+=(froth*.47+crest*.33+catchPulse*.68)*(.061+.94*bubble)+.17*flecks*breathing;
    }
    if(waterImpact.w>0.){
        vec2 d=p.xz-waterImpact.xz;
        float rad=length(d),t=1.-waterImpact.w;
        float energy=(.38+.62*swimState.y)*(1.-smoothstep(.13,.996,t));
        float edge=rad-(.15+t*(1.97-.72*t))+.11*grain+.12*detail.y;
        float pulse=exp(-13.7*abs(edge));
        float surge=exp(-8.8*abs(edge+.17));
        float crest=1.-smoothstep(.008,.056+scale,abs(edge+.11*detail.x));
        float air=smoothstep(-.057,.14,detail.y+.37*detail.x);
        slope+=d*(energy*(.29*pulse-.177*surge+.092*detail.x*(pulse+surge))/max(.014,rad));
        foam+=energy*((.53*crest+.29*pulse)*(.15+.85*bubble)+.59*surge*air);
    }
    // Concentric wavelets grow from the actual previous hand and boot
    // contacts. Reject distant pixels before evaluating phase and normals.
    for(int i=0;i<int(swimState.z);i++){
        vec4 ring=ripples[i];
        vec2 d=p.xz-ring.xy;
        float d2=dot(d,d);
        if(d2>1.23)continue;
        float rad=sqrt(d2);
        float x=rad-ring.z+.051*detail.x+.026*grain;
        if(x>.145||x<-.19)continue;
        float crest=1.-smoothstep(.002,.027+scale,abs(x));
        float trough=1.-smoothstep(.003,.05+scale,abs(x+.042));
        float echo=1.-smoothstep(.003,.035+scale,abs(x+.11));
        slope+=d*(ring.w*(.126*crest-.079*trough+.039*echo)/max(.01,rad));
        foam+=ring.w*(.24*crest+.082*echo)*(.083+.92*bubble);
    }
    return vec2(contact,clamp(foam,0.,1.14));
}

// Underwater pebbles and refracted sunlight grow visible only on the
// shallow shelf. Use the bed heights baked from the simulation in metres.
vec3 gravelLight(vec3 p,vec2 slope,float depth,float grain,float dist){
    float visible=(1.-smoothstep(.48,1.57,depth))*(1.-smoothstep(9.,32.,dist));
    if(visible<.001)return vec3(0.);
    vec2 dir=(eye.xz-p.xz)/max(dist,.01);
    vec2 q=p.xz-slope*(.082+.12*depth)-dir*min(depth,.6)*.34;
    vec3 stones=textureLod(surface,q*1.27,clamp(log2(max(.9,dist*.69)),0.,4.2)).rgb;
    float sand=.4+.74*stones.b+.31*grain;
    float light=smoothstep(.24,.44,abs(stones.r-.49)+.23*abs(grain));
    float caustic=.5+.5*sin(18.*q.x+sin(q.y*21.+seconds)*1.6+seconds*1.28);
    return (vec3(.128,.136,.073)*sand+vec3(.093,.106,.057)*light*caustic)*visible;
}
