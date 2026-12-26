#version 410 core
#include "frame.glsl"
out vec3 p;
void main(){
    // A real water plane lets the depth buffer reject hidden fragments
    // before evaluating waves, reflections, caustics and rain rings.
    p=vec3((gl_VertexID&1)==0?-3.72:3.72,0.,gl_VertexID<2?-51.:51.);
    gl_Position=vp*vec4(p,1.);
}
