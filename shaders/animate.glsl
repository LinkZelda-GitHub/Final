#include "frame.glsl"
#include "materials.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 vertexColor;
layout(location=4) in mat4 model;
layout(location=8) in vec4 tint;
layout(location=9) in vec3 vertexHook;
layout(location=10) in vec4 hinge;

mat2 bellTurn(bool hammer){
    vec2 cs=hammer?chime.zw:chime.xy;
    return mat2(cs,vec2(-cs.y,cs.x));
}
// All passes use the same time, seasonal deformation and boat motion.
vec3 animate(out int mat,out vec3 color){
    vec3 p=(model*vec4(position,1)).xyz;
    p=swing(p,kind<0?vertexHook:hinge.xyz);
    vec4 information=kind<0?vertexColor:tint;
    mat=int(information.w+.5);
    if(mat>=200){
        bool hammer=mat>=300;
        mat%=100;
        vec2 pivot=vec2(26.60,hammer?-57.98:-59.);
        p.yz=pivot+bellTurn(hammer)*(p.yz-pivot);
    }else if(mat>=100){
        mat-=100;
        p.y+=(.021+.011*wind)*sin(1.7*seconds+.74*p.x+.33*p.z);
    }
    color=information.rgb;
    if(kind==FlowerHead){
        color=uv.x>1.5?vertexColor.rgb:mix(color*(.73+.314*uv.y),vec3(1.),.25*uv.y*uv.y);
    }
    if(kind<0&&mat==Spring&&uv.y>2.){
        float life=-vertexHook.y,t=life*fract(seconds/life+uv.x);
        p.xz+=vertexHook.xz*t;
        p.y+=4.905*t*(life-t);
    }
    if(mat==SilkFringe){
        float phase=seconds*3.43+dot(vertexHook.xz,flow.xy)*.61;
        float ripple=.096*sin(phase+.27*uv.x)+.236*sin(.78*phase);
        float arc=clamp((.21+ripple)*wind,-.56,1.08)*uv.y;
        float strand=.168*length(p-vertexHook)*uv.y;
        p.xz+=flow.xy*sin(arc)*strand;
        p.y+=strand*(1.-cos(arc));
    }
    if(mat==Leaves||mat==Blossom||mat==Willow||mat==Grass||mat==Foliage||mat==WaterPlant||mat==Petal){
        float t=seconds*1.21+dot(p.xz,flow.xy*.81)+.25*p.y;
        float power=(mat==Foliage?.096:mat==Grass?.062:mat==WaterPlant?.009:.048);
        if(kind==FlowerHead)power=.062;
        if(kind==Box&&mat==Grass)power*=position.y+.5;
        power*=wind*(kind==Tuft?uv.y:kind==BambooSpray?position.y:mat==Foliage?.32+uv.y:1.);
        p.xz+=flow.xy*power*(.67*sin(t)+.4*sin(t*2.3)+.56);
        p.y+=power*.24*cos(1.4*t);
    }
    return p;
}
