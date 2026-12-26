#version 410 core
#include "frame.glsl"
#include "mist.glsl"
#include "materials.glsl"
#include "art.glsl"
in vec2 uv;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
float clouds(vec2 p){
    return .63*texture(surface,p).r+.24*texture(surface,p*2.07-.03).r+.13*texture(surface,p*4.57+.07).r;
}
void main(){
    vec3 r=ray(uv);
    if(style==2){
        outColor=vec4(reflectedSkyMist(artSky(vec3(0.),r),r),1.);
        outNormal=vec4(.5,.5,.5,0.);
        return;
    }
    float altitude=max(.0,r.y);
    vec3 c=mix(horizon.rgb,sky.rgb,1.-exp(-altitude*3.95));
    float ds=length(r-sun.xyz),dm=length(r-moon.xyz);
    float clarity=1.-overcast;
    c+=vec3(.37,.16,.042)*daylight*exp(-ds*3.6)*clarity;
    if(altitude>0.){
        vec2 p=r.xz/(.26+altitude);
        vec2 star=r.xy/(1.2+abs(r.z))*388.+r.z*26.;
        float st=hash(floor(star));
        float shine=(.65+.35*sin(seconds*1.6+st*15300.))*smoothstep(.98,.999,st);
        c+=vec3(.96,.96,1.)*(1.-daylight)*clarity*smoothstep(.08,.42,r.y)*shine*
            (1.-smoothstep(.05,.38,length(fract(star)-.5)));
        vec3 lunar=vec3(1.26,1.39,1.28)*(1.-daylight)*clarity;
        c+=lunar*(.23*exp(-dm*8.)+.69*exp(-dm*43.));
        c=mix(c,lunar, (1.-daylight)*(1.-smoothstep(.029,.031,dm))*clarity);
        c+=vec3(1.8,1.3,.52)*daylight*clarity*(.44*exp(-ds*14.)+.87*exp(-ds*48.));
        c+=daylight*vec3(2.4,2.,1.2)*(1.-smoothstep(.026,.029,ds))*clarity;
        vec2 cloudUV=p*vec2(.129,.185)+vec2(.0,.142)-flow.zw*.0021;
        float f=clouds(cloudUV);
        float density=smoothstep(.497,.549,f+overcast*.144)*smoothstep(0.,.156,altitude);
        float crest=smoothstep(.032,.067,f-clouds(cloudUV-vec2(.003,.008)));
        vec3 cloudColor=mix(sky.rgb*.88+horizon.rgb*.13,horizon.rgb*1.07+.04,daylight);
        cloudColor+=daylight*vec3(.125,.12,.095)*(crest+.27);
        cloudColor-=vec3(.105,.097,.068)*smoothstep(.53,.68,f);
        cloudColor=mix(cloudColor,sky.rgb*mix(1.47,.76,smoothstep(.32,.66,f)),overcast);
        c=mix(c,cloudColor,density*(.81-.66*exp(-ds*5.)*clarity));
        float wisps=texture(surface,p*vec2(.072,.43)+vec2(.002*seconds,0)).r;
        c+=daylight*.125*smoothstep(.58,.73,wisps)*smoothstep(.01,.23,altitude);
    }
    outColor=vec4(reflectedSkyMist(artSky(c,r),r),1);
    outNormal=vec4(.5,.5,.5,0);
}

