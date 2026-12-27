// Particle coordinates advance by arc length divided by speed. The
// cascade accelerates over the lip and opens into ripples at each toe.
vec3 springFlow(vec2 uv,float plunge,float aeration){
    if(uv.y>2.)return vec3(.1,.02,1.);
    vec2 q=vec2(uv.x-seconds,uv.y);
    vec2 swell=texture(surface,q*vec2(.244,.381)).rg-.5;
    vec2 curl=texture(surface,q*vec2(.796,1.16)+.062*swell).rg-.5;
    vec2 rib=texture(surface,vec2(.148*q.x,1.461*q.y)+.079*swell).rg-.5;
    vec2 fine=texture(surface,q*vec2(.92,3.61)+.045*curl+.043*rib).gb-.5;
    float plungeFoam=plunge*clamp(.35+1.55*rib.y+1.45*fine.x+.93*curl.y,0.,1.);
    float rim=smoothstep(.68,1.,abs(uv.y)+.44*swell.y);
    float froth=smoothstep(-.12,.12,1.62*fine.y+.84*curl.x+1.04*swell.y);
    float foam=(.095+.67*rim)*froth+plungeFoam+aeration*(.32+.82*froth);
    vec2 relief=.17*swell+.094*curl+.109*plunge*vec2(fine.x,2.18*rib.x+fine.y)
        +.41*aeration*fine;
    return vec3(relief,clamp(foam,0.,1.));
}
