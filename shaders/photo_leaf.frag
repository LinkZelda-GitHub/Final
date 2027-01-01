#version 410 core
#include "frame.glsl"
#include "shadow_filter.glsl"
uniform sampler2DArray materialMaps;
in vec2 leafUV;
in vec3 unlit,sunlit,leafNormal,airTint;
in vec4 lightCoord;
in float leafLOD;
flat in int isTwig;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
#include "sightline.glsl"
void main(){
    vec3 tissue=vec3(1.);
    if(isTwig==0){
        vec4 scan=textureLod(materialMaps,vec3(leafUV,24.),leafLOD);
        if(scan.a<.375)discard;
        // Correct premultiplied colour in the small mip levels.
        vec3 pigment=scan.rgb/max(.66,scan.a);
        tissue=clamp(.54+pigment*vec3(1.13,1.18,3.22),.48,1.47);
        if(leafLOD<3.9){
            vec2 veins=textureLod(materialMaps,vec3(leafUV,25.),leafLOD).xy-.5;
            tissue*=1.+.83*dot(veins,key.xz);
        }
    }
    if(viewParams.z>.5&&(gl_FragCoord.w>1.333||veilForeground(false)))discard;
    vec3 q=lightCoord.xyz*.5+.5;
    float visibility=1.;
    if(settings.w>.5&&abs(q.x-.5)<.499&&abs(q.y-.5)<.499){
        q.z-=.000065;
        if(modes.w==0)visibility=texture(shadowMap,q);
        else visibility=filteredShadow(shadowMap,q,vec2(0.),vec2(0.),false);
        visibility=mix(visibility,1.,smoothstep(.424,.496,max(abs(q.x-.5),abs(q.y-.5))));
    }
    outColor=vec4((unlit+sunlit*visibility)*tissue+airTint,1.);
    outNormal=vec4(normalize(leafNormal)*.5+.5,.28);
}
