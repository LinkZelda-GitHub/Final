#version 410 core
// Quarter- and half-size targets resolve the illuminated surfaces, but
// cannot resolve a second reflection in glass or subpixel edge bevels.
#ifdef SMALL_REFLECTION
const bool smallMirror=true;
#else
const bool smallMirror=false;
#endif
#include "frame.glsl"
#include "materials.glsl"
#include "shading.glsl"
#include "photo_environment.glsl"
in vec3 worldPos,N;
in vec2 tex;
in vec3 color;
flat in vec3 grainAxis;
flat in vec4 panelS,panelT;
flat in int mat;
layout(location=0)out vec4 outColor;
layout(location=1)out vec4 outNormal;
#include "photo_materials.glsl"
#include "photo_lighting.glsl"
// Compiling this as a separate program keeps the complete cloth, fur,
// eyes and metal finish out of the town and reflection material branches.
#ifdef TRAVELER
#include "traveler.glsl"
#include "submerged.glsl"
in vec4 priorClip;
uniform vec2 samplePhase;
layout(location=2)out vec2 motion;
#include "sightline.glsl"
void main(){
    if(playerInfo.w<1.&&hash(floor(gl_FragCoord.xy))>playerInfo.w)discard;
    vec3 p=worldPos,face=normalize(N),v=normalize(eye-p);
    if(dot(face,v)<0.)face=-face;
    Finish f=Finish(color,face,.7,0.,1.);
    travelerFinish(f,mat,tex,color,length(eye-p));
    vec3 lit=lightFinish(f,p,face,v,1.,false,false);
    outColor=vec4(photoFog(lit,p),1.);
    submerged(p,outColor);
    // Keep both tags inside the moving-figure range consumed by temporal.frag.
    // The low leather tag also lets offscreen tests see the displayed boots.
    float tag=mat==ActorBoot&&p.y-playerInfo.y<.169*ACTOR_SCALE?199./255.:.72;
    outNormal=vec4(face*.5+.5,tag);
    // The previous projected position of this same point on the skin.
    // Store a small delta to preserve subpixel accuracy in half floats.
    vec2 current=(gl_FragCoord.xy+samplePhase)*screen.zw;
    motion=priorClip.w>.0001?priorClip.xy/priorClip.w*.5+.5-current:vec2(2.);
}
#else
#include "footprints.glsl"
#include "glass.glsl"
#include "koi.glsl"
#include "swimmer.glsl"
#include "spring.glsl"
#include "photo_valley.glsl"
#include "woodland.glsl"
#include "craft.glsl"

void leaf(inout Finish f,vec3 p,vec3 grain,float dist){
    float density=1.;
    if(kind==Sprigs){
        float alpha=texture(surface,tex,-.9).a;
        if(alpha<.426)discard;
        density=.71+.47*alpha;
    }
    if(mat==Foliage){
        float across=tex.x*2.-1.+.069*sin(tex.y*17.);
        float side=abs(across);
        float row=tex.y*13.+(across>0.?.5:0.)-.74*side;
        float blade=abs(fract(row)-.5);
        float width=.231*sqrt(max(.0,1.-pow(abs(side*2.-.94),2.)));
        if(side>.046&&(side>.97||blade>width))discard;
        density*=.71+.41*hash(vec2(floor(row),sign(across)));
        f.normal=normalize(f.normal+vec3(.3,.82,0));
    }
    if(kind==Tuft)density*=.46+.72*tex.y;
    vec3 detail=texture(surface,p.xz*1.12+.41*p.y).rgb-.5;
    float tint=grain.r-.5;
    float var=.59*f.normal.y+.93*tint+.42*detail.r;
    vec3 verdure=mix(vec3(.115,.212,.096),vec3(.312,.46,.186),smoothstep(-.57,.76,var));
    vec3 summer=verdure*(mat==Blossom?.97:.59+luma(color)*.93);
    vec3 spring=mat==Blossom?mix(vec3(.636,.418,.414),vec3(.878,.755,.717),
                 smoothstep(-.29,.61,var)):summer*vec3(1.14,1.09,.91);
    vec3 autumn=mix(vec3(.443,.183,.068),vec3(.78,.527,.148),smoothstep(-.32,.57,var+detail.g));
    if(mat==Foliage||mat==Willow||mat==Grass)autumn=mix(autumn,summer,.64);
    vec3 winter=mix(vec3(.226,.269,.213),vec3(.534,.531,.458),smoothstep(-.49,.71,var));
    f.albedo=(spring*season.x+summer*season.y+autumn*season.z+winter*season.w)*density;
    f.albedo*=.987+.3*tint+.32*detail.g;
    f.cavity=clamp(.77+.26*f.normal.y+.19*detail.g,.38,1.);
    f.normal=normalize(f.normal+detail*.61);
    f.rough=.61;
}
vec3 lampCloth(inout Finish f,vec3 v,vec3 grain,float dist){
    vec3 rice=texture(surface,tex*vec2(4.,1.78)).rgb-.5;
    vec3 thread=texture(surface,tex*vec2(13.,1.54)+.12*rice.r).rgb-.5;
    float hoop=tex.y*18.+.059*rice.r;
    float rib=.43*stripe(hoop,.063)+.153*stripe(tex.x*12.,.044);
    rib+=.124*stripe(hoop-.09,.14);
    // Raised cane ribs under paper, two gilt lines on each rim.
    float bands=abs(tex.y-.5);
    float ring=stripe(bands-.302,.009)+.89*stripe(bands-.323,.003);
    vec3 printMask=paperMark(tex,dist);
    float seal=printMask.x,glyph=printMask.y,trim=printMask.z;
    float amber=smoothstep(.34,.56,color.g);
    float age=sat((.972-color.r)*12.);
    vec3 cinnabar=mix(vec3(.722,.072,.021),vec3(.542,.041,.026),age);
    vec3 paper=mix(cinnabar,vec3(.925,.598,.221),amber);
    vec3 gold=vec3(.878,.562,.192);
    paper=mix(paper,mix(gold,vec3(1.,.864,.61),amber),seal*.84);
    paper=mix(paper,cinnabar*.39,glyph);
    paper=mix(paper,mix(gold,vec3(.683,.138,.079),amber),sat(ring+trim));
    float r=sin(tex.y*tau*.5);
    vec3 fibre=texture(surface,tex*vec2(5.,.92)).rgb-.5;
    float textureDetail=.34*rice.r+.14*rice.g+.28*rice.b+.17*thread.g+.17*fibre.g;
    float grainFactor=.914+.15*grain.g+.106*(grain.b-.5)+textureDetail;
    grainFactor*=1.-.51*smoothstep(.302,.44,bands);
    vec3 tangent=vec3(-f.normal.z,0.,f.normal.x);
    float nearRib=1.-smoothstep(.08,.39,fwidth(tex.y*18.));
    f.normal=normalize(f.normal+nearRib*(tangent*(.068*sin(tex.x*12.*tau)+.069*thread.g)
                       +vec3(0.,.19*sin(hoop*tau)+.053*rice.g,0.)));
    f.albedo=paper*grainFactor*(1.-rib);
    f.rough=.83;
    float core=pow(sat(r*dot(f.normal,v)),2.);
    vec3 transmit=mix(vec3(.91,.047-.019*age,.009),vec3(1.,.445,.088),amber);
    transmit=mix(transmit,mix(vec3(.99,.515,.077),vec3(1.,.661,.27),amber),seal);
    transmit=mix(transmit,mix(vec3(.99,.471,.061),vec3(.538,.036,.008),amber),sat(trim+ring));
    transmit*=1.-.965*glyph;
    transmit+=vec3(.24,.078,.012)*core*(1.-glyph);
    float source=(.205+.47*r+1.32*core)*(1.-.226*age);
    float wick=max(lampPower,.34*smoothstep(.04,.44,roomLight(worldPos,f.normal)));
    return transmit*(.027+wick*2.14)*source*grainFactor*(1.-rib);
}
#include "sightline.glsl"
void main(){
    vec3 p=worldPos,face=normalize(N),v=normalize(eye-p);
    float dist=length(eye-p);
    if(!smallMirror&&passID==3){
        outColor=vec4(.017,.016,.015,1.);
        outNormal=vec4(face*.5+.5,1.);
        return;
    }
    bool plant=mat==Blossom||mat==Leaves||mat==Willow||mat==Foliage||mat==Grass;
    // The small solid canopy cores are shadow proxies. Near scans have a
    // porous silhouette and should not expose a solid ball between shoots.
    if(!smallMirror&&plant&&kind==Crown&&passID==0)discard;
    if(!smallMirror&&passID==0&&viewParams.z>.5){
        if(plant&&dist<.75)discard;
        bool fallingWater=mat==Spring&&veilCurtain(face.y,p.y);
        if((plant||mat==Bark||fallingWater)&&veilForeground())discard;
    }
    if(!plant&&dot(face,v)<0.)face=-face;
    if(mat==Grass&&kind!=Tuft&&face.y<0.)face=-face;
    Board b=projectBoard(p,face);
    vec3 grain=texture(surface,b.uv*.243).rgb;
    Finish f=Finish(color,face,.7,0.,1.);
    vec3 emission=vec3(0.);
    bool luminous=mat==Lantern||mat==ArtGlass||mat==Window||mat==Glow;
    bool stone=mat==BlueBrick||mat==Bricks||mat==Paving||mat==Rock||
               mat==Plaster||mat==Tile||mat==Trim||mat==Tablet;
    float glaze=0.;
    if(plant){
        leaf(f,p,grain,dist);
        if(mat==Grass&&kind!=Tuft){
            f.albedo=mix(f.albedo,color*vec3(.66,.81,.74),.54);
            f.cavity=max(.77,f.cavity);
            if(kind==BambooSpray){
                float vein=1.-smoothstep(.0,.055+fwidth(tex.x),abs(tex.x-.5));
                f.albedo*=.753+.248*tex.y+.16*vein;
                f.rough=.434;
            }
        }
    }else if(stone){
        oldStone(f,b,p,color,grain,dist);
        if(mat==Tablet){
            vec3 cut=inscription(tex);
            f.normal=normalize(f.normal+.91*(b.u*cut.y+b.v*cut.z));
            f.albedo=mix(f.albedo,vec3(.187,.144,.117)*(.69+.47*grain.g),sat(cut.x*1.21));
            f.cavity*=1.-.48*cut.x;
        }
    }else if(mat==Wood||mat==Bark||mat==Blind){
        oldWood(f,b,p,color,grain);
    }else if(mat==Sign){
        if(texture(brush,tex/8.).r<.41)discard;
        f.albedo*=.95+.087*grain.g;
        f.rough=.48;
        emission=linearRGB(color)*lampPower*.13;
    }else if(mat==ArtGlass||mat==Window){
        float pane=mat==ArtGlass?1.:1.-sat(stripe(tex.x*8.,.053)+stripe(tex.y*5.,.058));
        float room=.61+.31*hash(vec2(floor((p.y-1.)/3.17),floor((p.x+p.z)*.14)));
        vec3 filtered=mix(vec3(.243,.121,.058),color,pane);
        f.albedo=filtered*(.23+.18*room);
        f.rough=mix(.66,.193,pane)+.048*grain.r;
        f.normal=normalize(face+.011*(grain-.5));
        vec3 inside=smallMirror?vec3(.64,.49,.31):behindGlass(p,v,face,f.rough);
        vec3 bulb=mix(vec3(.125,.138,.157),vec3(2.32,1.53,.828),lampPower);
        emission=pane*linearRGB(filtered)*bulb*inside*room;
        glaze=pane;
    }else if(mat==Lantern){
        emission=lampCloth(f,v,grain,dist);
    }else if(mat==Glow){
        emission=linearRGB(color)*(.23+lampPower*2.42);
        if(kind==-1){
            float fold=abs(tex.x-.5)*2.;
            float flame=1.-.69*tex.y;
            float flameNoise=sin(seconds*3.39+p.x+p.z*3.);
            vec3 paper=texture(surface,tex*vec2(.45,.94)).rgb;
            f.albedo*=.88+.22*paper.g;
            f.normal=normalize(face+.093*(paper-.5));
            emission*=flame*(.86+.52*fold+.07*flameNoise);
            emission+=vec3(.41,.184,.044)*lampPower*flame*flame;
        }
    }else if(mat==Gold||mat==Metal){
        f.metallic=mat==Gold?.86:.64;
        f.rough=(mat==Gold?.29:.41)+.36*(grain.r-.5);
        f.albedo*=.83+.25*grain.g;
    }else if(mat==SilkFringe){
        f.rough=.48;
        f.albedo*=.84+.123*sin(tex.x*17.87);
        emission=linearRGB(color)*lampPower*.31*(1.-tex.y*.84);
    }else if(mat==Cloth||mat==Satin){
        vec3 thread=texture(surface,b.uv*vec2(.89,5.76)).rgb-.5;
        float weave=stripe(b.uv.x*186.,.214)*stripe(b.uv.y*211.,.21);
        f.albedo=paleStone(color,.75)*(.87+.233*grain.g+.243*thread.r+.15*thread.b-.136*weave);
        f.normal=normalize(face+b.v*(.106*thread.g+.086*weave));
        f.rough=(mat==Satin?.41:.81)+.125*thread.g;
    }else if(mat==Peel){
        vec3 freckles=texture(surface,p.xy*12.3+p.z*8.6).rgb;
        vec3 blush=texture(surface,tex*vec2(.39,.17)).rgb;
        float pore=smoothstep(.684,.804,freckles.g);
        f.albedo=paleStone(color,.96)*(.927+.147*blush.r+.034*freckles.r);
        f.albedo.g*=1.+.147*(blush.g-.5);
        f.albedo=mix(f.albedo,vec3(.916,.768,.51),pore*.27);
        f.cavity=.56+.44*smoothstep(.02,.31,min(tex.y,1.-tex.y));
        f.normal=normalize(face+.105*(freckles-.5));
        f.rough=.26+.24*blush.b;
    }else if(mat==Porcelain){
        vec3 clay=texture(surface,tex*vec2(1.23,2.71)).rgb;
        vec3 fleck=texture(surface,tex*vec2(6.,1.29)).rgb-.5;
        float lathe=sin(tau*tex.y*52.+1.84*clay.r)*(1.-smoothstep(.12,.48,fwidth(tex.y)*52.));
        float patina=smoothstep(.53,.89,clay.r+fleck.r*.53);
        float grit=1.-smoothstep(.0,.26,tex.y+.095*fleck.g);
        vec2 hand=tex+vec2(.0013*clay.r,.0041*fleck.r+.0013*clay.g);
        f.albedo=potDesign(color,hand)*(.881+.207*clay.r-.13*patina+.17*fleck.g);
        f.albedo=mix(f.albedo,vec3(.37,.26,.16),grit*.47);
        f.normal=normalize(face+vec3(.028,.066,.028)*(clay-.5)+vec3(0.,lathe*.026,0.));
        f.rough=.114+.12*clay.g+.13*patina+.26*grit;
    }else if(mat==Wicker){
        float weave=basketWeft(tex);
        f.albedo=color*weave*(1.+.28*(grain.g-.5));
        f.rough=.62;
        f.cavity=min(1.,weave);
    }else if(mat==Canopy){
        vec2 poles=oiledMat(tex);
        vec3 fibres=texture(surface,tex*vec2(8.94,1.74)).rgb-.5;
        vec3 tangent=dFdx(p)*dFdy(tex.y)-dFdy(p)*dFdx(tex.y);
        tangent*=sign(dFdx(tex.x)*dFdy(tex.y)-dFdx(tex.y)*dFdy(tex.x));
        tangent*=inversesqrt(max(1.e-16,dot(tangent,tangent)));
        f.normal=normalize(face+tangent*(poles.y+.059*fibres.g));
        f.albedo=color*poles.x*(.976+.354*fibres.g+.47*fibres.r);
        f.rough=clamp(.614+.191*fibres.r+.23*(1.-poles.x),.28,.88);
    }else if(mat==Lacquer){
        // Abrasion follows the grain of the wooden rail. Rain collects
        // along the exposed upper face, leaving the lower sides dull.
        vec3 axis=grainAxis-face*dot(grainAxis,face);
        if(kind==Box&&dot(axis,axis)>.02){
            vec3 along=normalize(axis);
            vec2 plank=vec2(dot(p,along),dot(p,cross(face,along)));
            vec3 under=texture(materialMaps,vec3(plank*vec2(.56,1.25),timberScan*2)).rgb;
            vec3 wear=texture(surface,plank*vec2(.79,4.36)).rgb-.5;
            float chips=smoothstep(.28,.49,wear.g+.52*(grain.r-.5)-.45*(under.r-.41));
            float polish=smoothstep(.09,.84,face.y);
            f.albedo=mix(paleStone(color,.81)*(.862+.24*grain.r+.55*wear.r+.16*wear.g),
                         under*vec3(1.14,.913,.83),chips*(.33+.54*polish));
            f.rough=mix(.396,.205,polish)+.21*chips+.127*wear.g;
            f.normal=normalize(face+cross(face,along)*(.097*wear.r-.184*chips));
        }else{
            f.albedo=paleStone(color,.84)*(.881+.194*grain.r);
            f.rough=.214+.086*grain.g;
        }
    }else if(mat==Hill||mat==Pine){
        if(face.y<0.)face=-face;
        // The hills rise outwards in concentric ranges. Let height expand
        // their ground coordinates radially. A fixed sideways Y projection
        // can cancel the whole UV gradient on one steep face of a ridge.
        vec2 ground=p.xz;
        float rise=p.y;
        if(mat==Hill){
            ground*=1.+.0034*rise;
            rise=0.;
        }
        vec2 field=ground*.055+vec2(.031,-.039)*rise;
        vec2 fold=texture(surface,field*.449).gb-.5;
        vec3 canopy=texture(surface,field+.26*fold).rgb;
        vec3 mossGrain=texture(surface,ground*mat2(.147,.123,-.123,.147)+vec2(.143,.216)*rise).rgb-.5;
        float cover=clamp(.261+canopy.g*.83+.43*mossGrain.r+.43*fold.x,.19,1.);
        vec3 dark=vec3(.185,.279,.162)*(.67+.82*luma(color));
        vec3 moss=mix(dark,vec3(.35,.44,.219),cover);
        f.normal=normalize(face+mossGrain*.704);
        f.albedo=mix(moss,vec3(.477,.329,.113),season.z*cover);
        f.albedo*=1.+.59*(canopy.r-.5)+.43*fold.y;
        if(mat==Pine){
            float tips=crownTips(p,tex);
            vec3 needles=mix(color,color*vec3(1.32,.967,.721),season.z*.88);
            f.albedo=mix(f.albedo*.758,linearRGB(needles),.241)*(.73+.729*tips);
            f.normal=normalize(face+mossGrain*.713);
        }
    }else if(mat==Bamboo){
        cane(f,p,color,grain);
    }else if(mat==Petal||mat==WaterPlant){
        if(season.w>.65)discard;
        f.albedo*=.82+.19*grain.g;
        if(kind==FlowerHead&&tex.x<1.5){
            float vein=sin(30.*tex.x+.541*tex.y)*(1.-smoothstep(.027,.21,fwidth(tex.x)));
            f.albedo*=1.+.046*vein+.18*tex.y;
            emission=linearRGB(color)*(.04+.089*daylight)*tex.y;
        }
        f.rough=.42;
    }else if(mat==Crag||mat==Hillside){
        valley(f,p,face,color,mat==Crag);
    }else if(mat==Spring){
        vec3 stream=springFlow(tex,1.-abs(face.y),color.r);
        if(tex.y<2.)disturbSpring(p,abs(face.y),stream);
        if(rain>.001)stream.xy+=rainRings(p.xz*2.36).xy*.08*abs(face.y);
        f.normal=normalize(face+vec3(stream.x*face.y,-stream.x*face.x,stream.y));
        f.albedo=mix(vec3(.052,.222,.184),vec3(.765,.882,.861),stream.z);
        f.rough=.167+.27*stream.z;
        emission=f.albedo*(.039+.082*daylight+.063*stream.z*daylight);
    }else if(mat==Pool){
        vec2 pond=p.xz-vec2(15.33,-6.45);
        vec2 wave=texture(surface,pond*.219+seconds*.006).rg-.5;
        wave+=.61*(texture(surface,pond.yx*.471-seconds*.017).rg-.5);
        if(rain>.001)wave+=rainRings(p.xz*2.36).xy*.7;
        vec2 wakeSlope=vec2(0.);
        vec2 koiWake=swimmerWater(p,wave.y,wakeSlope);
        wave+=4.73*wakeSlope;
        vec2 refractUV=pond+.055*wave-.085*v.xz;
        f.albedo=vec3(.095,.241,.206)+.061*wave.y;
        if(!smallMirror)for(int i=0;i<4;i++)koi(refractUV,float(i),f.albedo);
        f.albedo*=vec3(.86,.94,.98)*(1.-.4*koiWake.x);
        f.albedo+=vec3(.46,.63,.58)*koiWake.y;
        f.normal=normalize(face+vec3(wave.x,0.,wave.y)*.14);
        f.rough=.154;
    }
    float ao=1.;
    if(!smallMirror&&kind==Box&&dist<20.&&mat!=Paving&&mat!=Window&&mat!=Glow){
        // Round just the edge normals in metres. Thin highlights on bevels
        // are softened over the actual pixel footprint in both directions.
        vec2 size=vec2(panelS.w,panelT.w);
        float r=min(min(size.x,size.y)*.123,stone?.012:mat==Satin?.009:.0045);
        vec2 footprint=max(vec2(.00002),fwidth(tex)*size*.53);
        vec2 run=(.5-abs(tex-.5))*size;
        vec2 tilt=(1.-smoothstep(-footprint,vec2(r)+footprint,run))*
                  min(vec2(1.),r/footprint)*sign(tex-.5);
        float amount=1.-smoothstep(12.,20.,dist);
        f.normal=normalize(f.normal+amount*.94*(tilt.x*panelS.xyz+tilt.y*panelT.xyz));
        if(mat==Wood||mat==Trim)f.albedo*=1.+.084*amount*length(tilt);
    }
    if(p.y>.59&&p.y<1.8){
        float proximity=texture(groundMap,p.xz/vec2(70.4,134.4)+.5).r;
        float groundContact=(mat==Paving||mat==Rock)?.63:.25;
        ao*=1.-groundContact*proximity*(1.-smoothstep(.0,.54,abs(p.y-1.)))*extra.x;
    }
    ao*=footContact(p,face);
    float exposed=1.,outside=1.;
    if((wetness>.001||season.w>.001)&&p.y<14.){
        exposed=1.-smoothstep(.15,.68,topAt(p.xz)-p.y);
        outside=1.-smoothstep(.04,.395,roomLight(p,face));
    }
    if(season.w>.001&&!luminous&&mat!=Sign&&mat!=Pool&&mat!=Spring){
        float coverage=smoothstep(.21,.64,face.y+.38*(grain.r-.5)+.1*grain.g);
        if(mat==Gold||mat==Lacquer||mat==Satin)coverage*=.08;
        if(mat==Wood)coverage*=.49;
        float snow=season.w*coverage*(1.-.82*wetness)*mix(.128,1.,exposed)*outside;
        if(face.y>.69&&exposed>.1&&(stone||mat==Wood))
            snow*=1.-.65*exposed*compressedSnow(p,dist);
        f.albedo=mix(f.albedo,vec3(.873,.91,.942),snow*(.95+.05*grain.g));
        f.rough=mix(f.rough,.89,snow);
        f.metallic*=1.-snow;
    }
    float wet=0.,pool=0.;
    if(wetness>.001&&!luminous&&(stone||mat==Crag||mat==Hillside||mat==Wood||mat==Canopy||mat==Bamboo||mat==Lacquer||plant)){
        wet=wetness*mix(.108,1.,exposed)*outside*(.39+.61*sat(face.y));
        pool=wet*smoothstep(.32,.592,grain.r+.31*(grain.g-.5))*smoothstep(.68,.98,face.y);
        f.albedo*=1.-.238*wet;
        f.rough=mix(f.rough,.148,wet*.32+.64*pool);
        f.normal=normalize(mix(f.normal,face,pool*.83));
    }
    vec3 result=lightFinish(f,p,face,v,ao,plant,luminous)+emission;
    if(mat==Pool||mat==Spring){
        vec3 reflected=distantAir(reflect(-v,f.normal));
        // Cracks in the coping expose the vertical sides of the pool box.
        // Only the top is on the mirror plane. Keep bilinear footprints
        // inside the 0.046 UV margin reserved by ReflectionRegion.
        if(mat==Pool&&passID==0&&reflectParams.w>.5&&face.y>.5){
            vec2 warp=clamp(.14*f.normal.xz,vec2(-.043),vec2(.043));
            reflected=texture(pondMap,gl_FragCoord.xy*screen.zw+warp).rgb;
        }
        result=mix(result,reflected,.044+.64*fifth(1.-sat(dot(f.normal,v))));
    }
    if(!smallMirror&&glaze>.0){
        float reflectance=.113+.55*fifth(1.-sat(dot(f.normal,v)));
        vec3 glass=reflectedStreet(p,f.normal,v,.76+1.38*grain.g+.62*rain);
        result=mix(result,glass,glaze*reflectance);
    }
    if(!smallMirror&&wet>.0&&passID==0&&face.y>.8&&abs(p.y-1.)<.053&&extra.z>.5){
        vec3 rings=rainRings(p.xz*2.51)*exposed*(1.-smoothstep(9.,24.,dist));
        if(stone&&pool>.01)rings+=bootRings(p,dist)*exposed*smoothstep(.01,.32,pool);
        vec2 q=gl_FragCoord.xy*screen.zw+.008*(grain.rg-.5)+rings.xy*.024+f.normal.xz*.043;
        vec3 mirror=texture(puddleMap,q).rgb;
        float strength=.074+.69*pow(1.-sat(dot(face,v)),2.72);
        result=mix(result,mirror,strength*(.25*wet+.75*pool));
        result+=skyLight()*rings.z*pool*.34;
    }
    outColor=vec4(photoFog(result,p),1.);
    outNormal=vec4(face*.5+.5,plant?.28:1.);
}
#endif
