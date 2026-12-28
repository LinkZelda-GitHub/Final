// BA of the ground atlas store window reach and ceiling height. Sample
// just in front of the surface to distinguish the two sides of thin walls.
float roomLight(vec3 p,vec3 n){
    if(abs(p.x)<6.54||abs(p.x)>13.91||p.y>8.3||p.y<.96)return 0.;
    vec2 q=(p.xz+.069*n.xz)/vec2(70.4,134.4)+.5;
    vec2 room=textureLod(groundMap,q,0.).ba;
    return room.x*smoothstep(-.12,.08,14.*room.y-p.y);
}
#include "shadow_filter.glsl"
float staticVisibility(vec3 q,vec3 n,vec2 area){
    float fade=smoothstep(.424,.496,max(abs(q.x-.5),abs(q.y-.5)));
    if(fade>=1.||q.z>=1.)return 1.;
    q.z-=.000065;
#ifdef SMALL_REFLECTION
    return mix(texture(shadowMap,q),1.,fade);
#else
    float size=float(textureSize(shadowMap,0).x);
    vec2 slope=planeGradient(mat3(lightVP)*n,64.,205.,size);
    float v=filteredShadow(shadowMap,q,slope,area*(size/64.)*(size/64.),modes.w==2);
    return mix(v,1.,fade);
#endif
}
float visibility(vec3 p,vec3 n,bool receives){
    if(settings.w<.5)return 1.;
    vec3 q=(lightVP*vec4(p+n*.023,1)).xyz*.5+.5;
    // Both parallel lights have the same world-space footprint. Evaluate
    // derivatives before selecting pixels covered by the character atlas.
    vec2 area=shadowArea(q.xy*64.);
    if(!receives)return 1.;
    float world=staticVisibility(q,n,area);
    if(playerInfo.w<=.001||world<.01)return world;
    q=(actorVP*vec4(p+n*.004,1)).xyz*.5+.5;
    if(any(greaterThan(abs(q-.5),vec3(.496))))return world;
    q.z-=.00011;
    q.x*=2./3.;
#ifdef SMALL_REFLECTION
    return min(world,mix(1.,texture(actorShadow,q),playerInfo.w));
#else
    const float size=768.;
    float span=lampWeights.z;
    vec2 slope=planeGradient(mat3(actorVP)*n,span,13.95,size);
    float sh=filteredShadow(actorShadow,q,slope,area*(size/span)*(size/span),modes.w>0);
    return min(world,mix(1.,sh,playerInfo.w));
#endif
}
float visibility(vec3 p,vec3 n){return visibility(p,n,true);}
// The right-hand strip of the actor depth texture contains two 384-square
// perspective views. Subtract only the hidden lamp's share of the light.
float lampVisibility(vec3 p,vec3 n,float energy){
    if(lampWeights.x<=.0||energy<.006)return 1.;
    vec3 delta=p-playerInfo.xyz;
    float d2=dot(delta,delta);
    if(d2>22.)return 1.;
    float blocked=0.;
    for(int i=0;i<2;i++){
        if(lampWeights[i]<=.0)continue;
        vec4 q=lampVP[i]*vec4(p+n*.009,1.);
        if(q.w<.08)continue;
        vec3 tc=q.xyz/q.w*.5+.5;
        float edge=max(abs(tc.x-.5),abs(tc.y-.5));
        if(edge>.48||tc.z>=1.)continue;
        vec3 dl=(lampInfo[i].xyz-p)/lampInfo[i].w;
        float r2=dot(dl,dl);
        float power=1.69*pow(max(.0,1.-r2/34.),2.)/(1.+1.05*r2);
        if(power<.002)continue;
        vec2 atlas=(tc.xy+vec2(2.,float(i)))/vec2(3.,2.);
        float z=tc.z-.000081;
        // The nearest two lanterns use perspective views of the actor.
        // A centre and three opposite pairs avoid four detached penumbras.
        vec2 radius=vec2(1./1152.,1./768.)*(1.6+2.75*smoothstep(.13,5.,d2));
        float shade=2.*texture(actorShadow,vec3(atlas,z));
        const vec2 disk[3]=vec2[3](vec2(.966,.259),vec2(.259,.966),vec2(-.707,.707));
        for(int j=0;j<3;++j){
            vec2 offset=radius*disk[j];
            shade+=texture(actorShadow,vec3(atlas+offset,z))+texture(actorShadow,vec3(atlas-offset,z));
        }
        blocked+=power*lampWeights[i]*(1.-shade*.125)*(1.-smoothstep(.414,.48,edge));
    }
    return 1.-.86*playerInfo.w*sat(blocked/energy)*(1.-smoothstep(14.,22.,d2));
}
float footContact(vec3 p,vec3 n){
    vec3 delta=p-playerInfo.xyz;
    if(playerInfo.w<.001||dot(delta,delta)>1.65)return 1.;
    vec3 a=(p-leftSole.xyz)/ACTOR_SCALE,b=(p-rightSole.xyz)/ACTOR_SCALE;
    float touch=exp(-min(dot(a.xz,a.xz)*72.+abs(a.y)*13.,dot(b.xz,b.xz)*72.+abs(b.y)*13.));
    float body=exp(-dot(delta.xz,delta.xz)*5.2-abs(delta.y)*4.);
    return 1.-playerInfo.w*sat(n.y)*(.31*body+.54*touch);
}
float localLight(vec3 p){
    return lampField(p,probeUV(p)).r;
}
// Independent expanding wave fronts. Each cell has a different impact and phase.
vec3 rainRings(vec2 p){
    vec2 cell=floor(p);
    vec2 offset=vec2(hash(cell+26.),hash(cell+41.))-.5;
    vec2 v=fract(p)-.5-offset*.34;
    float radius=length(v);
    // Desynchronise impacts. Large drops carry a second, fainter crest.
    float size=hash(cell+94.);
    float t=fract(hash(cell+71.)+seconds*mix(1.36,2.85,hash(cell+43.)));
    float phase=radius-mix(.178,.331,size)*t;
    float envelope=(1.-t)*smoothstep(0.,.045,t)*step(hash(cell+8.),rain);
    float ring=exp(-abs(phase)*76.)-.58*exp(-abs(phase+.024)*101.);
    float inner=exp(-abs(phase+.052)*107.)*smoothstep(.22,.41,t)*size;
    float ripple=(ring+.41*inner)*envelope*(.49+.51*size);
    return vec3(v/max(.01,radius)*ripple,abs(ripple));
}
// Fallen petals collect at the edges of the paving. The canal carries a few downstream.
vec3 fallen(vec3 albedo,vec2 p,float amount){
    if((season.x+season.z)*amount<.01)return albedo;
    vec2 tile=p*3.63;
    vec2 cell=floor(tile);
    float chance=hash(cell+31.);
    vec2 jitter=vec2(hash(cell+7.),hash(cell+34.))-.5;
    vec2 q=fract(tile)-.5-.56*jitter;
    float a=hash(cell)*6.28318;
    q=mat2(cos(a),sin(a),-sin(a),cos(a))*q;
    float width=.073+.067*chance+.065*season.z;
    float t=q.y/width;
    float notch=(1.-smoothstep(0.,.32,abs(q.x)/width))*smoothstep(.51,.96,t);
    float r=length(q*vec2(clamp(1.67-.43*t,1.34,2.5),1.))+width*.23*notch;
    float aa=clamp(length(fwidth(tile))*.29,.0001,.07);
    float petal=1.-smoothstep(width-aa,width+aa,r);
    float opacity=step(1.-amount*.47,chance)*(1.-smoothstep(.11,.33,length(fwidth(tile))));
    vec3 tint=mix(vec3(1.,.727,.786),vec3(.99,.46,.093),season.z);
    opacity*=season.x+season.z;
    float fold=1.-smoothstep(.0,.019+aa,abs(q.x));
    tint*=.864+.28*jitter.y+.14*clamp(t,-1.,1.)+.111*fold;
    float shadow=1.-smoothstep(width-aa,width+.027+aa,r+.24*q.x);
    return mix(albedo*(1.-.26*opacity*shadow),tint,petal*opacity);
}

