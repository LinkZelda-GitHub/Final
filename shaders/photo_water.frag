#version 410 core
#include "frame.glsl"
#include "shading.glsl"
#include "skiff.glsl"
#include "swimmer.glsl"
#include "photo_environment.glsl"
in vec3 p;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
void main(){
    vec2 uv=gl_FragCoord.xy*screen.zw;
    float dist=distance(p,eye);
    vec3 v=(eye-p)/max(.001,dist);
    vec2 axis=normalize(flow.xy+vec2(.13,.23));
    vec2 xy=vec2(dot(p.xz,axis),dot(p.xz,vec2(-axis.y,axis.x)));
    float movement=seconds*.037+dot(axis,flow.zw)*.014;
    vec2 q=p.xz+vec2(.039,-.45)*movement;
    vec2 swell=texture(surface,vec2(.049,.27)*q+vec2(.024,.45)*movement).rg-.5;
    vec2 windWave=texture(surface,xy*vec2(.421,.082)-vec2(.91,.183)*movement).rg-.5;
    vec2 crossWave=texture(surface,q*vec2(.159,.621)+vec2(.43,-.82)*movement).rg-.5;
    float fine=1.-smoothstep(6.,28.,dist);
    float breeze=.12+wind*.88;
    vec2 slope=vec2(swell.y*.027,swell.x*.133)+axis*windWave.x*.083*breeze;
    slope+=crossWave*vec2(.043,.076)*fine*breeze;
    slope+=vec2(.009,.066)*cos(17.3*q.y+1.47*sin(q.x*1.17+seconds*.51)+seconds*2.2)*swell.y;
    vec3 rings=vec3(0.);
    if(rain>.001&&dist<32.&&topAt(p.xz)<.16){
        rings=rainRings(p.xz*1.83)+rainRings(p.xz*3.11+4.5);
        rings*=1.-smoothstep(14.,32.,dist);
        slope+=rings.xy*.094;
    }
    vec2 wake=skiffWater(p.xz,crossWave.y+windWave.x*.35,slope);
    vec2 wakeBody=swimmerWater(p,crossWave.x+windWave.y,slope);
    vec2 bedSample=texture(groundMap,p.xz/vec2(70.4,134.4)+.5).gb;
    wake.x=max(wake.x,wakeBody.x*.87);
    wake.y+=wakeBody.y;
    vec3 n=normalize(vec3(slope.x,1.,slope.y));
    vec3 bounce=reflect(-v,n);
    // Trace above the plane from this pixel, then mirror the resulting ray
    // into the same off-axis camera used to render the reflection texture.
    vec3 apparent=vec3(bounce.x,-bounce.y,bounce.z);
    vec4 clip=vp*vec4(p+apparent*7.5,1.);
    vec2 warped=clip.xy/max(.01,clip.w)*.5+.5;
    vec2 inset=min(min(uv,1.-uv)*.96,reflectParams.xy);
    vec2 lookup=uv+clamp(warped-uv,-inset,inset);
    vec3 reflection=settings.z>.5?texture(reflectionMap,lookup).rgb:atmosphere(bounce,3.);
    float facing=sat(dot(n,v));
    float fresnel=.021+.979*fifth(1.-facing);
    float shade=visibility(p,vec3(0.,1.,0.));
    float bed=texture(surface,p.xz*.056).r;
    float bank=1.-smoothstep(2.8,3.613,abs(p.x)+swell.r*.19);
    float hull=max(wake.x,bedSample.x);
    vec3 scatter=mix(vec3(.061,.086,.052),vec3(.094,.121,.083),bed);
    scatter=mix(scatter,vec3(.074,.106,.112),season.w);
    vec3 light=skyLight()*.95+directLight()*shade*.56;
    vec3 water=scatter*light*(.56+.44*bank);
    water+=gravelLight(p,slope,bedSample.y*2.5,swell.r,dist)*light*(.39+.49*shade);
    water+=vec3(.084,.121,.085)*rings.z*daylight;
    vec3 color=mix(water,reflection*vec3(.94,.988,.973),.113+.854*fresnel);
    // Broad highlights include forward scattering. The fallback moon image
    // takes the full sky path, just as it would in a planar reflection.
    float beam=climate.w>.0001?exp(-.5*skyMistDepth(key.y)):1.;
    shade*=beam;
    float spec=pow(sat(dot(bounce,key.xyz)),1146.);
    color+=directLight()*shade*spec*2.17;
    // A broken silver road widens along the vertical slope distribution
    // of the ripples. A bridge or moored boat can shade the entire glint.
    if(daylight<1.&&overcast<1.){
        float across=bounce.x*moon.z-bounce.z*moon.x;
        float up=bounce.y-moon.y;
        float shine=sat(dot(bounce,moon.xyz));
        float ribbon=exp(-273.*across*across-22.7*up*up)*smoothstep(.73,.95,shine);
        float facets=smoothstep(.116,.395,swell.y+.77*windWave.x+.69*crossWave.y);
        float silver=ribbon*facets*(.23+.41*fresnel)+.074*pow(shine,422.);
        if(settings.z<.5)silver+=.29*beam*(1.-smoothstep(.034,.063,distance(bounce,moon.xyz)));
        color+=vec3(.644,.807,1.)*silver*(1.-daylight)*(1.-overcast)*shade;
    }
    float erosion=smoothstep(3.501,3.618,abs(p.x)+.09*swell.x);
    color+=erosion*vec3(.058,.066,.038)*light*(.58+windWave.y);
    color*=1.-.59*hull*extra.x;
    color+=vec3(.52,.166,.061)*localLight(p)*lampPower*(.17+.24*swell.x);
    color+=wake.y*vec3(.59,.78,.73)*light;
    vec2 current=p.xz+vec2(.052*sin(p.z*1.53+seconds),seconds*.112);
    vec3 petals=fallen(vec3(.1),current,.026+.13*(1.-bank));
    float mask=sat(length(petals-.1)*4.);
    color=mix(color,linearRGB(petals)*light,mask*.94);
    outColor=vec4(mix(color,photoFog(color,p),.56),1.);
    outNormal=vec4(n*.5+.5,.12);
}
