#version 410 core
#include "frame.glsl"
in vec2 uv;
out vec4 col;
uniform int axis;
void main(){
    vec3 c=vec3(0.);
    if(axis==0){
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
            vec3 v=texture(colorMap,uv+screen.zw*vec2(i,j)*1.35).rgb;
            c+=v*smoothstep(.78,1.34,max(v.r,max(v.g,v.b)))/9.;
        }
    }else{
        vec2 dir=(axis==1?vec2(1,0):vec2(0,1))/vec2(textureSize(bloomMap,0));
        c=texture(bloomMap,uv).rgb*.19648;
        for(int k=-1;k<=1;k+=2){
            c+=texture(bloomMap,uv+dir*1.41176*k).rgb*.2969;
            c+=texture(bloomMap,uv+dir*3.29412*k).rgb*.09447;
            c+=texture(bloomMap,uv+dir*5.17647*k).rgb*.01038;
        }
    }
    col=vec4(c,1.);
}

