// The pond is shallow. Work in its local tangent plane so the swimming
// paths, fins and surface refraction remain fixed to the garden.
float koi(vec2 p,float index,inout vec3 base){
    float t=seconds*(.32+index*.047)+index*2.14;
    float orbit=.49+index*.185;
    vec2 pos=vec2(cos(t),1.706*sin(t))*orbit;
    vec2 heading=normalize(vec2(-sin(t),1.706*cos(t)));
    vec2 delta=p-pos;
    vec2 q=vec2(dot(delta,heading),dot(delta,vec2(-heading.y,heading.x)));
    q.y+=sin(4.3*seconds+index+q.x*16.)*.052*smoothstep(.04,.23,-q.x);
    float fish=length(q/vec2(.191,.065+.073*q.x));
    float tail=max(abs(q.x+.205+min(.018,q.y*q.y*4.))*19.,abs(q.y)*18.+(q.x+.197)*11.);
    vec2 finUV=vec2(q.x-.019+abs(q.y)*.49,abs(q.y)-.06);
    float fins=length(finUV/vec2(.037,.044));
    float ink=1.-smoothstep(.84,1.12,min(fish,tail));
    float gills=1.-smoothstep(.83,1.16,fins);
    float spot=texture(surface,q*.41+index).r;
    vec3 tint=mix(vec3(.94,.96,.83),vec3(1.,.31,.082),smoothstep(.415,.51,spot));
    float pupil=1.-smoothstep(.005,.012,length(vec2(q.x-.133,abs(q.y)-.033)));
    tint*=1.-.83*pupil-.22*smoothstep(.41,1.,fish);
    base=mix(base,tint,ink*.91+.052*ink*spot);
    base=mix(base,vec3(.85,.64,.41),gills*.51*(1.-ink));
    return ink;
}
