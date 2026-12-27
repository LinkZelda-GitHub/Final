// A positive, symmetric reconstruction filter in light space. The four
// coefficients in one dimension sum to one, have mean t and maintain a
// constant variance for every sub-texel position. The two outer coefficients
// vanish with zero derivative as a texel leaves the support.
vec2 shadowArea(vec2 lightMetres){
    vec2 dx=dFdx(lightMetres),dy=dFdy(lightMetres);
    return dx*dx+dy*dy;
}
// The orthographic normal is projected by the light matrix, not by the
// camera. Convert the receiver plane to dz per shadow texel. Taper the
// correction where the plane is nearly parallel to the light rays.
vec2 planeGradient(vec3 normal,float span,float depthRange,float texels){
    float facing=max(.0,-normal.z*(.5*depthRange));
    return normal.xy*(.5*span*span/(texels*depthRange))*
           (facing/max(.36,facing*facing));
}
float shadowLine(sampler2DShadow depth,vec3 q,vec3 dx,vec3 offset,vec3 weights){
    return dot(weights,vec3(texture(depth,q+offset.x*dx),
                            texture(depth,q+offset.y*dx),
                            texture(depth,q+offset.z*dx)));
}
float filteredShadow(sampler2DShadow depth,vec3 q,vec2 slope,vec2 area,bool wide){
    vec2 size=vec2(textureSize(depth,0));
    vec2 t=fract(q.xy*size-.5),s=1.-t;
    // Integrating a pixel box adds projected variance width^2 / 12.
    // Limit it to the footprint supported by the four positive weights.
    vec2 extra=min(vec2(.157),.044+area*(1./12.));
    vec2 lo=s*s*(.25+extra*(.5+t));
    vec2 hi=t*t*(.25+extra*(.5+s));
    vec3 dx=vec3(1./size.x,0.,slope.x),dy=vec3(0.,1./size.y,slope.y);
    if(!wide){
        // Pair neighbouring texels using hardware bilinear comparison.
        // This covers a 4x4 footprint with four fetches.
        vec2 b=t+lo-hi;
        vec2 u=-t-lo/(1.-b),v=s+hi/b;
        vec3 left=q+dx*u.x,right=q+dx*v.x;
        vec3 bottom=dy*u.y,top=dy*v.y;
        return mix(mix(texture(depth,left+bottom),texture(depth,right+bottom),b.x),
                   mix(texture(depth,left+top),texture(depth,right+top),b.x),b.y);
    }
    // Convolve once with [1 1 1] on each axis. The 3072 map now resolves
    // a similar physical penumbra to the 2048 map with nine comparisons.
    vec2 a=s+hi,b=2.-lo-hi,c=t+lo;
    vec2 u=-1.-t-lo/a,v=(1.-lo)/b-t,w=2.-t+hi/c;
    vec3 offsets=vec3(u.x,v.x,w.x),weights=vec3(a.x,b.x,c.x);
    float lower=shadowLine(depth,q+dy*u.y,dx,offsets,weights);
    float mid  =shadowLine(depth,q+dy*v.y,dx,offsets,weights);
    float upper=shadowLine(depth,q+dy*w.y,dx,offsets,weights);
    return (a.y*lower+b.y*mid+c.y*upper)*(1./9.);
}
