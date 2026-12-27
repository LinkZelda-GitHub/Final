// Geometry, cloud and water painting share the same illumination and depth controls.
// No frame-indexed noise. Surface grain follows metres in the scene.
float artAmount(){
    return artParams.y*(1.85-.85*artParams.y);
}
float celStep(float x,float m,float width){
    return smoothstep(m-width,m+width,x);
}
vec2 paintPlane(vec3 p,vec3 n){
    vec3 a=abs(n);
    if(a.y>max(a.x,a.z))return p.xz;
    return a.x>a.z?p.zy:p.xy;
}
vec3 celSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    vec2 paper=paintPlane(p,n);
    bool distant=material==Hill||material==Pine;
    bool silk=material==Cloth||material==Satin||material==ActorCloth||material==SilkFringe;
    bool person=kind==-2;
    bool luminous=material==Lantern||material==Glow||material==Window||material==ArtGlass;
    bool stone=material==Paving||material==Bricks||material==BlueBrick||material==Rock;
    bool wall=material==Plaster||material==BlueBrick;
    bool trim=material==Metal||material==ActorPlate||material==Gold||material==Lacquer||material==Porcelain;
    float distanceToEye=length(p-eye);
    float falloff=smoothstep(6.,52.,distanceToEye);
    // Two scales of coherent grain break up leaf masses, but never stipple skin.
    vec2 wash=texture(surface,plant?p.xz*.29+vec2(.09,.18)*p.y:paper*vec2(.13,.29)).rg-.5;
    float tooth=.63*wash.x+.37*wash.y;
    float roll=plant?.15+.68*abs(lambert)+.22*n.y+.38*tooth:lambert;
    if(person)roll=lambert*.82+.11+.09*n.y;
    float w=mix(.014,.136,artParams.z)+.036*falloff;
    w=max(w,min(.195,fwidth(roll)*.49));
    float lit=celStep(roll,.175,w);
    float bright=celStep(roll,.69,w*.84);
    // Keep a painted break, but never quantise a subpixel transition.
    float shadowWidth=min(.5,.73*fwidth(visibilityFactor));
    float shadeLevel=celStep(visibilityFactor,.50,max(w*1.57+.038,shadowWidth));
    float keyLevel=lit*shadeLevel;
    float cap=bright*shadeLevel;
    float sunEnergy=mix(.44,1.,daylight)*(1.-overcast*.78);
    float back=max(0.,dot(-v,key.xyz));
    float rim=1.-abs(dot(n,v));
    float facing=celStep(rim,.74,w*.94);
    float strip=facing*(.11+.89*back)*shadeLevel*sunEnergy;
    float hemi=.85+.15*n.y;
    float leafLight=sat(.22+.54*keyLevel+.19*cap+.21*n.y+.39*tooth);
    // Shadow colour is independent from highlight colour. Eaves can remain cool
    // while sunlit plaster and translucent leaves catch the warm key light.
    vec3 bounce=mix(vec3(.224,.316,.532),vec3(.565,.682,.897),daylight);
    bounce=mix(bounce,ambient.rgb,.46)*hemi;
    bounce+=vec3(.089,.045,.044)*(1.-sat(n.y))*(.28+.72*daylight);
    vec3 hue=base;
    if(plant){
        float pink=material==Blossom?season.x:0.;
        vec3 cool=mix(vec3(.51,.873,.982),vec3(.88,.733,1.),pink);
        vec3 warm=mix(vec3(1.037,.953,.832),vec3(1.079,1.002,.946),pink);
        hue=mix(base*mix(cool,warm,leafLight),base,season.w);
        hue+=vec3(.033,.032,.054)*leafLight;
        shade=mix(.87,.99+.14*celStep(tooth,.04,.088),.85)*mix(1.,shade,.46);
    }else if(material==Tile){
        hue=mix(base,vec3(.21,.287,.409),.20*(1.-season.w));
    }else if(material==ActorSkin){
        hue*=mix(vec3(.99,1.017,1.023),vec3(1.,1.,.965),keyLevel);
        bounce+=vec3(.126,.184,.122)*(.42+.58*daylight);
    }else if(material==Wood||material==Lacquer){
        hue*=mix(vec3(.894,.944,1.109),vec3(1.067,1.02,.95),keyLevel);
    }else if(wall){
        bounce+=vec3(.024,.021,.06)*daylight;
    }
    float detail=plant?.62:person?.95:stone?.95:wall?.74:.84;
    float value=mix(1.,shade,detail);
    vec3 fill=hue*value*bounce*ao;
    vec3 keyPaint=hue*value*sunlight.rgb*(.055+.619*keyLevel+.305*cap);
    vec3 result=fill+keyPaint;
    // Thin tinted terminator band and graphic glints on hard or glossy surfaces.
    float band=4.*lit*(1.-lit)*shadeLevel;
    result+=vec3(.081,.038,.013)*band*sunEnergy;
    vec3 specDir=normalize(key.xyz+v+vec3(1e-5));
    float s=sat(dot(n,specDir));
    float spec=celStep(s,trim?.927:silk?.837:.971,.014);
    if(material==ActorHair){
        float b=abs(s-.77+.064*n.y);
        spec=1.-smoothstep(.026,.085,b);
    }
    float gloss=trim?.37:material==ActorHair?.156:silk?.11:stone?.095:.036;
    result+=sunlight.rgb*gloss*spec*shadeLevel;
    result+=mix(vec3(.626,.78,1.),vec3(1.,.81,.46),warmth)*strip*
            (plant?.29:person?.19:.096);
    result+=vec3(1.,.50,.205)*local*(.67*hue+.25)*ao;
    result+=emission*(material==Lantern?.91:1.);
    if(plant)result+=sunlight.rgb*back*(.082+.17*leafLight)*hue;
    if(person){
        // A cool skylight plane keeps the back of a moving sleeve readable in
        // shade. The softer facial transition leaves the drawn eyelids intact.
        float hemisphere=dot(n,vec3(-.366,.893,.261));
        float secondary=celStep(hemisphere,-.076,.071+.77*w);
        float turn=celStep(rim,.477,.076+.69*w);
        float face=material==ActorSkin?1.:0.;
        result*=mix(.782,.998,secondary)+.081*face-.075*turn;
        vec3 reflected=mix(vec3(.076,.119,.171),vec3(.142,.089,.064),face);
        result+=reflected*(.34+.66*daylight)*(.26+.74*luma(base))*
                (.37*secondary+.79*strip+.293*turn);
        if(material==ActorBoot)result+=hue*vec3(.142,.132,.11)*(1.-.51*shadeLevel);
    }
    // Painted reflections retain rain ripples and windows retain their lattice.
    float retain=luminous?.40:material==Pool?.77:stone?.23+.55*wetness:.16;
    if(material==Sign||material==Blind)retain=.44;
    result=mix(result,c,retain);
    float haze=sky.w*mix(.004,.019,artParams.w);
    float depthFade=1.-exp(-max(0.,distanceToEye-4.)*haze);
    if(distant)depthFade=min(.95,.16+depthFade);
    vec3 air=mix(horizon.rgb,sky.rgb,.48);
    vec3 lilac=mix(vec3(.103,.164,.312),vec3(.578,.759,.982),daylight);
    air=mix(air,lilac,.61);
    air+=vec3(1.,.65,.36)*.24*daylight*pow(back,8.)*(1.-overcast);
    vec3 deep=mix(result,air,depthFade);
    return mix(fog(c,p),deep,artAmount());
}

// Use the long axis of each beam, including diagonal braces. The
// end grain and unframed panels keep their planar brush coordinates.
#ifdef SURFACE_PASS
flat in vec3 grainAxis;
#endif
vec2 woodStroke(vec3 p,vec3 n,vec2 plane){
#ifdef SURFACE_PASS
    if(kind==Box&&abs(dot(grainAxis,n))<.2)
        return vec2(dot(p,grainAxis),dot(p,cross(grainAxis,n)));
#endif
    return plane;
}

#include "wash.glsl"

#include "impasto.glsl"

vec3 artSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    if(style==1||style==3){
        vec3 lit;
        if(style==1)lit=celSurface(c,base,p,n,v,lambert,shade,visibilityFactor,local,emission,ao,material,plant);
        else lit=oilSurface(c,base,p,n,v,lambert,shade,visibilityFactor,local,emission,ao,material,plant);
        // Keep the broken line along the heel in a night painting. Grade
        // reflected light by dye, orientation and existing light, leaving
        // the dark tread and the shadow underneath it separate.
        if(kind==-2&&daylight<.94){
            float low=1.-smoothstep(.44,.62,p.y-playerInfo.y);
            bool trim=material==Gold||material==ActorBone||material==ActorFur;
            if(material==ActorBoot||(trim&&low>0.)){
                float dark=(1.-smoothstep(.0,.94,daylight))*(1.-smoothstep(.15,.49,luma(lit)));
                float side=1.-abs(dot(n,v));
                float wrap=.86+.15*n.y+.38*side*side;
                vec3 reflected=mix(vec3(.348,.272,.219),vec3(.199,.253,.323),sat(n.y*.47+.48));
                lit+=base*reflected*dark*wrap*(style==3?1.15:.91)*(trim?low:1.);
            }
        }
        return lit;
    }
    if(style==2)return washSurface(c,base,p,n,v,lambert,shade,visibilityFactor,local,emission,ao,material,plant);
    return fog(c,p);
}

vec3 artSky(vec3 c,vec3 rayDir){
    if(style==0)return c;
    float altitude=sat(rayDir.y);
    // A high camera can see a strip of sky below the horizon through a
    // valley. Keep the cloud projection continuous across that strip.
    float lower=style==3?min(0.,rayDir.y):0.;
    float layer=altitude+lower/(1.-7.*lower);
    vec2 cloudUV=rayDir.xz/(.285+layer)*vec2(.089,.123)-flow.zw*.0018;
    float field=.66*texture(surface,cloudUV).r+.34*texture(surface,cloudUV*2.61+.076).r;
    float sunRadius=distance(rayDir,sun.xyz);
    float moonRadius=distance(rayDir,moon.xyz);
    float clarity=1.-overcast;
    if(style==3)return oilSky(c,rayDir,field,altitude,sunRadius,moonRadius);
    float solar=daylight*(1.-smoothstep(.027,.030,sunRadius))*clarity;
    float lunar=(1.-daylight)*(1.-smoothstep(.027,.031,moonRadius))*clarity;
    if(style==1){
        float bottom=smoothstep(.021,.139,altitude);
        float width=clamp(fwidth(field)*.69,.0016,.012);
        float opacity=celStep(field+.105*overcast,.526,width*1.32)*bottom;
        // Offset noise towards the light: separate the cloud's sunlit crest and its base.
        vec2 shift=vec2(.005,.022)*normalize(.2*rayDir.xz-sun.xz+vec2(.00001));
        float nearby=.66*texture(surface,cloudUV+shift).r+.34*texture(surface,(cloudUV+shift)*2.61+.076).r;
        float crest=celStep(field-nearby,.041,.006);
        float high=celStep(field,.569,width*1.57);
        vec3 pearl=mix(vec3(.264,.372,.57),vec3(1.012,.997,.962),daylight);
        vec3 orchid=mix(vec3(.184,.232,.388),vec3(.658,.779,.922),daylight);
        vec3 cloud=mix(orchid,pearl,.68*high);
        cloud=mix(cloud,cloud*horizon.rgb,.153+.51*overcast);
        cloud=mix(cloud,mix(vec3(.722,.528,.637),vec3(1.23,.836,.578),high),warmth*daylight*.66*clarity);
        cloud+=vec3(.314,.228,.137)*crest*daylight*clarity;
        vec3 blue=mix(sky.rgb,vec3(.207,.549,.878),daylight*clarity*.54);
        vec3 gradient=mix(horizon.rgb,blue,1.-exp(-altitude*3.53));
        gradient+=warmth*daylight*clarity*exp(-2.*sunRadius)*vec3(.438,.159,.026);
        vec3 color=mix(gradient,cloud,opacity);
        color=mix(c,color,.676*daylight+.205);
        color+=vec3(1.,.78,.389)*(solar+.127*pow(sat(1.-sunRadius),8.)*daylight*clarity);
        color+=vec3(.928,.962,1.)*lunar;
        return mix(c,color,artAmount());
    }
    return washSky(rayDir,field,solar,lunar);
}

vec3 artWater(vec3 c,vec3 p,vec3 n,vec3 v,float shadowFactor){
    if(style==0)return c;
    vec2 st=p.xz-vec2(.024*flow.z,.062*seconds+.031*flow.w);
    float dist=length(p-eye);
    float near=1.-smoothstep(8.,36.,dist);
    vec2 flowMark=texture(surface,st*vec2(.075,.56)).rg;
    float ripples=flowMark.g+.37*n.z+.17*flowMark.x;
    float gleam=smoothstep(.986,1.083,ripples)*near;
    float lip=smoothstep(.915,.988,ripples)*near;
    if(style==3)return oilWater(c,st,dist,lip,gleam);
    float depthFade=1.-exp(-dist*mix(.004,.016,artParams.w)*sky.w);
    if(style==1){
        float brightness=celStep(luma(c),.438,.039);
        vec3 blue=mix(vec3(.04,.132,.219),vec3(.066,.531,.611),daylight);
        blue*=mix(.67,1.18,shadowFactor);
        vec3 layers=mix(blue,c,.67+.287*brightness);
        layers+=vec3(.38,.86,.88)*(.46*lip+.29*gleam)*(.23+.77*daylight)*(.48+.52*shadowFactor);
        layers+=sunlight.rgb*gleam*shadowFactor*.35;
        layers=mix(layers,sky.rgb,.48*depthFade);
        return mix(c,layers,artAmount());
    }
    return washWater(c,st,n,flowMark,near,shadowFactor,depthFade);
}
