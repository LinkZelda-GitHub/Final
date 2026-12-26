#version 410 core
#include "frame.glsl"
in vec2 uv;
layout(location=0) out vec4 washes;

// Two nested pigment blooms. BA is the signed derivative towards darker ink.
// The source is full resolution. This intermediate is half size with linear sampling.
float pigment(vec2 p){
    return 1.-sat(luma(texture(colorMap,p).rgb));
}
void main(){
    float center=pigment(uv);
    vec2 tooth=texture(surface,gl_FragCoord.xy/234.).rg-.5;
    float radius=mix(1.15,2.57,artParams.z)*clamp(screen.y/850.,.86,2.0);
    vec2 stepUV=screen.zw*radius*(1.+.32*tooth);
    float closeWash=2.*center,farWash=0.;
    vec2 gradient=vec2(0.);
    const vec2 directions[8]=vec2[8](
        vec2(.9239,.3827),vec2(.3827,.9239),vec2(-.3827,.9239),vec2(-.9239,.3827),
        vec2(-.9239,-.3827),vec2(-.3827,-.9239),vec2(.3827,-.9239),vec2(.9239,-.3827));
    for(int i=0;i<8;i++){
        vec2 dir=directions[i];
        float a=pigment(uv+dir*stepUV);
        vec2 rotated=.955*dir+.297*vec2(-dir.y,dir.x);
        float b=pigment(uv+rotated*2.68*stepUV);
        closeWash+=a;farWash+=b;
        gradient+=a*dir*.69+b*rotated*.31;
    }
    closeWash*=.10;
    farWash=mix(closeWash,farWash*.125,.68);
    washes=vec4(closeWash,farWash,gradient*.337);
}
