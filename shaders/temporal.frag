#version 410 core
#include "frame.glsl"
uniform sampler2D historyImage;
uniform mat4 previousVP;
uniform float retained;
in vec2 uv;
out vec4 filtered;
// Keep luminance independent of chroma when clipping the reprojected colour.
vec3 ycocg(vec3 c){
    return vec3(.25*c.r+.5*c.g+.25*c.b,.5*(c.r-c.b),.5*c.g-.25*(c.r+c.b));
}
vec3 toRGB(vec3 c){return vec3(c.x+c.y-c.z,c.x+c.z,c.x-c.y-c.z);}
// Repeated bilinear reprojection progressively erases small shop lettering.
// A separable cubic reconstruction merges its two central taps in hardware.
vec3 reconstruct(vec2 p){
    vec2 x=p*screen.xy;
    vec2 anchor=floor(x-.5)+.5;
    vec2 t=x-anchor;
    vec2 a=t*(-.5+t*(1.-.5*t));
    vec2 b=1.+t*t*(-2.5+1.5*t);
    vec2 d=t*t*(-.5+.5*t);
    vec2 c=1.-a-b-d;
    vec2 middle=b+c;
    vec2 low=(anchor-1.)*screen.zw;
    vec2 centre=(anchor+c/middle)*screen.zw;
    vec2 high=(anchor+2.)*screen.zw;
    vec3 row0=a.x*texture(historyImage,low).rgb+
              middle.x*texture(historyImage,vec2(centre.x,low.y)).rgb+
              d.x*texture(historyImage,vec2(high.x,low.y)).rgb;
    vec3 row1=a.x*texture(historyImage,vec2(low.x,centre.y)).rgb+
              middle.x*texture(historyImage,centre).rgb+
              d.x*texture(historyImage,vec2(high.x,centre.y)).rgb;
    vec3 row2=a.x*texture(historyImage,vec2(low.x,high.y)).rgb+
              middle.x*texture(historyImage,vec2(centre.x,high.y)).rgb+
              d.x*texture(historyImage,high).rgb;
    return a.y*row0+middle.y*row1+d.y*row2;
}
void main(){
    vec3 c=texture(colorMap,uv).rgb;
    float z=texture(depthMap,uv).r;
    float viewZ=params.x*params.y/(params.y-z*(params.y-params.x));
    filtered=vec4(c,viewZ);
    if(retained<=0.)return;
    vec4 p=invVP*vec4(uv*2.-1.,z*2.-1.,1.);
    vec4 prev=previousVP*vec4(p.xyz/p.w,1.);
    vec2 q=prev.xy/prev.w*.5+.5;
    if(prev.w<.01||any(greaterThan(abs(q-.5),vec2(.4999))))return;
    vec4 old=texture(historyImage,q);
    float depthError=abs(prev.w-old.a)/max(.01,prev.w);
    float valid=1.-smoothstep(.016,.085,depthError);
    if(z>.99998&&old.a>params.y*.95)valid=1.;
    // Preserve subpixel edges at rest, but discard occluded history during
    // turns. The neighbourhood clamp also bounds these edge samples.
    float speed=length((uv-q)*screen.xy);
    valid=max(valid,.71*(1.-smoothstep(.9,1.68,speed)));
    if(valid<=0.)return;
    vec3 m=vec3(0.),square=vec3(0.);
    vec3 lo=vec3(1.),hi=vec3(-1.);
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        vec3 s=ycocg(texture(colorMap,uv+screen.zw*vec2(i,j)).rgb);
        m+=s/9.;square+=s*s/9.;
        lo=min(lo,s);hi=max(hi,s);
    }
    vec3 sigma=sqrt(max(vec3(0.),square-m*m));
    float moving=smoothstep(1.35,14.,speed);
    vec3 width=sigma*mix(1.45,.91,moving)+.003;
    vec3 history=ycocg(reconstruct(q));
    vec3 bounded=clamp(history,max(lo,m-width),min(hi,m+width));
    float disagreement=abs(history.x-bounded.x);
    float trust=valid*(1.-.92*smoothstep(.024,.18,disagreement));
    float material=texture(normalMap,uv).a;
    // Animated silhouettes, ripples and rain cannot be tracked using a
    // stationary-world projection. Reduce feedback on those pixels.
    if(material>.60&&material<.82)trust*=.50;
    if(material>.01&&material<.21)trust*=.48;
    if(material>.21&&material<.37)trust*=.81;
    trust*=1.-.21*rain;
    vec3 current=ycocg(c);
    current.x+=clamp((current.x-m.x)*.147,-.033,.033);
    float blend=min(retained,.795-.386*moving)*trust;
    filtered=vec4(clamp(toRGB(mix(current,bounded,blend)),0.,1.),viewZ);
}
