#version 410 core
#include "frame.glsl"
#include "mist.glsl"
#include "materials.glsl"
#ifdef INK_SPRIG
#define kind Sprigs
#elif defined(ACTOR_PASS)
#include "submerged.glsl"
#define kind (-2)
#endif
#include "shading.glsl"
#include "footprints.glsl"
#define SURFACE_PASS
#include "art.glsl"
in vec3 worldPos,N;
in vec2 tex;
in vec3 color;
flat in int mat;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;

float line(float t,float r){
    float a=max(fwidth(t)*.55,.003);
    return (1.-smoothstep(r-a,r+a,abs(fract(t+.5)-.5)))*(1.-smoothstep(.22,.56,a));
}
#include "koi.glsl"
#include "swimmer.glsl"
#include "spring.glsl"
#include "woodland.glsl"
#include "craft.glsl"
vec3 plants(vec3 albedo,float shade){
    vec3 spring=albedo;
    vec3 summer=mat==Blossom?vec3(.376,.639,.272)*albedo.r:albedo*vec3(.75,.98,.97);
    vec3 fall=mix(vec3(.90,.34,.097),vec3(1.,.72,.13),smoothstep(.27,.69,shade));
    if(mat==Willow||mat==Foliage||mat==Grass)fall=mix(fall,albedo,.54);
    vec3 winter=mix(vec3(.36,.435,.46),vec3(.89,.94,.95),smoothstep(.24,.57,shade));
    return spring*season.x+summer*season.y+fall*season.z+winter*season.w;
}
#ifdef INK_SPRIG
#include "ink_foliage.glsl"
#endif
#include "sightline.glsl"
void main(){
    vec3 p=worldPos,n=normalize(N),base=color;
    vec3 v=normalize(eye-p);
    float dist=distance(eye,p);
    if(passID==3){
        outColor=vec4(.108,.099,.14,1);
        outNormal=vec4(n*.5+.5,1);
        return;
    }
#ifdef INK_SPRIG
    // Distant pines retain their porous silhouettes. The remaining
    // sprig instances are exclusively leaves, blossom and willow.
    if(mat==Pine){
        if(passID==0&&viewParams.z>.5&&(dist<.75||veilForeground(true)))discard;
        if(texture(surface,tex,-1.15).a<.43)discard;
        if(dot(n,v)<0.)n=-n;
        if(n.y<0.)n=-n;
        outColor=vec4(reflectedMist(washHill(p,n,dist,true),p),1.);
        outNormal=vec4(n*.5+.5,.21);
        return;
    }
    const bool plant=true;
#else
    bool plant=mat==Blossom||mat==Leaves||mat==Willow||mat==Foliage||mat==Grass;
#endif
    if(passID==0&&viewParams.z>.5){
        if((plant||mat==Pine)&&dist<.75)discard;
        bool fallingWater=mat==Spring&&veilCurtain(n.y,p.y);
        if((plant||mat==Pine||mat==Bark||fallingWater)&&veilForeground(mat==Pine))discard;
    }
    vec2 uv=abs(n.y)>.65?p.xz:vec2(abs(n.x)>abs(n.z)?p.z:p.x,p.y);
    vec3 grain=texture(surface,uv*.235).rgb;
    float tint=grain.r-.5;
    float glow=0.,gloss=.025, shade=1.,edge=1.;
    float interior=smoothstep(.04,.39,roomLight(p,n));
    vec3 emission=vec3(0);
#ifdef INK_SPRIG
    vec3 tip=leafMark(tex,n,mat);
    shade=.91+.179*tip.y;
#else
    if(kind==Sprigs){
        float leaf=texture(surface,tex,-1.15).a;
        if(leaf<.43)discard;
        shade=.59+.54*leaf;
    }
#endif
    if(mat==Foliage){
        float across=tex.x*2.-1.+.069*sin(tex.y*17.);
        float side=abs(across);
        float row=tex.y*13.+(across>0.?.5:0.)-.74*side;
        float blade=abs(fract(row)-.5);
        float width=.235*sqrt(max(.0,1.-pow(abs(side*2.-.94),2.)));
        if(side>.046&&(side>.97||blade>width))discard;
        shade*=(1.-tex.y*.16)*(.78+.32*hash(vec2(floor(row),sign(across))));
        n=normalize(n+vec3(.3,.82,0));
    }
    if(!plant&&dot(n,v)<0.)n=-n;
    if(plant){
        float c=.53+.34*n.y+.81*tint+.1*(grain.g-.5);
        base=plants(color,c);
        shade*=mix(.79,1.07,smoothstep(.31,.63,c));
        shade*=1.+tint*.24;
        if(kind==Tuft)shade*=mix(.48,1.22,tex.y);
        edge=.28;
    }else if(kind==-2){
        edge=mat==ActorSkin?.64:.72;
        gloss=mat==ActorHair?.068:mat==Gold?.37:mat==ActorPlate?.285:
              (mat==ActorLeather||mat==ActorBoot)?.085:.017;
        if(mat==ActorSkin)shade*=1.05;
        else{
            float soaked=swimState.w*(1.-smoothstep(-.1,.12,p.y-playerInfo.y-swimState.x));
            base*=1.-.121*soaked;
            gloss+=.069*soaked;
        }
    }else if(mat==ArtGlass){
        vec3 skyLight=mix(horizon.rgb,sky.rgb,sat(reflect(-v,n).y));
        base=mix(base,skyLight,.12+.24*pow(1.-sat(dot(n,v)),3.));
        emission=color*vec3(1.,.80,.55)*lampPower*(.97+.25*tint);
        glow=.38;
        gloss=.36;
    }else if(mat==Sign){
        float alpha=texture(brush,tex/8.).r;
        if(alpha<.41)discard;
        emission=base*.38*lampPower;
    }else if(mat==Tablet){
        vec3 cut=inscription(tex);
        base=mix(base*(1.+.38*tint),vec3(.18,.11,.091),sat(cut.x*1.49));
        n=normalize(n+vec3(.76*cut.y*sign(n.z),.76*cut.z,0.));
        shade*=1.-.45*cut.x;
    }else if(mat==Tile){
        vec2 t=tex*vec2(5.65,3.9);
        float ridge=cos(t.x*6.2831853);
        float antialias=1.-smoothstep(.23,.86,fwidth(t.x));
        float pipe=smoothstep(.5,.81,ridge)*antialias;
        shade=.92+.17*pipe+.12*sin(t.x*6.283)*antialias;
        shade+=.08*line(t.x+.07,.04)-.21*line(t.y,.069);
        shade+=.32*tint+.085*grain.g;
        gloss=.116;
    }else if(mat==Window){
        // Interlocking wooden screens and warm paper panels.
        vec2 t=tex*vec2(8,5);
        float frame=max(line(t.x,.059),line(t.y,.046));
        vec2 f=abs(fract(t*.5)-.5);
        float pattern=max(line((f.x+f.y)*1.85+.41,.047),frame);
        float rim=max(abs(tex.x-.5),abs(tex.y-.5));
        float light=(1.-.54*smoothstep(.22,.54,rim))*mix(.83,1.08,grain.r);
        base=mix(color*mix(.42,.64,lampPower),vec3(.27,.145,.105),pattern);
        emission=color*light*(.14+1.09*lampPower)*(1.-pattern)*vec3(1.,.85,.56);
        glow=.68;
    }else if(mat==Lantern){
        edge=.87;
        float r=sin(tex.y*3.14159);
        float ribs=.2*line(tex.y*16.,.088)+.092*line(tex.x*12.,.055);
        float motif=line(tex.y*2.+.61,.034)+line(tex.y*2.-.61,.034);
        float band=sat(motif);
        vec3 lacquer=mix(color,vec3(1.,.8,.26),band*.85);
        vec3 printMask=paperMark(tex,dist);
        float amber=smoothstep(.34,.56,color.g);
        lacquer=mix(lacquer,mix(vec3(1.,.665,.217),vec3(1.,.931,.724),amber),printMask.x*.84);
        lacquer=mix(lacquer,vec3(.44,.044,.023),printMask.y);
        lacquer=mix(lacquer,mix(vec3(1.,.79,.27),vec3(.716,.163,.074),amber),printMask.z*.85);
        base=lacquer;
        float heart=pow(sat(r*max(dot(n,v),0.)+.01),2.);
        emission=(.19+1.31*max(lampPower,.29*interior))*(lacquer*(.32+.45*r)+vec3(.58,.364,.107)*heart*.85);
        emission*=(1.-ribs)*vec3(1.,.93,.85);
        emission*=1.-.62*printMask.y;
        shade*=1.-ribs;
        glow=1.;
    }else if(mat==Glow){
        edge=.87;
        emission=color*(.39+1.41*lampPower);
        if(kind==-1)emission*=(1.-.63*tex.y)*(.84+.93*abs(tex.x-.5));
        glow=1.;
    }else if(mat==Canopy){
        shade=oiledMat(tex).x*(.9+.16*grain.r);
        gloss=.075+.19*wetness;
    }else if(mat==Wood||mat==Bark||mat==Blind){
        vec2 q=uv*vec2(.14,.86);
        if(mat==Bark||abs(n.y)<.34&&fwidth(tex.y)<fwidth(tex.x))q=q.yx*vec2(.87,2.1);
        float grainLine=texture(surface,q+.087*tint).g;
        shade=.93+.19*grainLine+.32*tint;
        if(mat==Blind)shade*=1.-.26*line(p.y*23.+p.z*.54,.18);
        gloss=.04;
    }else if(mat==Bricks||mat==Paving||mat==BlueBrick){
        bool road=mat==Paving;
        vec2 tile=uv*(road?vec2(1.1,1.84):vec2(1.34,3.28));
        if(mat==BlueBrick)tile=uv*vec2(3.92,13.33);
        tile+=.041*(grain.rg-.5);
        tile.x+=mod(floor(tile.y),2.)*.5;
        vec2 f=fract(tile);
        vec2 r=min(f,1.-f)*vec2(1.,road?.58:.42);
        float groove=min(r.x,r.y);
        float a=clamp(length(fwidth(uv))*.58,.003,.1);
        float mortar=1.-smoothstep(.009-a,.013+a,groove);
        float block=hash(floor(tile));
        shade=(.85+.22*block+.29*tint+.11*grain.g)*(1.-.35*mortar);
        shade+=.14*(1.-smoothstep(.016,.034,groove))*(1.-mortar);
        base=mix(base,base*vec3(.88,.96,1.04),smoothstep(.42,.68,grain.r));
        if(road){
            float curb=abs(abs(p.x)-4.17);
            float rim=1.-smoothstep(.05,.61,curb);
            shade*=1.-.117*rim;
            float stains=smoothstep(.55,.72,grain.r+.27*(grain.g-.5));
            base=mix(base,vec3(.364,.481,.321),stains*(.46*rim+.16*mortar));
            float drift=mix(.22,.88,rim)+tint*.66;
            base=fallen(base,p.xz,sat(drift));
        }else{
            base=mix(base,vec3(.19,.31,.235),1.-smoothstep(.03,.4,p.y+.49*tint));
            shade*=.68+.32*smoothstep(0.,.83,p.y);
        }
        gloss=road?.093:.027;
    }else if(mat==Plaster){
        float patina=texture(surface,uv*vec2(.64,.09)).r;
        shade=.963+.13*tint+.069*patina-.21*smoothstep(.58,.77,patina);
        shade*=.95+.05*cos(uv.y*1.9);
    }else if(mat==Hill||mat==Pine){
        shade=.91+.43*tint;
        base=mix(base,base*vec3(1.32,.91,.77),season.z);
        if(mat==Pine){
            shade*=.796+.623*crownTips(p,tex);
            n=normalize(n+.48*(grain-.5));
        }
        if(n.y<0.)n=-n;
        edge=.21;
    }else if(mat==Bamboo){
        shade=.86+.18*grain.r+.16*line(p.y*2.33,.054);
    }else if(mat==Crag||mat==Hillside){
        base=mix(base,vec3(.357,.471,.219),smoothstep(.28,.84,n.y+.83*tint));
        if(mat==Hillside)base=mix(vec3(.323,.31,.274),base,smoothstep(.28,.82,n.y+tint+.1));
        shade=.86+.29*tint+.13*grain.g;
    }else if(mat==Spring){
        vec3 stream=springFlow(tex,1.-abs(n.y),color.r);
        if(tex.y<2.)disturbSpring(p,abs(n.y),stream);
        n=normalize(n+vec3(stream.x*n.y,-stream.x*n.x,stream.y));
        base=mix(vec3(.213,.506,.48),vec3(.817,.938,.922),stream.z);
        base=mix(base,sky.rgb,.067+.41*pow(1.-sat(dot(n,v)),3.));
        gloss=.33;
        emission=base*.17;
        edge=.16;
    }else if(mat==Pool){
        vec2 q=p.xz-vec2(15.33,-6.45);
        vec2 wave=texture(surface,q*.108+seconds*.007).rg-.5;
        vec2 wakeSlope=vec2(0.);
        vec2 koiWake=swimmerWater(p,wave.y,wakeSlope);
        wave+=4.27*wakeSlope;
        base=vec3(.084,.355,.344)+.099*wave.x;
        for(int i=0;i<4;i++)koi(q+.043*wave,float(i),base);
        float shimmer=texture(surface,q*vec2(.12,.33)-.017*seconds).r;
        base+=vec3(.11,.166,.181)*smoothstep(.5,.65,shimmer);
        vec3 reflected=sky.rgb;
        if(passID==0&&reflectParams.w>.5)
            reflected=texture(pondMap,gl_FragCoord.xy*screen.zw+.026*wave).rgb;
        base=mix(base,reflected,.086+.34*pow(1.-sat(n.y*v.y),2.));
        base=base*(1.-.42*koiWake.x)+vec3(.55,.71,.72)*koiWake.y;
        emission=base*.28;
        gloss=.26;
    }else if(mat==Petal||mat==WaterPlant){
        if(season.w>.65)discard;
        shade=.89+grain.g*.21;
        gloss=.14;
    }else if(mat==Rock||mat==Trim){
        shade=.94+.23*tint+.1*grain.g;
    }else if(mat==Porcelain){
        base=potDesign(color,tex);
        gloss=.29;
    }else if(mat==Peel){
        shade=.73+.32*smoothstep(.03,.36,min(tex.y,1.-tex.y));
        gloss=.23;
    }else if(mat==Wicker){
        shade=basketWeft(tex);
    }else if(mat==Lacquer||mat==Gold||mat==Satin||mat==Metal){
        gloss=mat==Gold?.45:.17;
    }else if(mat==SilkFringe){
        shade=.93+.12*sin(tex.x*13.36);
        emission=color*vec3(.43,.3,.15)*lampPower*(1.-tex.y*.57);
        edge=.59;
    }else if(mat==Cloth){
        shade=.955+.074*sin(uv.x*31.)+.071*grain.r;
    }
    if(season.w>.001&&kind!=-2&&mat!=Lantern&&mat!=Glow&&mat!=Window&&mat!=Sign&&mat!=ArtGlass&&mat!=Spring){
        float coverage=smoothstep(.24,.63,n.y+.38*tint+.1*grain.g)*(1.-interior);
        if(mat==Paving)coverage*=.87+.12*grain.r;
        if(mat==Gold||mat==Lacquer||mat==Satin)coverage*=.08;
        if(mat==Wood)coverage*=.44;
        if(mat==Paving||mat==Rock||mat==Tile){
            if(topAt(p.xz)>p.y+.45)coverage*=.19;
            else if(n.y>.69)coverage*=1.-.65*compressedSnow(p,dist);
        }else if(mat==Wood&&n.y>.69&&topAt(p.xz)<p.y+.45){
            coverage*=1.-.65*compressedSnow(p,dist);
        }
        base=mix(base,vec3(.91,.953,.98),season.w*coverage*(1.-.77*wetness));
    }
    float lambert=dot(n,key.xyz);
    float light=visibility(p,n);
    float facing=max(lambert,0.);
    if(plant)facing=.26+.74*abs(lambert);
    float toon=.14*smoothstep(-.12,.11,lambert)+.49*smoothstep(.12,.22,facing)+
               .33*smoothstep(.63,.73,facing);
    float diffuse=mix(facing,toon,style==1?.79:style==2?.62:.0)*light;
    float hemi=.795+.196*n.y;
    float spec=pow(max(dot(n,normalize(v+key.xyz)),0.),mat==Paving?15.:38.);
    float ao=1.-.17*(1.-smoothstep(.01,.37,abs(p.y-1.)))*(1.-sat(n.y));
    if(p.y<1.95&&p.y>.6){
        float proximity=texture(groundMap,p.xz/vec2(70.4,134.4)+.5).r;
        float contact=(mat==Paving||mat==Rock)?.64:.36;
        ao*=1.-contact*proximity*(1.-smoothstep(.0,.56,abs(p.y-1.)))*extra.x;
    }
    if(kind!=-2)ao*=footContact(p,n);
    float local=localLight(p);
    if(kind!=-2)local*=lampVisibility(p,n,local);
    local*=.051+.93*max(lampPower,.135*interior);
    local=1.04*(1.-exp(-local*.96));
    if(mat==Window||mat==Lantern||mat==Glow||mat==ArtGlass)local*=.04;
    if(plant)local*=.62;
    vec3 fill=ambient.rgb*hemi*ao;
    fill+=vec3(.045,.064,.07)*(1.-daylight);
    fill+=vec3(.08,.043,.025)*(1.-sat(n.y))*daylight;
    vec3 c=base*shade*(fill+sunlight.rgb*diffuse);
    c+=light*sunlight.rgb*gloss*spec;
    c+=local*vec3(1.,.442,.121)*(.65*base+.252)*ao;
    c+=emission;
    float rim=pow(1.-abs(dot(n,v)),3.)*max(0.,dot(-v,key.xyz));
    if(style==1)c+=rim*sunlight.rgb*(plant?.29:.14)*light;
    if(plant)c+=sunlight.rgb*base*.095*max(0.,dot(-v,key.xyz));
    if(mat==Paving||mat==Rock)c+=sky.rgb*gloss*.23*pow(1.-abs(dot(v,n)),2.);
    if(wetness>.001&&passID==0&&n.y>.53&&(mat==Paving||mat==Tile||mat==Rock||mat==Wood)){
        float exposed=1.-smoothstep(.15,.71,topAt(p.xz)-p.y);
        float wet=wetness*mix(.21,1.,exposed)*(1.-interior);
        c*=1.-.23*wet;
        if(abs(p.y-1.)<.045){
            float patchiness=smoothstep(.24,.61,grain.r+.27*(grain.g-.5));
            vec3 rings=rainRings(p.xz*2.51)*exposed*(1.-smoothstep(9.,24.,dist));
            if(mat!=Wood)rings+=bootRings(p,dist)*exposed*smoothstep(.01,.32,wet*patchiness);
            vec2 q=gl_FragCoord.xy*screen.zw+.009*vec2(tint,grain.g-.5)+rings.xy*.031;
            vec3 mirror=extra.z>.5?texture(puddleMap,q).rgb:sky.rgb*.91;
            float strength=.11+.48*pow(1.-abs(dot(n,v)),1.84);
            c=mix(c,mirror,wet*(.21+.79*patchiness)*strength);
            c+=vec3(.57,.72,.84)*rings.z*patchiness*.58;
        }else c+=wet*.11*sky.rgb*pow(1.-abs(dot(v,n)),1.42);
    }
    outColor=vec4(artSurface(c,base,p,n,v,lambert,shade,light,local,emission,ao,mat,plant),1.+glow);
#ifdef INK_SPRIG
    {
        vec3 petal=mix(vec3(.981,.457,.683),vec3(1.,.891,.864),tip.y);
        vec3 tuft=mix(outColor.rgb,petal*(.41+.59*daylight),.47*tip.z);
        tuft*=.926+.111*tip.y;
        vec3 lineInk=mix(vec3(.059,.093,.093),vec3(.105,.033,.081),tip.z);
        outColor.rgb=mix(tuft,lineInk,tip.x*sat(artParams.x*1.72)*.932);
    }
#endif
    outColor.rgb=reflectedMist(outColor.rgb,p);
#ifdef ACTOR_PASS
    submerged(p,outColor);
#else
    if(swimWater.y>.001&&p.y<.012)outColor.a=1.;
#endif
    // Ink distinguishes unpainted wall and stone from timber and roof tile.
    if(style==2&&(mat==Plaster||mat==Paving||mat==Rock||mat==Trim))edge=.51;
    outNormal=vec4(n*.5+.5,edge);
}
