// HDR light transport in linear RGB. The display response lives in photo_post.glsl.
#include "mist.glsl"
uniform sampler2DArray skyMaps;
float fifth(float x){float a=x*x;return a*a*x;}
vec3 linearRGB(vec3 c){
    c=max(c,vec3(0.));
    return c*(c*(c*.305306+.682171)+.012523);
}
vec3 solarTint(){
    return mix(vec3(1.,.951,.844),vec3(1.,.455,.178),warmth);
}
vec3 directLight(){
    float elevation=smoothstep(-.044,.18,sun.y);
    vec3 noon=solarTint()*elevation*(1.31+.31*sat(sun.y));
    vec3 night=vec3(.041,.064,.116)*(1.-daylight);
    return (noon+night)*(1.-.97*overcast);
}
vec3 skyLight(){
    vec3 cool=mix(vec3(.458,.579,.737),vec3(.645,.683,.723),overcast);
    cool=mix(cool,vec3(.458,.468,.567),warmth*(1.-overcast));
    vec3 night=mix(vec3(.032,.059,.119),vec3(.071,.089,.135),overcast);
    return mix(night,cool,daylight)*artParams.x;
}
vec3 distantAir(vec3 d){
    float ds=max(dot(d,sun.xyz),0.);
    vec3 horizonColor=mix(vec3(.84,.93,1.02),vec3(1.14,.634,.355),warmth*(1.-overcast));
    vec3 dusk=vec3(.051,.096,.185)+.415*warmth*vec3(.8,.44,.32);
    vec3 back=pow(ds,8.)*vec3(.28,.226,.16)*(1.-overcast);
    return mix(dusk,horizonColor+back,daylight);
}
vec3 photoFog(vec3 c,vec3 p){
    vec3 dir=p-eye;
    float dist=max(.001,length(dir));
    float density=.00345*sky.w*(1.+.34*season.w);
    float factor=1.-exp(-density*max(0.,dist-2.4)*(.61+.39*exp(-.051*max(0.,p.y-5.))));
    return reflectedMist(mix(c,distantAir(dir/dist),factor),p);
}
vec3 atmosphere(vec3 d,float lod){
    d=normalize(d+vec3(.0015*flow.z,0.,.0015*flow.w)*max(.0,d.y));
    // The captured skies have their bright meridian at u=0, zenith at v=0.
    float u=atan(dot(d.xz,vec2(-sun.z,sun.x)),dot(d.xz,sun.xz)+1.e-6)/tau;
    float altitude=max(.0,d.y);
    float v=acos(min(.999999,altitude))*(2./tau);
    vec3 clear=textureLod(skyMaps,vec3(u,v,0.),lod).rgb;
    vec3 gold=textureLod(skyMaps,vec3(u,v,1.),lod).rgb;
    vec3 cloud=textureLod(skyMaps,vec3(u,v,2.),lod).rgb;
    vec3 light=mix(clear*vec3(.98,1.025,1.085)*1.55,gold*vec3(1.13,1.03,1.0),warmth);
    light=mix(light,cloud*vec3(1.18,1.26,1.37),overcast);
    vec3 dark=mix(vec3(.048,.098,.21),vec3(.012,.032,.089),1.-exp(-altitude*3.6));
    dark*=mix(1.,.78+.33*luma(cloud),overcast);
    dark+=warmth*vec3(.38,.155,.143)*(1.-altitude);
    vec3 c=mix(dark,light,daylight);
    c=mix(distantAir(d),c,smoothstep(-.08,.105,d.y));
    return c;
}
