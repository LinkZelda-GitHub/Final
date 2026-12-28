#version 410 core
#include "animate.glsl"
invariant gl_Position;
out vec2 leafUV;
void main(){
    leafUV=uv;
    int material;
    vec3 tintColor;
    vec3 p=animate(material,tintColor);
    // Material IDs are constant per triangle. Cull non-casters before rasterization.
    bool hidden=material==Sign||material==Foliage||material==Pine||
                (season.w>.65&&(material==WaterPlant||material==Petal));
    if(passID!=1){
        hidden=hidden||material==Leaves||material==Willow||material==Blossom||material==Grass;
        // Foliage and spray between the eye and player can be faded in
        // the colour pass. Their hidden fragments must not seed early Z.
        if((material==Bark||material==Spring)&&sight.w>0.)hidden=true;
    }
    gl_Position=hidden?vec4(2.,0.,0.,1.):vp*vec4(p,1.);
}
