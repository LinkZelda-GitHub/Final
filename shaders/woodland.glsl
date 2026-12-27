// Both mountain passes see the same silhouettes. Branches and negative
// space are tied to the slope, not to the screen or the active camera.
float crownTips(vec3 p,vec2 uv){
    bool cedar=uv.y>1.5;
    float h=uv.y-(cedar?2.:0.);
    vec2 plane=vec2(.74*p.x+.61*p.z,p.y);
    vec2 leaf=texture(surface,plane*.58).rg-.5;
    vec2 grove=texture(surface,plane*.127).rg-.5;
    if(uv.y>3.5){
        // The near grove has closed crowns. Break up just the perimeter,
        // retaining volume from above and where two clusters overlap.
        float y=uv.y-4.;
        vec2 fleck=texture(surface,(p.xz+vec2(.6,-.39)*p.y)*.59).rg-.5;
        if(uv.x>.773+.53*fleck.y+.31*leaf.x)discard;
        return clamp(.14+.84*y+1.2*fleck.x+.83*leaf.y+.37*grove.x,.0,1.);
    }
    float u=abs(uv.x+.13*grove.y);
    float rim;
    if(cedar){
        float tier=fract(h*7.32+.71*u+.69*grove.x+.416*leaf.x);
        float branch=.51+.412*smoothstep(.07,.89,tier);
        rim=(1.-h)*branch*(1.04+.37*grove.x+.581*leaf.y);
    }else{
        float q=(h-.564+.08*leaf.x)*2.39;
        rim=sqrt(max(.0,1.-q*q))*(.783+.51*grove.x+.563*leaf.x);
    }
    float trunk=.027*(1.-h);
    if(u>trunk&&(h<.094||u>rim))discard;
    return clamp(.497+.96*leaf.x+1.226*leaf.y+.51*grove.x,.0,1.)*smoothstep(.069,.66,h);
}
