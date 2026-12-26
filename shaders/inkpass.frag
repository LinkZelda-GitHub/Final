#version 410 core
#include "frame.glsl"
in vec2 uv;
layout(location=0) out vec4 washes;

// Bilinear gathers in two crossed squares. The derivative comes from the
// same pigment samples as the wash, not another full-resolution pass.
float pigment(vec2 p){return 1.-sat(luma(texture(colorMap,p).rgb));}
void main(){
    vec2 d=screen.zw*mix(1.24,2.59,artParams.z)*clamp(screen.y/850.,.86,2.);
    float west=pigment(uv-vec2(d.x,0)),east=pigment(uv+vec2(d.x,0));
    float north=pigment(uv+vec2(0,d.y)),south=pigment(uv-vec2(0,d.y));
    vec2 a=d*1.97,b=a*vec2(-1.,1.);
    float ne=pigment(uv+a),sw=pigment(uv-a);
    float nw=pigment(uv+b),se=pigment(uv-b);
    float first=(west+east+north+south+pigment(uv)*2.)/6.;
    float outer=mix(first,(ne+sw+nw+se)*.25,.73);
    vec2 slope=vec2(east-west,north-south)*.548+
               vec2(ne+se-nw-sw,ne+nw-se-sw)*.182;
    washes=vec4(first,outer,slope);
}
