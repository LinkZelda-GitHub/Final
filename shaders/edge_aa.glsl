vec3 antialias(vec2 p,float threshold,float strength,out vec2 tangent){
    vec2 d=screen.zw;
    vec3 center=color(p);
    float a=luma(color(p-d)),b=luma(color(p+vec2(d.x,-d.y)));
    float c=luma(color(p+vec2(-d.x,d.y))),e=luma(color(p+d));
    float lo=min(min(a,b),min(c,e)),hi=max(max(a,b),max(c,e));
    tangent=vec2(a+b-c-e,b+e-a-c);
    if(hi-lo<threshold)return center;
    vec2 dir=tangent;
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+.083),vec2(-5),vec2(5))*d;
    vec3 filtered=.5*(color(p+dir*.167)+color(p-dir*.167));
    vec3 soft=.5*filtered+.25*(color(p+dir*.5)+color(p-dir*.5));
    float x=luma(soft);
    return mix(center,x<lo||x>hi?filtered:soft,strength);
}
