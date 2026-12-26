#version 410 core
#include "frame.glsl"
in vec2 uv;
out vec4 outputColor;
vec3 color(vec2 p){return texture(colorMap,p).rgb;}
// Resolve calligraphic edges *after* the contours have been drawn. The
// destination may be larger than the painting, so this also replaces the blit.
#include "edge_aa.glsl"

void main(){
    vec2 tangent;
    outputColor=vec4(antialias(uv,.071,.827,tangent),1.);
}
