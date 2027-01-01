// Blade contact (world XZ and strength) and cross-keel velocity.
// Two short-lived eddies retain the waterline at each release.
uniform vec4 paddleWater[3];
float bladeEddy(vec2 world,vec4 mark,float noise,inout vec2 slope){
    if(mark.w<=0.)return 0.;
    vec2 d=world-mark.xy;
    float r2=dot(d,d);
    if(r2>.5184)return 0.;
    float radius=sqrt(r2+.0001),age=mark.z;
    float envelope=mark.w*(1.-smoothstep(.02,.93,age));
    float dist=radius-.086-.514*age+.025*noise;
    float ring=1.-smoothstep(.012,.104,abs(dist));
    float swirl=1.-smoothstep(.03,.16+.15*age,radius);
    slope+=envelope*(.098*ring*dist*15.+.035*swirl)*d/radius;
    return envelope*(.145*ring+.23*swirl);
}
// XY are the contact occlusion and the fraction of entrained air. A small
// moving footprint bounds the trigonometry, including in both mirror views.
vec2 skiffWater(vec2 world,float noise,inout vec2 slope){
    vec2 d=world-vessel.xy;
    if(dot(d,d)>24.)return vec2(0.);
    vec2 axis=vessel.zw,right=vec2(-axis.y,axis.x);
    vec2 q=vec2(dot(right,d),dot(axis,d));
    float curv=q.y*q.y;
    float edge=max(abs(q.x)+.136*curv+.059*curv*curv-.343,abs(q.y)-1.064);
    float contact=1.-smoothstep(-.087,.36,edge);
    // A turning hull can still be sliding along its former heading.
    // Keep the contact fixed to the wood and align the wake to the glide.
    vec2 velocity=stroke.x*axis+paddleWater[0].w*right;
    float speed=length(velocity);
    if(speed<=.03&&paddleWater[0].z<=0.&&paddleWater[1].w<=0.&&paddleWater[2].w<=0.)
        return vec2(contact,0.);
    vec2 heading=velocity/max(.001,speed);
    vec2 lateral=vec2(-heading.y,heading.x);
    float movement=smoothstep(.03,2.71,speed);
    float behind=-dot(d,heading),across=dot(d,lateral);
    float spread=abs(across)-.327-.331*behind;
    float trail=smoothstep(-1.,.215,behind)*(1.-smoothstep(1.,4.55,behind));
    float wave=cos(27.*spread+2.7*noise+.312*sin(9.*behind-seconds*3.2));
    float roll=exp(-8.2*abs(spread))*trail;
    float bow=(1.-smoothstep(.04,.29,abs(edge)))*movement;
    slope+=(lateral*sign(across)+heading*.3)*(.125*wave*roll*movement+.096*bow*(.76+noise));
    // Use the intersection of the actual moving blade and water plane.
    // Stowing the paddle or coasting with both ends clear makes no ripples.
    float pulse=0.;
    if(paddleWater[0].z>0.){
        vec2 blade=world-paddleWater[0].xy;
        float r2=dot(blade,blade);
        if(r2<.2116){
            float radius=sqrt(r2);
            pulse=paddleWater[0].z*(1.-smoothstep(.089,.46,radius));
            slope+=.126*pulse*cos(24.*radius+3.*abs(sin(stroke.w)))*blade*inversesqrt(.0001+r2);
        }
    }
    float foam=bladeEddy(world,paddleWater[1],noise,slope);
    foam+=bladeEddy(world,paddleWater[2],noise,slope);
    float froth=(.42*roll*movement+.23*bow+.57*pulse+foam)*smoothstep(-.18,.37,noise);
    return vec2(contact,froth);
}
