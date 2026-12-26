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
vec3 antialias(vec2 p,out vec2 tangent){
    vec2 d=screen.zw;
    vec3 center=color(p);
    float a=luma(color(p-d)),b=luma(color(p+vec2(d.x,-d.y)));
    float c=luma(color(p+vec2(-d.x,d.y))),e=luma(color(p+d));
    float lo=min(min(a,b),min(c,e)),hi=max(max(a,b),max(c,e));
    tangent=vec2(a+b-c-e,b+e-a-c);
    if(hi-lo<.061)return center;
    vec2 dir=tangent;
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+.083),vec2(-5),vec2(5))*d;
    vec3 filtered=.5*(color(p+dir*.167)+color(p-dir*.167));
    vec3 soft=.5*filtered+.25*(color(p+dir*.5)+color(p-dir*.5));
    float x=luma(soft);
    return mix(center,x<lo||x>hi?filtered:soft,.79);
}
// Directional Kuwahara variant. A five-sample brush is laid on the tangent
// and two parallel rows. Prefer coherent rows near edges without a hard min.
vec3 painter(vec2 p,vec3 center,vec2 tangent,float z,vec4 normals){
    float strength=artParams.y;
    float scale=clamp(screen.y/864.,.79,2.1);
    float skin=strokeTag(normals.a,.64);
    float fine=skin+.66*strokeTag(normals.a,.72)+.61*strokeTag(normals.a,.87);
    float skyOrWater=1.-step(.18,normals.a);
    float falloff=smoothstep(7.,39.,z)*(1.-skyOrWater);
    vec2 sheet=gl_FragCoord.xy/scale;
    vec2 turn=texture(surface,sheet/273.).rg-.5;
    float angle=(.192+3.61*turn.x+1.28*turn.y)*(1.-.759*skyOrWater);
    vec2 dir=vec2(cos(angle),sin(angle));
    float magnitude=length(tangent);
    tangent/=max(.017,magnitude);
    float edge=smoothstep(.058,.377,magnitude);
    if(dot(dir,tangent)<0.)tangent=-tangent;
    dir=normalize(mix(dir,tangent,edge));
    vec2 side=vec2(-dir.y,dir.x);
    float size=(.84+2.37*strength)*scale*(1.-.32*falloff)*(1.-.57*fine);
    vec2 stepUV=screen.zw*size;
    vec2 along=dir*stepUV;
    vec2 across=side*(.737-.38*edge)*stepUV;
    vec2 base=p+(dir*turn.x+side*turn.y)*stepUV*1.396;
    vec3 total=vec3(0.);
    float sum=0.,slope=0.;
    for(int row=-1;row<=1;row++){
        vec2 start=base+across*float(row);
        vec3 mean=vec3(0.);
        float squares=0.;
        for(int x=-2;x<=2;x++){
            vec3 s=color(start+along*float(x));
            mean+=s;
            squares+=dot(s,s);
        }
        mean*=.2;
        float variance=max(0.,squares*.2-dot(mean,mean));
        vec3 diff=mean-center;
        float cost=.0029+variance+(.122+.323*edge)*dot(diff,diff);
        float weight=(row==0?1.3:1.)/cost;
        slope+=float(row)*luma(mean);
        total+=mean*weight;
        sum+=weight;
    }
    vec3 paint=total/sum;
    // Fine ridges sit under the colour. A slight slope picks up the light.
    vec2 clay=mat2(.816,.577,-.577,.816)*sheet/512.;
    float acrossNib=texture(surface,clay*vec2(1.36,6.9)+turn*.13).g-.5;
    float alongNib=texture(surface,clay*vec2(6.3,1.63)+turn.yx*.17).g-.5;
    float striation=mix(acrossNib,alongNib,abs(dot(dir,vec2(.577,.816))));
    float raised=clamp(slope,-.217,.217)*dot(side,vec2(-.466,.885));
    vec3 grain=vec3(.098,.087,.069)*striation+vec3(.209,.18,.149)*raised;
    paint+=grain*(.41+.59*daylight)*(1.-.69*fine);
    paint+=vec3(.039,.026,.009)*turn.x;
    float preserve=.68*fine+.10*edge;
    return mix(center,paint,strength*(1.-preserve));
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

// The broad and narrow pools measure ink, while chroma stays with the
// underlying object. Reserve strokes draw from the same paper as sky and water.
vec3 inkFinish(vec3 c,vec3 glow,float z,vec4 normals){
    float skin=strokeTag(normals.a,.64);
    float cloth=strokeTag(normals.a,.72);
    float figure=skin+cloth;
    float lamp=strokeTag(normals.a,.87);
    float water=strokeTag(normals.a,.12);
    float blank=strokeTag(normals.a,.51);
    float plant=strokeTag(normals.a,.28);
    float wet=artParams.z;
    float dark=1.-daylight;
    float depthFade=smoothstep(7.,35.,z);
    float scale=clamp(screen.y/878.,.78,2.);
    // Reconstruct metre-scale pressure on the wall and timber, independent
    // of the camera's off-axis perspective. Do not restart dabs each frame.
    float solid=(step(.95,normals.a)+blank)*(1.-smoothstep(6.,23.,z));
    vec4 farPoint=invVP*vec4(uv*2.-1.,1.,1.);
    vec3 point=eye+z*(farPoint.xyz-eye*farPoint.w);
    vec2 ground=vec2(dot(point,vec3(1.,.367,.733)),dot(point,vec3(-.487,1.,.664)));
    float mip=max(0.,log2(max(z,.05)*136./screen.y));
    vec2 inkLoad=textureLod(surface,ground*.213,mip).rg-.5;
    vec2 run=textureLod(surface,ground*.41+inkLoad*.139,mip+.58).rg-.5;
    float load=smoothstep(-.164,.218,.69*inkLoad.x+.78*inkLoad.y+.59*run.x+.17*run.y);
    float pressure=solid*load*sat(artParams.x*1.37)*(1.-.28*blank);
    vec3 stroke=borders(uv,z,normals,pressure);
    vec2 sheet=gl_FragCoord.xy/512.;
    vec3 fibers=texture(surface,sheet).rgb-.5;
    vec2 stain=texture(surface,mat2(.94,.49,-.49,.94)*sheet+fibers.rg*.059).rg-.5;
    vec2 bristle=texture(surface,sheet*vec2(.87,4.2)+stain*.17).rg-.5;
    vec2 offset=(fibers.gr*.32+stain*.37+bristle.gr*.36)*scale;
    offset*=mix(.57,2.09,wet)*(1.-.84*skin-.63*cloth);
    offset+=solid*(inkLoad.gr*2.06+run*1.56)*scale;
    vec2 q=uv+offset*screen.zw;
    vec4 wash=texture(inkMap,q+stain*screen.zw*scale*1.68);
    float slope=length(wash.ba);
    vec2 tangent=vec2(-wash.a,wash.b)/max(.062,slope);
    // Pull the wash along a contour. Reflections instead disperse horizontally.
    tangent=mix(tangent,vec2(min(slope*6.,1.),0.),water);
    vec2 drag=screen.zw*scale*tangent*(1.95+2.86*wet+1.43*water);
    float comb=texture(surface,sheet*vec2(5.9,.47)+stain*.135).g-.5;
    float hair=mix(bristle.y,comb,abs(tangent.y));
    vec2 drawn=.5*(texture(inkMap,q+drag).rg+texture(inkMap,q-drag).rg);
    float joint=sat(2.28*slope);
    vec2 side=vec2(tangent.y,-tangent.x);
    q+=screen.zw*side*scale*solid*(load-.41)*1.64;
    vec3 source=mix(c,color(q),.38+.293*solid-.225*figure);
    float density=sat(1.-luma(source));
    float fine=mix(.078,.421,wet)+.106*plant+.038*depthFade;
    fine*=1.-.77*skin-.61*cloth-.47*lamp;
    vec2 wetInk=mix(wash.rg,drawn,.18+.39*joint);
    float area=mix(wetInk.r,wetInk.g,.265+.17*plant);
    float ink=mix(density,area,fine);
    float bleed=max(0.,area-density)*(.24+.528*stain.x);
    float sediment=max(0.,wetInk.r-wetInk.g)*.73;
    ink+=(bleed+sediment)*wet*(1.-.81*figure)*(1.-.61*blank);
    ink+=.213*(1.-ambientOcclusion(z));
    ink-=(ambient.w-1.)*.37;
    // Separate the palest and darkest loads. Leave the midtones open for colour.
    float cluster=.158*smoothstep(.036,.174,ink)+.182*smoothstep(.172,.358,ink)
                 +.278*smoothstep(.363,.636,ink)+.23*smoothstep(.613,.813,ink)
                 +.152*smoothstep(.781,.98,ink);
    ink=mix(ink,cluster,.344);
    float paperTooth=.055*fibers.x+.073*stain.x+.065*hair;
    ink+=paperTooth*(.113+.53*joint+.58*ink)*(1.-.71*figure);
    // A wetter brush keeps material touches but loses the fine dry breaks.
    float dryness=smoothstep(.013,.327,.39*bristle.x+.72*hair+.29*fibers.x);
    float press=sat(.635+.896*stain.x+.66*fibers.g-.587*dryness-.146*stroke.z);
    press*=mix(1.,.157+1.21*load,solid);
    press=mix(press,.63-.14*stroke.z,figure*.8);
    float weight=clamp(artParams.x*1.39,0.,1.92);
    float brushLine=max(stroke.x,stroke.y*(.457-.227*skin));
    // Reserve the strongest contours for the underside of eaves, small
    // joints, and the shadow side of a stone arch. Ease off at lit corners.
    float slopeLight=smoothstep(.19,.79,normals.g);
    float carving=blank*(1.-slopeLight)*(.43+.57*load);
    float nib=weight*press*(1.-.68*ink)*(1.-.12*blank-.34*lamp-.19*figure+.33*carving);
    float crawl=max(0.,wetInk.g-density)*(.164+.384*wet)*joint;
    ink+=nib*(brushLine+crawl*(1.-.71*figure));
    ink-=dryness*(.163*joint+.039*ink)*(1.-.62*wet)*(1.-figure);
    ink-=solid*(1.-load)*joint*(.032+.153*dryness)*(1.-.51*wet);
    ink=sat(ink*mix(.67,1.175,artParams.y));
    vec3 paper=mix(vec3(.996,.979,.933),vec3(.931,.943,.915),dark*.81);
    paper+=.026*fibers.b+.023*fibers.r+.014*bristle.g;
    vec3 lightWash=mix(vec3(.523,.537,.511),vec3(.403,.47,.526),dark);
    vec3 pineBlack=mix(vec3(.055,.075,.069),vec3(.057,.088,.132),dark);
    vec3 paint=mix(paper,lightWash,min(1.,ink*2.035));
    paint=mix(paint,pineBlack,sat((ink-.491)*2.02));
    vec3 tint=source-luma(source);
    float glaze=settings.y*(1.14-.13*ink)*(1.-.29*depthFade);
    glaze*=1.-.67*smoothstep(.578,.973,ink);
    paint+=glaze*tint;
    // Small lamp pools tint nearby paper after dusk, without a hard red mask.
    paint+=vec3(.104,.054,.014)*max(0.,glow.r-glow.g)*lampPower*sunlight.w*settings.y;
    return clamp(paint,vec3(.018),vec3(1.));
}

#include "photo_post.glsl"
void main(){
    vec4 normals=texture(normalMap,uv);
    float z=depth(uv);
    vec3 glow=texture(bloomMap,uv).rgb;
    vec2 tangent;
    vec3 c=antialias(uv,tangent);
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
        outputColor=vec4(inkFinish(c,glow,z,normals),1.);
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
    c*=1.-.19*dot(q,q);
    c+=fibers.b*.008;
    outputColor=vec4(c,1.);
}
