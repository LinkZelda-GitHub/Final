#version 410 core
#include "frame.glsl"
#include "photo_environment.glsl"
#include "lunar.glsl"
in vec2 uv;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
void main(){
    vec3 r=ray(uv);
    float ds=length(r-sun.xyz),dm=length(r-moon.xyz);
    float aa=max(.0001,fwidth(ds));
    float pixel=max(.0001,max(length(dFdx(r)),length(dFdy(r))));
    float clarity=1.-overcast;
    vec3 c=atmosphere(r,.0);
    if(r.y>-.01){
        float sunSize=1.-smoothstep(.0053-aa,.0053+aa,ds);
        vec3 beam=solarTint()*smoothstep(-.035,.055,sun.y)*clarity;
        c+=beam*(26.*sunSize+3.7*exp(-ds*43.)+1.1*exp(-ds*8.));
        vec2 star=r.xy/(1.18+abs(r.z))*502.+r.z*16.;
        float st=hash(floor(star));
        float shine=smoothstep(.983,.999,st)*smoothstep(.14,.52,r.y)*(.5+.49*sin(seconds*1.36+st*53.));
        float stars=shine*(1.-smoothstep(.04,.43,length(fract(star)-.5)));
        c+=vec3(.75,.83,.94)*(1.-daylight)*clarity*.47*stars*smoothstep(.063,.16,dm);
        c=moonlight(c,r,dm,pixel);
    }
    outColor=vec4(reflectedSkyMist(c,r),1.);
    outNormal=vec4(.5,.5,.5,0.);
}
