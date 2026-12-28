#version 410 core
#include "frame.glsl"
#include "shading.glsl"
#include "skiff.glsl"
#include "swimmer.glsl"
#include "materials.glsl"
#include "art.glsl"
in vec3 p;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
void main(){
    vec2 uv=gl_FragCoord.xy*screen.zw;
    float len=distance(p,eye);
    vec3 d=(p-eye)/len;
    float t=seconds*.048;
    vec2 st=p.xz-flow.zw*.017;
    vec2 a=texture(surface,st*vec2(.055,.193)+vec2(.08,.63)*t).rg-.5;
    vec2 b=texture(surface,st*vec2(.105,.241)-vec2(.15,.38)*t+vec2(.41,.2)).rg-.5;
    vec2 c=texture(surface,st*vec2(.025,.04)+vec2(-.06,.134)*t).rg-.5;
    float wave=(a.x+b.x*.73+c.x*.77);
    vec2 slope=vec2((a.y+b.y*.75)*.106+c.x*.093,wave*.31+a.y*.047);
    slope*=.8+wind*.21;
    vec3 rings=vec3(0);
    if(rain>.001&&len<31.&&topAt(p.xz)<.16){
        rings=rainRings(p.xz*1.87)+rainRings(p.xz*2.66+4.3);
        rings*=1.-smoothstep(13.,31.,len);
        slope+=rings.xy*.107;
    }
    vec2 wake=skiffWater(p.xz,a.y+b.x*.36,slope);
    vec2 wakeBody=swimmerWater(p,a.x+c.y,slope);
    vec2 bedSample=texture(groundMap,p.xz/vec2(70.4,134.4)+.5).gb;
    wake.x=max(wake.x,wakeBody.x*.87);
    wake.y+=wakeBody.y;
    vec3 n=normalize(vec3(slope.x,1.,slope.y));
    float fresnel=pow(1.-sat(dot(-d,n)),2.34);
    vec2 delta=vec2(slope.x*.096,slope.y*.22)*clamp(14./len,.32,1.07);
    vec2 lookup=clamp(uv+clamp(delta,-reflectParams.xy,reflectParams.xy),vec2(.001),vec2(.999));
    vec3 refl=settings.z>.5?texture(reflectionMap,lookup).rgb:mix(horizon.rgb,sky.rgb,.67);
    float shade=visibility(p,vec3(0,1,0));
    vec3 deep=mix(vec3(.087,.427,.427),vec3(.223,.452,.516),season.w);
    vec3 water=deep*(ambient.rgb*.83+sunlight.rgb*shade*.61);
    water+=gravelLight(p,slope,bedSample.y*2.5,wave,len)*(.61+.72*daylight);
    water+=vec3(.053,.095,.086)*(.5+wave);
    vec3 color=mix(water,refl*vec3(.86,.992,1.05),.39+.53*fresnel);
    vec3 reflected=reflect(d,n);
    float glint=pow(max(dot(reflected,key.xyz),0.),560.);
    float streak=pow(max(dot(normalize(reflected.xz),normalize(key.xz)),0.),90.);
    float fleck=smoothstep(.229,.304,wave)*smoothstep(-.03,.27,b.y);
    color+=sunlight.rgb*(glint*2.21*shade+streak*fleck*.91);
    color+=vec3(.53,.815,.83)*fleck*(.24+.63*daylight);
    float illumination=localLight(p);
    color+=vec3(1.,.394,.09)*illumination*lampPower*(.42+.54*a.y);
    float shore=abs(p.x)+wave*.185;
    color+=vec3(.46,.64,.57)*smoothstep(3.43,3.63,shore)*(.22+.37*a.y);
    color+=rings.z*vec3(.57,.74,.86);
    float hull=max(wake.x,bedSample.x);
    color*=1.-extra.x*.53*hull;
    float flecks=.5+.5*sin(23.*st.y+3.*sin(st.x*3.+seconds)+seconds*1.4);
    color+=vec3(.44,.73,.74)*smoothstep(.88,.995,flecks)*smoothstep(.45,.75,hull)*(.17+.37*daylight);
    color+=wake.y*vec3(.59,.78,.73)*(.25+.61*daylight);
    vec2 current=p.xz+vec2(.046*sin(p.z*1.5+seconds),seconds*.116);
    vec3 petal=fallen(water,current,.058+.21*smoothstep(2.,3.6,abs(p.x)));
    float fleckMask=sat(length(petal-water)*6.);
    color=mix(color,petal*(ambient.rgb+.29*sunlight.rgb*shade),fleckMask);
    vec3 underpaint=mix(color,fog(color,p),.42);
    if(style==2&&settings.z>.5)underpaint=mix(underpaint,refl,.57*(1.-fleckMask));
    outColor=vec4(artWater(underpaint,p,n,-d,shade),1.);
    outNormal=vec4(n*.5+.5,.12);
}

