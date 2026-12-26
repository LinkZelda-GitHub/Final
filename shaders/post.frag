#version 410 core
#include "frame.glsl"
in vec2 uv;
out vec4 outputColor;
float depth(vec2 p){
    float d=texture(depthMap,p).r;
    return params.x*params.y/(params.y-d*(params.y-params.x));
}
vec3 color(vec2 p){return texture(colorMap,p).rgb;}
uniform sampler2D inkMap;
float strokeTag(float t,float id){return 1.-step(.02,abs(t-id));}

// In perspective projection the reciprocal depth of a plane is affine on screen.
// Opposing differences cancel on grazing roads, but not across a silhouette.
vec3 borders(vec2 p,float z,vec4 n,float pressure){
    if(z>96.||n.a<.16)return vec3(0.);
    vec2 px=screen.zw;
    vec2 lightDirection=normalize((vp*vec4(key.xyz,0.)).xy+1.e-5);
    float focus=1.-smoothstep(5.,42.,z);
    float radius=clamp(screen.y/870.,.82,1.89)*(.63+.72*artParams.x);
    float width=smoothstep(.91,1.98,radius)*mix(.33,.93,focus);
    float wide=smoothstep(1.91,3.06,radius)*mix(.17,.77,focus);
    width=max(width,pressure*.89);
    wide=max(wide,pressure*pressure*.48*smoothstep(.43,1.37,artParams.x));
    float center=texture(depthMap,p).r;
    float slope=z*(1./params.x-1./params.y);
    float contour=0.,crease=0.,rim=0.;
    const vec2 axes[4]=vec2[4](vec2(1.,0.),vec2(0.,1.),vec2(1.),vec2(-1.,1.));
    for(int axis=0;axis<4;axis++){
        vec2 along=axes[axis];
        vec2 d=along*px;
        float za=(texture(depthMap,p+d).r-center)*slope;
        float zb=(texture(depthMap,p-d).r-center)*slope;
        float stroke=smoothstep(.014,.097,za+zb);
        float weight=axis<2?.443:.284;
        if(axis<2){
            vec4 a=texture(normalMap,p+d),b=texture(normalMap,p-d);
            float inner=max(length(a.rgb-n.rgb)*a.a,length(b.rgb-n.rgb)*b.a);
            crease+=smoothstep(.267,.613,inner*n.a)*.572;
            if(width>.013){
                vec2 span=d*2.;
                float curvature=(texture(depthMap,p+span).r+texture(depthMap,p-span).r-2.*center)*slope;
                stroke=max(stroke,width*smoothstep(.038,.177,curvature));
                if(wide>.014){
                    span=d*3.;
                    curvature=(texture(depthMap,p+span).r+texture(depthMap,p-span).r-2.*center)*slope;
                    stroke=max(stroke,wide*smoothstep(.066,.201,curvature));
                }
            }
        }
        float facing=dot(along,lightDirection)*sign(za-zb);
        rim+=stroke*weight*smoothstep(.033,.84,facing);
        contour+=stroke*weight;
    }
    float reliable=mix(.092,1.,smoothstep(.19,.74,n.a));
    float taper=exp(-max(0.,z-4.)*mix(.018,.057,artParams.w));
    return vec3(sat(contour)*reliable,sat(crease),sat(rim)*reliable)*taper;
}
// Small-scale contact darkening, with a range check to avoid far silhouettes.
float ambientOcclusion(float z){
    if(extra.x<.5||z>41.)return 1.;
    float sum=0.;
    float r=clamp(.086*screen.y/z,2.,21.);
    for(int i=0;i<8;i++){
        float a=2.4*i;
        vec2 offset=vec2(cos(a),sin(a))*screen.zw*r*(.38+i*.085);
        float delta=z-depth(uv+offset);
        sum+=smoothstep(.018,.117,delta)*(1.-smoothstep(.12,.76,delta));
    }
    return 1.-sum*.042;
}
#include "edge_aa.glsl"
// Impasto is already on the surfaces. Reinforce the thinnest silhouette
// in blue or earth pigment without averaging the colours on its two sides.
vec3 painter(vec2 p,vec3 center,vec2 tangent,float z,vec4 normals){
    float distanceFade=1.-smoothstep(9.,43.,z);
    float leaf=strokeTag(normals.a,.28);
    float face=strokeTag(normals.a,.64);
    float figure=face+.68*strokeTag(normals.a,.72);
    vec2 x=vec2(screen.z,0.),y=vec2(0.,screen.w);
    float d=texture(depthMap,p).r;
    vec2 a=vec2(texture(depthMap,p+x).r,texture(depthMap,p+y).r);
    vec2 b=vec2(texture(depthMap,p-x).r,texture(depthMap,p-y).r);
    vec2 jump=(a+b-2.*d)*z*(1./params.x-1./params.y);
    float rim=smoothstep(.02,.237,max(jump.x,jump.y));
    float edge=length(tangent);
    float channel=smoothstep(.238,.759,edge);
    float thin=max(.18*channel,.97*rim)*(.63+.37*distanceFade);
    thin*=mix(.38,1.,step(.16,normals.a))*(1.-.692*leaf-.493*figure);
    vec3 stroke=mix(vec3(.016,.047,.127),vec3(.173,.061,.036),sat(.4+center.r-center.b));
    vec3 paint=mix(center,stroke,thin*.67);
    // Soft highlights stop at the boundary of the painted object.
    float strength=artParams.y;
    paint+=vec3(.028,.034,.041)*channel*(1.-thin);
    return mix(center,paint,strength);
}
vec3 compress(vec3 c){
    // Keep mid-tones unchanged and roll bright sky and lanterns into white.
    return min(c,vec3(.8))+.2*(1.-exp(-max(c-.8,0.)*5.));
}
float sunlightShafts(){
    if(daylight<.14||sun.y<.01||overcast>.77)return 0.;
    vec4 clip=vp*vec4(sun.xyz,0.);
    if(clip.w<=0.)return 0.;
    vec2 source=clip.xy/clip.w*.5+.5;
    float frameFade=1.-smoothstep(.42,.56,max(abs(source.x-.5),abs(source.y-.5)));
    vec2 d=source-uv;
    float radius=length(d*vec2(screen.x/screen.y,1.));
    if(frameFade<=0.||radius>.82)return 0.;
    float illumination=0.;
    float jitter=hash(gl_FragCoord.xy);
    for(int i=0;i<14;i++){
        float t=(float(i)+jitter)/14.;
        float z=textureLod(depthMap,uv+d*t*.936,0.).r;
        illumination+=smoothstep(.9996,.99999,z)*(.68+.55*t);
    }
    return illumination/14.*frameFade*exp(-3.36*radius)*daylight*(1.-overcast);
}
// A thin interior line inherits a local reflected hue. Sun-facing contours
// taper into the rim light, while folds are quieter than the outer silhouette.
vec3 celFinish(vec3 c,vec3 glow,float z,vec4 normals,vec3 stroke){
    float bloom=sunlight.w;
    float contact=ambientOcclusion(z);
    vec3 paint=c*mix(vec3(contact),vec3(contact*.88+.12),vec3(.0,.23,.69));
    float strength=artParams.y*(1.85-.85*artParams.y);
    float night=1.-daylight;
    float y=luma(paint);
    vec3 graded=mix(vec3(y),paint,1.013);
    graded+=vec3(.009,.023,.046)*night*strength;
    float fill=1.-smoothstep(.06,.64,y);
    graded+=vec3(.023,.021,.062)*fill*strength*daylight;
    graded+=vec3(.025,.018,.006)*(1.-fill)*strength*daylight;
    float character=strokeTag(normals.a,.72)+strokeTag(normals.a,.64);
    float lantern=strokeTag(normals.a,.87);
    float rim=stroke.z*(.82-.43*overcast)*daylight;
    float crease=stroke.y*(.47-.16*character);
    float coverage=max(stroke.x,crease)*(.94-.16*lantern);
    float weight=min(1.,artParams.x*1.43);
    vec3 ink=vec3(.057,.049,.109)+.169*min(vec3(1.),graded);
    vec3 warm=vec3(.477,.229,.152)+graded*.28;
    ink=mix(ink,warm,rim*.71);
    graded=mix(graded,ink,coverage*weight*strength*(1.-.23*rim));
    graded+=glow*bloom*mix(.149,.273,night);
    graded+=vec3(1.,.756,.425)*sunlightShafts()*(.163+.179*warmth)*bloom;
    return compress(max(vec3(0.),graded*ambient.w));
}

#include "ink_finish.glsl"
#define MIST_POST
#include "mist.glsl"
#include "photo_post.glsl"
void main(){
    vec4 normals=texture(normalMap,uv);
    float z=depth(uv);
    vec3 glow=texture(bloomMap,uv).rgb;
    vec2 tangent;
    vec3 c;
    if(style==2&&debugMode==0)c=color(uv);
    else c=antialias(uv,.061,.79,tangent);
    if(debugMode!=0){
        if(debugMode==1)c=vec3(1.-exp(-z*.046));
        if(debugMode==2)c=normals.rgb;
        if(debugMode==3)c=vec3(texture(rawShadow,uv).r);
        if(debugMode==4){
            vec3 stroke=borders(uv,z,normals,0.);
            c=vec3(max(stroke.x,stroke.y*.63));
        }
        if(debugMode==5)c=texture(reflectionMap,uv).rgb;
        if(debugMode==6)c=glow;
        outputColor=vec4(c,1);return;
    }
    if(style==0){
        if(extra.w>.5)c=mix(c,color(uv),.67);
        outputColor=vec4(photoPost(uv,c,glow,z),1.);return;
    }
    if(style==2){
        outputColor=vec4(riverMist(inkFinish(c,glow,z,normals),uv,z),1.);
        return;
    }
    vec3 fibers=texture(surface,gl_FragCoord.xy/512.).rgb-.5;
    if(style==1){
        c=celFinish(c,glow,z,normals,borders(uv,z,normals,0.));
    }else{
        c=painter(uv,c,tangent,z,normals);
        c+=artParams.y*(fibers.b*.017+fibers.r*.026);
        c*=ambientOcclusion(z);
        c+=glow*sunlight.w*mix(.29,.18,daylight);
        c+=vec3(1.,.742,.39)*sunlightShafts()*(.136+.149*warmth)*sunlight.w;
        c=compress(max(vec3(0),c*ambient.w));
    }
    vec2 q=uv-.5;
    c=riverMist(c,uv,z);
    c*=1.-.19*dot(q,q);
    c+=fibers.b*.008;
    outputColor=vec4(c,1.);
}
