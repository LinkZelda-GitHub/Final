#version 410 core
// Transform feedback produces one position/normal stream shared by the main
// view, every mirror and every light. The index order never changes.
layout(location=0) in vec3 restPosition;
layout(location=1) in vec3 restNormal;
layout(location=2) in vec4 weights;   // two joint indices, blend, morph index
layout(location=3) in vec3 morphPosition;
layout(location=4) in vec3 morphNormal;

uniform mat4 joint[24];
uniform vec2 expression;             // blink, finger curl
out vec3 posedPosition;
out vec3 posedNormal;
void main(){
    float morph=weights.w<0.?expression.x:expression.y;
    vec4 p=vec4(restPosition+morph*morphPosition,1.);
    vec3 n=restNormal+morph*morphNormal;
    mat4 a=joint[int(weights.x)];
    mat4 b=joint[int(weights.y)];
    posedPosition=mix((a*p).xyz,(b*p).xyz,weights.z);
    vec3 normal=mix(mat3(a)*n,mat3(b)*n,weights.z);
    float d=dot(normal,normal);
    posedNormal=d>1.e-16?normal*inversesqrt(d):mat3(a)*restNormal;
    gl_Position=vec4(posedPosition,1.);
}
