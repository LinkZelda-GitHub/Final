#version 410 core
#include "animate.glsl"
#include "photo_environment.glsl"
uniform sampler3D skyTransfer;
out vec2 leafUV;
out vec3 unlit,sunlit,leafNormal,airTint;
out vec4 lightCoord;
out float leafLOD;
flat out int isTwig;
void main(){
    // The geometry is ordered as 21 interleaved shoots, 12 quads per shoot.
    // Fade the last few shoots by scaling each blade around its petiole.
    int shoot=gl_VertexID/48;
    vec3 center=model[3].xyz;
    float range=length(eye-center);
    float detail=(modes.w==0?15.:22.)-.64*max(.0,range-4.);
    detail=max(detail,5.);
    float amount=smoothstep(.0,2.3,detail-float(shoot));
    if(amount<=.0){
        gl_Position=vec4(2.,0.,0.,1.);
        return;
    }
    float spacing=1.+.017*(22.-detail);
    vec3 local=vertexHook+(position-vertexHook)*amount*spacing;
    vec3 p=(model*vec4(local,1.)).xyz;
    float t=seconds*1.21+dot(p.xz,flow.xy*.81)+.25*p.y;
    float power=wind*.048;
    p.xz+=flow.xy*power*(.67*sin(t)+.4*sin(t*2.3)+.56);
    p.y+=power*.24*cos(1.4*t);
    gl_Position=vp*vec4(p,1.);
    leafUV=uv;
    isTwig=int(uv.x<0.);
    leafLOD=clamp(log2(max(.001,1.96*range*720./(screen.y*max(.23,length(model[0].xyz)))))+.17,0.,5.9);
    vec3 n=normalize(mat3(model)*normal);
    leafNormal=n;
    vec3 v=normalize(eye-p);
    vec3 q=(p.xzy+vec3(29.,56.,1.)+.13*n.xzy)/vec3(58.,112.,14.);
    vec4 openSky=textureLod(skyTransfer,q,0.);
    float opening=sat(.5*openSky.a+.84*dot(n,openSky.xyz));
    float overhead=.46+.54*opening;
    float direct=dot(n,key.xyz);
    float against=sat(dot(-v,key.xyz));
    float translucent=.32*max(-direct,0.)+.48*pow(against,4.);
    float tone=vertexColor.r;
    int m=int(tint.a+.5);
    float vigor=clamp(.76+.53*(luma(tint.rgb)-.215),.74,1.16);
    if(m==Blossom)vigor=.99;
    float value=sat(.47*n.y+.51+1.07*(tone-.91));
    vec3 green=mix(vec3(.104,.197,.088),vec3(.326,.46,.193),value)*vigor;
    vec3 spring=m==Blossom?mix(vec3(.66,.411,.427),vec3(.89,.765,.734),value):green*vec3(1.14,1.09,.91);
    vec3 fall=mix(vec3(.465,.169,.052),vec3(.741,.537,.114),value);
    if(m==Willow)fall=mix(fall,green,.67);
    vec3 winter=mix(vec3(.251,.273,.211),vec3(.81,.83,.84),smoothstep(.4,.83,value));
    vec3 pigment=(spring*season.x+green*season.y+fall*season.z+winter*season.w)*tone;
    if(isTwig==1)pigment=vec3(.23,.16,.089);
    vec3 base=linearRGB(pigment)*(1.-.235*wetness);
    float contact=clamp(.57+.5*length(local)+.2*n.y,.26,1.);
    vec3 fill=skyLight()*overhead+directLight()*.033;
    if(lampPower>.005)
        fill+=vec3(.78,.29,.064)*lampPower*textureLod(irradiance,(p+vec3(29,1,56))/vec3(58,14,112),0.).r;
    lightCoord=lightVP*vec4(p+n*.029,1.);
    float haze=1.-exp(-.00345*sky.w*(1.+.34*season.w)*max(.0,range-2.4));
    airTint=distantAir(-v)*haze;
    unlit=base*fill*contact*(1.-haze);
    sunlit=base*directLight()*(.132+.797*sat(direct)+translucent)*(.43+.57*contact)*(1.-haze);
}
