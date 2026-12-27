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
    float movement=smoothstep(.03,2.95,abs(stroke.x));
    float push=movement*sign(stroke.x);
    float behind=-q.y*sign(stroke.x);
    float spread=abs(q.x)-.327-.331*behind;
    float trail=smoothstep(-1.,.215,behind)*(1.-smoothstep(1.,4.55,behind));
    float wave=cos(27.*spread+2.7*noise+.312*sin(9.*behind-seconds*3.2));
    float roll=exp(-8.2*abs(spread))*trail;
    float bow=(1.-smoothstep(.04,.29,abs(edge)))*movement;
    slope+=(right*sign(q.x)+axis*.3*sign(push))*
           (.125*wave*roll*movement+.096*bow*(.76+noise));
    // A fading ring follows the dipped blade on each side. Use the
    // actual oar phase to preserve synchronisation at changing speed.
    float phase=stroke.w;
    float dip=-sign(q.x)*sin(phase);
    vec2 blade=vec2(abs(q.x)-.801,q.y-(.217-.35*sign(q.x)*cos(phase)));
    float radius=length(blade);
    float pulse=stroke.z*smoothstep(.47,.94,dip)*(1.-smoothstep(.089,.46,radius));
    slope+=.126*pulse*cos(24.*radius+3.*dip)*vec2(sign(q.x)*blade.x,blade.y)*
           inversesqrt(.0001+dot(blade,blade));
    float froth=(.42*roll*movement+.23*bow+.57*pulse)*smoothstep(-.18,.37,noise);
    return vec2(contact,froth);
}
