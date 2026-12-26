#version 410 core
// One-off transfer bake. Integrate the visible part of the sky hemisphere at
// each voxel, retaining the first directional moment as well as solid angle.
uniform sampler2DArrayShadow hemisphere;
uniform vec2 slopes[24];
uniform float probeHeight;
in vec2 uv;
out vec4 result;
void main(){
    vec2 p=(uv-.5)*vec2(58.,112.);
    vec4 moment=vec4(0.);
    for(int i=0;i<24;i++){
        vec2 slope=slopes[i];
        vec2 q=(p-slope*(probeHeight-4.))/vec2(76.,136.)+.5;
        float visible=texture(hemisphere,vec4(q,i,(42.-probeHeight-.065)/50.));
        vec3 dir=normalize(vec3(slope.x,1.,slope.y));
        moment+=vec4(dir,1.)*visible;
    }
    result=moment/24.;
}
