#version 410 core
uniform sampler2D surface;
in vec2 leafUV;
void main(){
    // A fixed mip keeps the holes in the canopy stable as the sun moves.
    // At this distance a fine blade projects to less than one shadow texel.
    if(textureLod(surface,leafUV,3.25).a<.57)discard;
}
