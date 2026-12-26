// Petals open at a small notch. Long leaves taper to a hooked point.
// The dry contour follows the mesh UV even while the twig bends.
float petalShape(vec2 p){
    // A rounded shoulder, a split tip and a tapered base.
    float notch=max(0.,1.-5.63*abs(p.x))*smoothstep(.497,.81,p.y);
    vec2 q=vec2(p.x*(1.19-.47*p.y),p.y);
    return length(q)+.281*notch+.075*abs(q.x*q.y);
}
vec3 leafMark(vec2 st,vec3 n,int material){
    vec2 q=st*2.-1.;
    float bud=material==Blossom?season.x:0.;
    float angle=.27*n.x+.19*n.y;
    float seed=imprint.x;
    q.x+=angle*(q.y*q.y-.39);
    float blade=abs(q.x)*(material==Willow?1.86:1.29)+q.y*q.y*.92+.097*abs(q.y);
    float field=blade;
    vec2 pen=q;
    if(bud>.001){
        vec2 a=q;
        float petal;
        if(seed<.61){
            a=mat2(.78,-.624,.624,.78)*(q-vec2(-.291,.084))*1.48;
            vec2 b=mat2(.78,.624,-.624,.78)*(q-vec2(.292,-.073))*1.85;
            petal=petalShape(a);
            if(petal>.89){
                float other=petalShape(b);
                if(other<petal){petal=other;a=b;}
            }
        }else{
            a*=.998+.81*(seed-.61);
            a.x+=.13*a.y;
            petal=petalShape(a);
        }
        field=mix(blade,petal,bud);
        pen=mix(pen,a,bud);
    }
    float footprint=max(fwidth(q.x),fwidth(q.y));
    float presence=1.-smoothstep(.118,.44,footprint);
    float edge=.909+.038*sin(pen.y*8.+n.x*6.)*presence;
    if(field>edge)discard;
    float ink=.032+.083*bud+.081*(.5-.5*pen.y)+.069*pen.x+.046*(seed-.5);
    float width=clamp(footprint*.67,.017,.149);
    float rim=smoothstep(edge-ink-width,edge-ink+width,field);
    float vein=1.-smoothstep(.013,.027+width,abs(pen.x+.038*sin(pen.y*4.)));
    rim+=.61*vein*(1.-smoothstep(-.613,.073,pen.y));
    return vec3(presence*sat(rim),sat(.5+.484*pen.y+.16*(seed-.5)),bud);
}
