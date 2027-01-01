layout(std140) uniform FrameData {
    mat4 vp,invVP,lightVP;
    vec4 camera,sun,moon,key,sky,horizon,ambient,sunlight,season,settings,params,extra,screen,climate,flow;
    ivec4 modes;
    vec4 artParams,playerInfo,viewParams; // XY sleeve clearance or follow opacity/change, Z follow, W walking eye
    mat4 actorVP;
    vec4 leftSole,rightSole,reflectParams;
    mat4 lampVP[2];
    vec4 lampInfo[2],lampWeights;
    vec4 trackBounds,tracks[24]; // XZ bounds then two vec4 per sole impression
    vec4 vessel,stroke,chime;
    vec4 mountainLamps[8];
    vec4 sight; // actor centre in pixels, meters/pixel, depth
    vec4 wingSight; // projected paper canopy, opening fraction, depth
    vec4 swimMotion,swimWater,waterImpact,swimState;
    vec4 ripples[8];
    vec4 riverLights[4]; // anchor XZ and displacement in the current wake
};
const float tau=6.28318530718;
#define eye camera.xyz
#define seconds camera.w
#define daylight sun.w
#define lampPower moon.w
#define warmth key.w
#define wind horizon.w
#define overcast climate.x
#define rain climate.y
#define wetness climate.z
#ifdef FIXED_ART
#define style FIXED_ART
#else
#define style modes.x
#endif
#define debugMode modes.y
#define passID modes.z
uniform sampler2D surface;
uniform sampler2D brush;
uniform sampler2D groundMap;
#include "probe.glsl"
uniform sampler2D coverMap,puddleMap,pondMap;
float topAt(vec2 xz){
    return 64.-72.*textureLod(coverMap,(xz+vec2(20,0))/vec2(96,-133)+.5,0.).r;
}
uniform sampler3D irradiance;
// Falloff of the small .47 m wish lights, as in bakeLights().
vec4 wishLight(vec3 offset){
    float d2=dot(offset,offset),r2=d2/(.47*.47);
    float fade=max(0.,1.-r2/34.);
    return 1.69*fade*fade/(1.+1.05*r2)*vec4(1.,offset*inversesqrt(d2+.04));
}
vec4 lampField(vec3 p,vec3 texel){
    vec4 energy=textureLod(irradiance,texel,0.);
    // Only correct the local lights displaced by a passing hull. The
    // rest of the canal and all the fixed lanterns stay in the bake.
    if(riverLights[0].x!=0.&&p.y<3.1&&abs(p.x)<6.3&&abs(p.z-vessel.y)<6.4){
        for(int i=0;i<4;i++){
            vec4 drift=riverLights[i];
            if(drift.x==0.)break;
            vec3 old=vec3(drift.x,.199,drift.y)-p;
            energy+=wishLight(old+vec3(drift.z,0.,drift.w))-wishLight(old);
        }
        energy.x=max(0.,energy.x);
    }
    if(p.x< -28.&&p.y>4.){
        // Same falloff and vector encoding as bakeLights, limited to
        // the outlying lanterns on the western cliffs.
        for(int i=0;i<8;i++){
            vec4 source=mountainLamps[i];
            if(source.w<=0.)break;
            vec3 d=source.xyz-p;
            float r2=dot(d,d)*source.w;
            if(r2>=34.)continue;
            float fade=1.-r2/34.;
            float power=1.69*fade*fade/(1.+1.05*r2);
            energy+=power*vec4(1.,d*inversesqrt(dot(d,d)+.04));
        }
    }
    return energy;
}
uniform sampler2DShadow shadowMap;
uniform sampler2DShadow actorShadow;
uniform sampler2D reflectionMap,colorMap,normalMap,depthMap,bloomMap,rawShadow;
float sat(float x){return clamp(x,0.,1.);}
float luma(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}
vec3 swing(vec3 p,vec3 origin){
    if(origin.y==-2.){
        for(int i=0;i<4;i++){
            vec4 drift=riverLights[i];
            if(drift.x==0.)break;
            if(all(equal(drift.xy,origin.xz))){p.xz+=drift.zw;break;}
        }
    }
    if(origin.y<=0.)return p;
    float wave=seconds*2.41+dot(origin.xz,flow.xy*.56);
    float angle=wind*(.044+.069*sin(wave)+.024*cos(wave*1.51));
    vec3 a=p-origin;
    float h=dot(a.xz,flow.xy);
    return p+vec3(flow.x,0.,flow.y)*(h*(cos(angle)-1.)-a.y*sin(angle))
            +vec3(0.,a.y*(cos(angle)-1.)+h*sin(angle),0.);
}
float hash(vec2 p){
    vec3 q=fract(p.xyx*vec3(.1031,.11369,.13787));
    q+=dot(q,q.yzx+19.19);
    return fract((q.x+q.y)*q.z);
}
vec3 ray(vec2 uv){
    vec4 q=invVP*vec4(uv*2.-1.,1.,1.);
    return normalize(q.xyz/q.w-eye);
}
vec3 fog(vec3 c,vec3 p){
    vec3 d=p-eye;
    float dist=length(d);
    vec3 r=d/max(.01,dist);
    float falloff=exp(-max(0.,p.y-4.)*.041);
    float factor=1.-exp(-max(dist-3.,0.)*mix(.009,.016,season.w)*sky.w*(.55+.45*falloff));
    vec3 air=mix(horizon.rgb,sky.rgb,.33+.32*max(r.y,0.));
    air=mix(air,vec3(.95,.93,.85),season.w*.28*daylight);
    float shine=pow(max(dot(r,sun.xyz),0.),9.)*daylight*(1.-overcast);
    air+=vec3(.32,.16,.055)*shine;
    if(style==2)factor=1.-pow(1.-factor,1.84);
    return mix(c,air,factor);
}
