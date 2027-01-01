#version 410 core
#include "frame.glsl"
uniform sampler2D historyImage,motionMap;
// The two matrices used for this transform never contain the sample offset.
uniform mat4 historyClip;
uniform vec2 samplePhase;
uniform bool fixedCamera;
uniform float retained;
in vec2 uv;
out vec4 filtered;
// Keep luminance independent of chroma when clipping the reprojected colour.
vec3 ycocg(vec3 c){
    return vec3(.25*c.r+.5*c.g+.25*c.b,.5*(c.r-c.b),.5*c.g-.25*(c.r+c.b));
}
vec3 toRGB(vec3 c){return vec3(c.x+c.y-c.z,c.x+c.z,c.x-c.y-c.z);}
// Two-dimensional cubic reprojection without the four small corner taps.
// Renormalise after dropping them, so a constant colour is invariant.
vec3 reconstruct(vec2 q){
    vec2 x=q*screen.xy;
    vec2 anchor=floor(x-.5)+.5;
    vec2 t=x-anchor;
    vec2 a=t*(-.66+t*(1.32-.66*t));
    vec2 b=1.+t*t*(-2.34+1.34*t);
    vec2 d=t*t*(-.66+.66*t);
    vec2 c=1.-a-b-d;
    vec2 middle=b+c;
    vec2 low=(anchor-1.)*screen.zw;
    vec2 centre=(anchor+c/middle)*screen.zw;
    vec2 high=(anchor+2.)*screen.zw;
    vec3 row=a.x*textureLod(historyImage,vec2(low.x,centre.y),0.).rgb+
             middle.x*textureLod(historyImage,centre,0.).rgb+
             d.x*textureLod(historyImage,vec2(high.x,centre.y),0.).rgb;
    vec3 rest=a.y*textureLod(historyImage,vec2(centre.x,low.y),0.).rgb+
              d.y*textureLod(historyImage,vec2(centre.x,high.y),0.).rgb;
    return (row*middle.y+rest*middle.x)/(middle.y+(a.y+d.y)*middle.x);
}
// Current samples cover the subpixel position (i+offset), not i.
// The quadratic weights have sum 1 and first moment -offset. Reuse
// these nine taps for the colour and variance bounds of the history.
vec3 centreWeights(float offset){
    float h=.5*offset*offset;
    return vec3(h+.5*offset,1.-2.*h,h-.5*offset);
}
void main(){
    ivec2 pixel=ivec2(gl_FragCoord.xy);
    float z=texelFetch(depthMap,pixel,0).r;
    float viewZ=params.x*params.y/(params.y-z*(params.y-params.x));
    vec3 wx=centreWeights(samplePhase.x),wy=centreWeights(samplePhase.y);
    vec3 reconstructed=vec3(0.),m=vec3(0.),square=vec3(0.);
    vec3 lo=vec3(1.),hi=vec3(-1.);
    ivec2 last=textureSize(colorMap,0)-1;
    for(int j=0;j<3;++j)for(int i=0;i<3;++i){
        ivec2 location=clamp(pixel+ivec2(i-1,j-1),ivec2(0),last);
        vec3 s=ycocg(texelFetch(colorMap,location,0).rgb);
        reconstructed+=wx[i]*wy[j]*s;
        m+=s*(1./9.);square+=s*s*(1./9.);
        lo=min(lo,s);hi=max(hi,s);
    }
    vec3 current=clamp(reconstructed,lo,hi);
    current.x+=clamp((current.x-m.x)*(fixedCamera?.153:.294),-.046,.046);
    filtered=vec4(clamp(toRGB(current),0.,1.),viewZ);
    if(retained<=0.)return;
    float material=texelFetch(normalMap,pixel,0).a;
    bool character=material>.60&&material<.82;
    vec4 old;
    float speed=0.,valid=1.;
    if(fixedCamera&&!character){
        old=texelFetch(historyImage,pixel,0);
    }else{
        vec4 prev=historyClip*vec4(uv*2.-1.,z*2.-1.,1.);
        if(prev.w<=.0001)return;
        vec2 q=character?uv+texelFetch(motionMap,pixel,0).rg:prev.xy/prev.w*.5+.5;
        if(any(greaterThan(abs(q-.5),vec2(.4999))))return;
        float expected=prev.w*viewZ;
        speed=length((uv-q)*screen.xy);
        old=textureLod(historyImage,q,0.);
        float depthError=abs(expected-old.a)/max(.01,expected);
        valid=1.-smoothstep(.016,.085,depthError);
        if(z>.99998&&old.a>params.y*.95)valid=1.;
        valid=max(valid,.8*(1.-smoothstep(.2,1.35,speed)));
        if(valid<=0.)return;
        old.rgb=reconstruct(q);
    }
    vec3 sigma=sqrt(max(vec3(0.),square-m*m));
    float moving=smoothstep(.26,11.,speed);
    vec3 width=sigma*mix(1.86,.97,moving)+.004;
    vec3 history=ycocg(old.rgb);
    vec3 bounded=clamp(history,max(lo,m-width),min(hi,m+width));
    float disagreement=abs(history.x-bounded.x);
    float trust=valid*(1.-.91*smoothstep(.025,.205,disagreement));
    float limit=mix(.944,.725,smoothstep(.0,.73,speed))-.269*moving;
    // With a stationary lens, a subpixel ridge or a wire can vanish from
    // the current neighbourhood for one phase of the eight samples. Ease
    // the clamp only for small differences. A moving edge still rejects
    // history, and the reprojected character keeps its shorter exposure.
    bool river=material>.01&&material<.21;
    bool crown=material>.21&&material<.37;
    if(fixedCamera&&!character){
        float react=smoothstep(.006,.126,length(history-bounded));
        bounded=mix(history,bounded,.105+.895*react);
        limit=river?.846:crown?.916:.977;
    }else{
        if(character)limit=min(limit,.891);
        // Animated water and leaves have no independent velocity buffer.
        if(river)limit*=.67;
        if(crown)limit*=.86;
    }
    if(character&&viewParams.z>.5){
        // A blended shoulder and the paving behind it have different
        // velocities. Do not carry the paving along with the sleeve.
        float change=smoothstep(.008,.105,viewParams.y);
        float mixed=(1.-viewParams.x)*smoothstep(.1,1.8,speed);
        limit*=1.-.76*max(change,mixed);
    }
    limit*=1.-.19*rain;
    float blend=min(retained,limit)*trust;
    filtered.rgb=clamp(toRGB(mix(current,bounded,blend)),0.,1.);
}
