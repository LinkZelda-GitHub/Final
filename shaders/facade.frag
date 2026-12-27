#version 410 core
#include "frame.glsl"
#include "materials.glsl"
#include "photo_environment.glsl"
#include "woodland.glsl"
in vec3 worldPos,N,color;
in vec2 tex;
flat in int mat;
out vec4 facade;
void main(){
    // Cache the colour, emissive mask and depth of both banks. The live
    // glass shader relights these probes as the clock and weather change.
    if(kind==Sprigs&&texture(surface,tex,-.55).a<.52)discard;
    if(mat==Pine)crownTips(worldPos,tex);
    if(mat==Sign&&texture(brush,tex/8.).r<.37)discard;
    if(mat==Foliage&&abs(tex.x-.5)>.18)discard;
    vec3 base=color;
    float light=0.;
    if(mat==Window||mat==ArtGlass){light=.48;base*=.66;}
    if(mat==Lantern||mat==Glow)light=1.;
    if(mat==Blossom||mat==Leaves||mat==Willow)base=vec3(.24,.39,.16);
    base*=.819+.2*normalize(N).y+.29*texture(surface,worldPos.zy*.79).g;
    facade=vec4(linearRGB(base),light);
}
