#version 410 core
#include "frame.glsl"
layout(location=0)in vec4 locationSize;
layout(location=1)in vec3 hook;
uniform int weather;
uniform sampler3D skyTransfer;
out vec2 st;
flat out vec4 tint;
flat out int type;
const vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
void main(){
    st=corners[gl_VertexID];
    vec2 q=st;
    vec3 p;
    float size;
    if(weather==3){
        // Each droplet is a stretched point following a ballistic arc.
        // The first group belongs to the impact site, not the moving body.
        float id=float(gl_InstanceID);
        vec3 h=vec3(hash(vec2(id,51)),hash(vec2(id,235)),hash(vec2(id,171)));
        float age,energy,angle;
        vec2 travel;
        float lift;
        if(id<108.){
            energy=(.42+.58*swimState.y)*step(.021,waterImpact.w);
            angle=2.39996*id+.26*h.x;
            vec2 dir=vec2(cos(angle),sin(angle));
            p=waterImpact.xyz;
            p.xz+=dir*(.108+.157*h.x);
            age=1.-waterImpact.w-h.z*.077;
            travel=dir*(.47+1.42*h.z)*energy;
            lift=energy*(1.36+2.29*h.x);
        }else{
            vec2 f=swimMotion.xy;
            float side=id<132.?1.:-1.;
            vec2 r=side*vec2(-f.y,f.x);
            energy=(.32+.41*swimWater.w+.31*swimWater.z)*smoothstep(.07,1.47,swimMotion.z);
            angle=h.x*2.3;
            age=fract(swimMotion.w-.195-.158*h.y);
            if(swimWater.z<.45)age=fract(2.*swimMotion.w-.28-.139*h.y);
            p=vec3(playerInfo.x,swimWater.x,playerInfo.z);
            p.xz+=r*(.15+.23*swimWater.z)+f*(.16+.154*swimWater.z);
            travel=(r*(.6+h.z)-f*(.13+.64*swimMotion.z))*energy;
            lift=(.94+2.21*h.y)*energy;
        }
        p.y+=age*(lift-4.905*age);
        p.xz+=age*travel;
        type=6;
        if(age<0.||p.y<swimWater.x+.003||energy<.09||distance(eye,p)<.28){
            gl_Position=vec4(2.,2.,2.,1.);tint=vec4(0.);return;
        }
        size=(.004+.012*h.y)*(.71+.51*energy);
        // Stretch the highlight along the projected flight path.
        vec3 velocity=vec3(travel.x,lift-9.81*age,travel.y);
        vec2 screenV=(vp*vec4(velocity,0.)).xy*vec2(screen.x/screen.y,1.);
        vec2 along=length(screenV)>.001?normalize(screenV):vec2(0,1);
        q=vec2(along.y,-along.x)*q.x+along*q.y*(1.+.54*length(screenV));
        tint=vec4(mix(vec3(.31,.39,.41),vec3(.79,.91,.93),daylight),(.38+.39*h.x)*energy);
    }else if(weather==2){
        float id=float(gl_InstanceID);
        vec3 seed=vec3(hash(vec2(id,89)),hash(vec2(id,383)),hash(vec2(id,41)));
        float speed=8.3+seed.z*4.2;
        vec3 u=seed*vec3(26.,12.,26.);
        u.y-=seconds*speed;
        u.xz+=flow.zw*(1.25+seed.y*.53);
        p=mod(u-eye,vec3(26,12,26))-vec3(13,6,13)+eye;
        float dist=distance(eye,p);
        float cover=max(0.,topAt(p.xz));
        vec3 fall=vec3(flow.x*wind*1.5,-speed,flow.y*wind*1.5);
        float strength=(1.-smoothstep(8.,13.,dist))*smoothstep(.38,2.,dist);
        float streak=(.0075+.013*rain)*(.72+.47*seed.x);
        if(style==0)streak*=.56;
        p+=fall*st.y*streak;
        type=5;
        if(p.y<cover-.24||strength<=0.){
            gl_Position=vec4(2,2,2,1);tint=vec4(0);return;
        }
        p.y=max(p.y,cover+.004);
        vec4 clip=vp*vec4(p,1.);
        vec2 dir=normalize((vp*vec4(fall,0.)).xy+vec2(1e-5));
        clip.xy+=st.x*vec2(dir.y,-dir.x)*screen.zw*max(1.9*clip.w,2.8);
        gl_Position=clip;
        vec3 drizzle=mix(vec3(.55,.74,.95),vec3(.816,.915,.96),daylight);
        tint=vec4(drizzle,strength*(.175+.173*rain)*(.5+.5*seed.y));
        if(style==0){
            float lamp=textureLod(irradiance,probeUV(p),0.).r;
            tint.rgb=mix(vec3(.105,.154,.198),vec3(.72,.78,.85),daylight)
                     +vec3(.66,.31,.081)*lampPower*lamp;
            tint.a*=.57;
        }
        return;
    }else if(weather==0){
        p=swing(locationSize.xyz,hook);
        if(hook.y==-2.)p.y+=(.021+.011*wind)*sin(1.7*seconds+.74*p.x+.33*p.z);
        p+=normalize(eye-p)*(.24*locationSize.w);
        type=0;
        size=1.42*locationSize.w;
        tint=vec4(1.,.295,.068,(.031+.32*lampPower)*(.962+.038*sin(3.34*seconds+2.*p.x+p.z)));
        if(style==0)tint.a*=.41;
        if(passID==2&&climate.w>.0001){
            float t=sat((p.y-extra.y)/max(.001,p.y-eye.y));
            tint.a*=exp(-.064*climate.w*t*distance(p,eye));
        }
    }else{
        float id=float(gl_InstanceID);
        vec3 h=vec3(hash(vec2(id,23)),hash(vec2(id,61)),hash(vec2(id,99)));
        float chance=hash(vec2(id,1531));
        type=chance<season.x?1:chance<season.x+season.y?2:chance<1.-season.w?3:4;
        float t=seconds*(.69+.42*h.x);
        vec3 u=h*vec3(35.,14.,35.);
        u.xz+=flow.zw*(.45+.23*h.x)+wind*vec2(sin(t*.93+h.z*48.)*.69,cos(t*.81+h.y*29.)*.73);
        u.y-=t*(type==4?1.32:type==2?.09:.86);
        p=mod(u-eye,vec3(35,14,35))-vec3(17.5,7,17.5)+eye;
        float dist=distance(eye,p);
        float opacity=(1.-smoothstep(11.,17.2,dist))*smoothstep(.64,2.3,dist);
        if(type!=4&&id>970.)opacity=0.;
        opacity*=1.-smoothstep(.01,.55,rain);
        if(type==4&&p.y<topAt(p.xz))opacity=0.;
        if(type==2){
            p.y=1.6+1.47*sin(h.y*80.+t*.67);
            tint=vec4(1.61,1.57,.49,opacity*lampPower*(.61+.39*sin(id+t*2.1)));
            size=.064+.081*h.x;
        }else if(type==4){
            tint=vec4(.94,.982,1.,opacity*.86);
            size=.014+.026*h.z;
        }else{
            vec3 c=type==3?vec3(1.,.44,.095):vec3(1.,.728,.816);
            tint=vec4(c*(ambient.rgb+.48),opacity);
            float a=t*1.78+98.*h.z;
            q=mat2(cos(a),-sin(a),sin(a),cos(a))*vec2(q.x*.64,q.y*(.67+.29*sin(t*2.4)));
            size=.029+.043*h.y;
        }
    }
    // Falling petals and summer fireflies can drift below an outdoor canopy.
    // Cull them in covered, enclosed rooms on both storeys. Sample the final
    // firefly position, since its low flight differs from the particle seed.
    if(weather==1&&type!=4&&tint.a>.001&&((abs(p.x)>6.65&&p.y<10.)||abs(p.z)>50.)){
        float cover=smoothstep(.04,.35,topAt(p.xz)-p.y);
        vec3 uvw=probeUV(p).xzy;
        float skyFraction=textureLod(skyTransfer,uvw,0.).w;
        vec2 room=textureLod(groundMap,p.xz/vec2(70.4,134.4)+.5,0.).ba;
        float indoors=smoothstep(.05,.41,room.x)*smoothstep(-.04,.14,14.*room.y-p.y);
        float screened=cover*(1.-smoothstep(.12,.318,skyFraction));
        tint.a*=1.-max(indoors,screened);
    }
    vec4 clip=vp*vec4(p,1.);
    if(style==0&&weather==1){
        tint.a*=type==2?.52:.76;
        size*=.73;
    }
    if(style==2&&weather==1){
        if(type==1)tint.rgb=vec3(.966,.602,.637);
        if(type==2)tint.rgb=vec3(1.18,1.05,.521);
        if(type==3)tint.rgb=vec3(.887,.462,.137);
        tint.a*=type==4?.89:.68;
        size*=.78;
    }
    float projection=1./tan(radians(params.w)*.5);
    clip.xy+=q*size*projection*vec2(screen.y/screen.x,1.);
    if(tint.a<=.001)clip=vec4(-2,-2,-2,1);
    gl_Position=clip;
}

