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
    float shadeLevel=celStep(visibilityFactor,.50,w*1.57+.038);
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

// The luminance carries the ink drawing, the two independent colour
// differences carry the transparent washes. This lets the paper pass spread
// the ink along a stroke without turning the rest of the sheet grey.
vec3 washPigment(float ink,vec3 tint){
    return vec3(1.-ink)+(tint-luma(tint));
}
vec3 washSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                 float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    bool person=kind==-2;
    bool lamp=material==Lantern||material==Glow;
    bool ridge=material==Hill||material==Pine;
    bool stone=material==Rock||material==Trim;
    bool masonry=material==Paving||material==Bricks||material==BlueBrick;
    bool wood=material==Wood||material==Blind||material==Lacquer||material==Bark;
    float dist=length(p-eye);
    float dark=1.-daylight;
    float nearMark=1.-smoothstep(6.,22.,dist);
    float edge=1.-sat(abs(dot(n,v)));
    float light=smoothstep(.19,.83,visibilityFactor)*smoothstep(-.31,.71,lambert);
    float shadow=(1.-light)*daylight*(1.-.66*overcast);
    float albedo=luma(base);
    // Project metre-scale brush paths onto each major plane. A dab is wide on
    // foliage and fine, elongated and broken on wood or architectural joints.
    vec2 q=plant?p.xz*.74+vec2(.31,.56)*p.y:paintPlane(p,n);
    vec2 puddle=texture(surface,mat2(.071,.042,-.057,.114)*q).rg-.5;
    vec2 detail=texture(surface,vec2(q.x*.66+q.y*.13,q.y*.252)+puddle.gr*.14).rg-.5;
    float pool=.76*puddle.r+.39*puddle.g+.28*detail.g;
    float load=smoothstep(-.153,.142,pool+.48*detail.x);
    float tip=nearMark*(.88-.33*artParams.z)*(1.-.38*wetness);
    float ink=.078+.432*(1.-albedo);
    vec3 tint=(base-albedo)*.284;
    if(person){
        // A few continuous, more precise lines at the face, knots and boots.
        float wrap=smoothstep(-.69,.77,dot(n,vec3(-.41,.876,.225)));
        if(material==ActorSkin){
            // Preserve the dark pupils and a separate vermilion glaze on
            // the lips. A diffuse skin wash alone would grey both details.
            float pupil=1.-smoothstep(.215,.423,albedo);
            float rouge=smoothstep(.262,.391,base.r-base.g);
            ink=.083+.646*(.708-albedo)+.081*edge+.113*(1.-wrap)+.354*pupil+.058*rouge;
            tint=mix((base-albedo)*.616,vec3(.196,.078,.044),.381);
            tint+=vec3(.139,.017,.019)*rouge;
        }else if(material==ActorHair){
            ink=.837-.353*albedo-.061*wrap;
            tint=vec3(.059,.035,.028);
        }else{
            ink=.124+.615*(1.-albedo)+.078*edge-.128*wrap;
            tint=(base-albedo)*.676;
            if(material==ActorBoot)ink-=.063;
            if(material==Gold){ink-=.084;tint=vec3(.275,.163,.019);}
        }
        ink+=shadow*.052;
    }else if(plant||material==WaterPlant||material==Bamboo||material==Petal){
        // Small double dabs at branch tips, a translucent mass inside each crown.
        float dotMark=detail.r*.64+pool*.69+detail.g*.23;
        float bud=material==Blossom?season.x:material==Petal?1.:0.;
        float tipLight=sat(.49+.382*n.y+.62*pool);
        float dab=smoothstep(.076,.211,dotMark);
        ink=.436-.253*tipLight+.081*(.62-albedo)+.207*dab-.119*bud;
        // A denser core and a loose dot beside it read as a flick of the tip
        // at the end of a branch. The offset is in world space, never screen noise.
        vec2 fleck=texture(surface,vec2(q.x*1.44,q.y*.87)+puddle*.37).rg-.5;
        float stipple=smoothstep(.166,.281,.83*fleck.g+.57*fleck.r+.43*detail.r);
        ink+=.066*shadow+.164*(1.-shade)+.111*pool;
        ink+=stipple*mix(.192,.357,dab)*(.53+.47*nearMark);
        if(material==Willow)ink+=.073;
        vec3 malachite=mix(vec3(.014,.163,.132),vec3(.137,.226,.058),tipLight);
        vec3 leaf=season.x*(malachite+vec3(.047,.041,.003))+
                  season.y*(malachite+vec3(-.034,.029,.046))+
                  season.z*mix(vec3(.266,.066,.009),vec3(.263,.187,.027),tipLight)+
                  season.w*vec3(.011,.055,.074);
        tint=mix(leaf,vec3(.25,.048,.073),bud)*(.76+.48*load);
    }else if(material==Plaster){
        ink=-.014+.072*shadow+.031*pool+.11*(1.-shade);
        tint=mix(vec3(.022,.013,0.),vec3(.003,.014,.032),shadow);
    }else if(masonry||stone){
        // Expose the paper between paving stones. Pick up the mortar at just
        // one end of a stroke instead of completing a grid in every direction.
        float joint=smoothstep(.054,.297,1.-shade);
        float weight=material==Paving?.038:stone?.105:.153;
        ink=weight+(.61-albedo)*(stone?.378:.163)+.087*shadow;
        ink+=joint*mix(.063,.307,load)*(.34+tip)+.039*pool+.122*(1.-shade);
        ink+=wetness*(.108-.135*luma(c));
        tint=mix(vec3(.069,.039,.014),vec3(.012,.042,.065),.23+.431*shadow+.23*wetness);
        if(material==BlueBrick)tint=vec3(.001,.047,.078);
    }else if(wood||material==Tile){
        bool tile=material==Tile;
        vec2 fiber=tile?q.yx:q;
        vec2 comb=texture(surface,fiber*vec2(2.78,.141)+.045*puddle.gr).rg;
        float hairs=smoothstep(.529,.789,comb.y+.37*(comb.x-.5));
        float split=smoothstep(.022,.175,detail.r+.49*puddle.r)*hairs;
        ink=.361+.658*(.53-albedo);
        if(material==Bark)ink=.651-.211*albedo+.092*detail.g;
        if(tile)ink=.692+.071*(1.-n.y);
        if(material==Lacquer)ink-=.042;
        ink+=.087*shadow+.306*(1.-shade)+.121*pool+.073*detail.r;
        ink+=tip*(.098*(load-.5)-.268*split);
        tint=tile?vec3(.003,.037,.047):vec3(.108,.058,.015)*(.83+.36*load);
        if(material==Lacquer)tint+=vec3(.083,.014,.011);
        if(material==Bark)tint*=.67;
    }else if(material==Window||material==ArtGlass){
        float lit=sat(1.21*luma(c));
        ink=.559-.467*lit;
        tint=mix(vec3(.007,.059,.073),vec3(.216,.119,.006),lampPower*lit);
    }else if(material==Sign||material==Tablet){
        ink=mix(.911,.028,smoothstep(.28,.731,albedo))+.178*(1.-shade);
        tint=vec3(.065,.045,.017);
    }else if(material==Pool){
        ink=.142+.293*(.62-luma(c));
        tint=vec3(.003,.112,.106);
    }else{
        ink+=shadow*.08+.236*(1.-shade)+.045*pool;
    }
    float lightPool=sat(local*.72+luma(emission)*.83);
    ink+=.29*(1.-ao)+.023*overcast+.157*dark;
    ink-=.14*lightPool;
    if(!person&&!plant)ink-=smoothstep(.28,.91,n.y)*season.w*.281*(1.-.72*wetness);
    tint+=vec3(.161,.079,.007)*lightPool;
    tint+=vec3(.052,.024,.002)*warmth*light*(1.-overcast);
    // Keep a warm reserve for the face, hands and dyed travel clothes.
    // The same indigo as distant plaster would drain the face in moonlight.
    float nightWash=dark*(1.-lightPool);
    float reserve=person?(material==ActorSkin?.79:.38):0.;
    tint=mix(tint,tint*.51+vec3(.003,.068,.134),nightWash*(1.-reserve));
    if(person){
        float lantern=dark*(.36+.64*lightPool);
        tint+=vec3(.146,.051,.009)*lantern*reserve;
        ink-=lantern*reserve*.057;
    }
    // Successive bands of reserve. Keep the eaves above a softer strip of
    // mist at water level and recess distant facades faster in rain.
    float distanceRate=mix(.009,.026,artParams.w)*(.77+.23*sky.w);
    float visibility=exp(-max(0.,dist-4.)*distanceRate);
    float haze=1.-smoothstep(.41,5.5+1.73*pool,p.y);
    visibility*=1.-.21*haze*smoothstep(9.,36.,dist);
    visibility+=.166*smoothstep(5.,14.,p.y)*(1.-visibility);
    if(ridge){
        vec2 cliff=vec2(p.x+.716*p.z-.41*p.y,p.y);
        vec2 striae=texture(surface,vec2(.066,.014)*cliff+.16*puddle).rg-.5;
        float altitude=smoothstep(-.5,23.,p.y+5.*pool);
        float dry=.136*pool+.214*striae.x+.087*striae.y;
        float bank=exp(-max(0.,dist-44.)*mix(.004,.013,artParams.w));
        float peak=(.068+.263*altitude+dry+.078*shadow)*bank;
        ink=peak*(.27+.73*smoothstep(.6,8.,p.y+3.1*striae.x))+.132*dark;
        tint=vec3(.004,.068,.075)*(.37+altitude)*bank;
        visibility=1.;
    }else if(lamp){
        // Vermilion sizing on silk. Warm yellow in the core as the wick lights.
        float center=(1.-edge)*(1.-edge);
        float lettering=1.-smoothstep(.48,.784,base.r);
        float silk=sat(base.g*.869+center*(.093+.51*lampPower));
        vec3 red=mix(vec3(.726,.214,.124),vec3(1.,.731,.397),silk);
        red=mix(red,vec3(.296,.135,.067),lettering*.93);
        red+=(.029*pool+.57*(shade-1.));
        if(material==Glow)red=mix(vec3(.931,.605,.303),vec3(.996,.794,.514),lampPower);
        ink=1.-luma(red);
        tint=red;
        visibility=mix(visibility,sqrt(visibility),.42);
    }
    float mist=.013+.025*overcast+.114*dark;
    ink=mix(mist,clamp(ink,.003,.937),visibility);
    vec3 distant=vec3(.002,.018,.026)*(1.+dark*2.5);
    tint=mix(distant,tint,visibility);
    return washPigment(ink,tint);
}

// An oval load of paint on an irregular, staggered grid. The tip is lighter
// than the heel. Return coverage, the height slope and a pigment variation.
vec3 loadedDab(vec2 p){
    vec2 extent=fwidth(p);
    float footprint=max(extent.x,extent.y);
    vec2 q=p+(texture(surface,p*.018).rg-.5)*vec2(2.21,1.74);
    q.x+=floor(q.y)*.441;
    vec2 xy=fract(q)-.5;
    float seed=hash(floor(q))-.5;
    xy.y+=xy.x*(.615*seed+.071);
    xy.x+=.163*seed;
    vec2 u=xy*vec2(1.92,2.24);
    float r=dot(u,u);
    float aa=clamp(footprint*1.86,.154,.538);
    float shape=1.-smoothstep(.757-aa,.757+aa,r);
    float crest=shape*smoothstep(.031,.69,r);
    float relief=(u.y*.79-u.x*.53)*crest;
    float load=1.-smoothstep(.366,.976,footprint);
    return vec3(shape,relief,shape*seed)*load;
}

vec3 oilSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,
                float visibilityFactor,float local,vec3 emission,int material,bool plant){
    bool portrait=material==ActorSkin||material==ActorHair;
    bool person=kind==-2;
    bool detail=portrait||material==Lantern||material==Glow||material==Sign;
    bool masonry=material==Plaster||material==Paving||material==Bricks||material==BlueBrick;
    bool timber=material==Wood||material==Bark||material==Blind;
    vec2 plane=paintPlane(p,n);
    if(timber)plane=plane.yx;
    if(plant)plane=vec2(p.x+.643*p.z,.31*p.z+p.y-.397*p.x);
    vec2 size=plant?vec2(6.6,17.6):timber?vec2(3.91,15.7):vec2(5.9,19.3);
    vec3 dab=loadedDab(plane*size);
    if(person)dab=vec3(0.);
    float sunlit=smoothstep(.026,.74,lambert)*visibilityFactor;
    float warm=sat(sunlit*daylight*(1.-overcast)+local*.89+luma(emission));
    float value=luma(c);
    // Complementary strokes remain separate at close range. Sky bounced onto
    // shadowed walls is violet, sun-facing edges carry ochre and pale yellow.
    vec3 ochre=vec3(.953,.523,.091);
    vec3 violet=vec3(.289,.289,.712);
    vec3 pigments=mix(violet,ochre,warm);
    if(plant){
        pigments=mix(pigments,mix(vec3(.089,.373,.443),vec3(.879,.824,.159),warm),.61);
        pigments=mix(pigments,vec3(.973,.458,.589),season.x*(material==Blossom?.69:0.));
    }
    vec3 mixed=mix(vec3(value),c,1.142);
    float underpaint=(masonry?.306:.215)*(1.-.82*smoothstep(.55,1.28,value));
    vec3 tint=pigments*(.292+.873*value);
    mixed=mix(mixed,tint,underpaint);
    float grazing=1.-abs(dot(v,n));
    mixed+=base*(.49*grazing+.51*warm)*sunlight.rgb*.059;
    vec3 fleck=mix(vec3(.11,.33,.48),vec3(.85,.608,.197),warm);
    mixed+=((.37+.51*value)*fleck+vec3(.074,.061,.044))*dab.b*.59;
    mixed+=vec3(.41,.144,-.123)*dab.b*.286*(.34+.66*daylight);
    mixed+=vec3(.157,.142,.114)*dab.g*(.347+.739*daylight);
    mixed+=vec3(.041,.016,-.008)*dab.r*warm;
    if(material==Tile)mixed+=vec3(.012,.044,.09)*(.28+.72*daylight);
    if(material==Hill||material==Pine)mixed=mix(mixed,sky.rgb,.21);
    if(detail)mixed=mix(c,mixed,.26);
    if(person){
        float wrap=smoothstep(-.42,.59,dot(n,vec3(-.366,.893,.261)));
        mixed*=.94+.131*wrap-.17*grazing;
        vec3 bounce=material==ActorSkin?vec3(.159,.144,.117):vec3(.049,.081,.12);
        mixed+=bounce*smoothstep(.04,.67,luma(base))*(.34+.66*daylight)*(.63+.43*wrap);
    }
    float distanceToEye=length(p-eye);
    float veil=daylight*(1.-exp(-max(0.,distanceToEye-9.)*sky.w*.013));
    mixed=mix(mixed,mix(vec3(.521,.596,.928),sky.rgb,.49),veil*.37);
    return fog(max(vec3(0.),mix(c,mixed,artAmount())),p);
}

vec3 artSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    if(style==1||style==3){
        vec3 lit;
        if(style==1)lit=celSurface(c,base,p,n,v,lambert,shade,visibilityFactor,local,emission,ao,material,plant);
        else lit=oilSurface(c,base,p,n,v,lambert,visibilityFactor,local,emission,material,plant);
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
    vec2 cloudUV=rayDir.xz/(.285+altitude)*vec2(.089,.123)-flow.zw*.0018;
    float field=.66*texture(surface,cloudUV).r+.34*texture(surface,cloudUV*2.61+.076).r;
    float sunRadius=distance(rayDir,sun.xyz);
    float moonRadius=distance(rayDir,moon.xyz);
    float clarity=1.-overcast;
    if(style==3){
        vec2 plane=rayDir.xz/(1.+altitude)-flow.zw*.00047;
        vec3 dab=loadedDab(plane*vec2(44.,162.));
        float glow=daylight*clarity*exp(-2.17*sunRadius);
        vec3 separation=mix(vec3(.136,.281,.52),vec3(.898,.529,.17),warmth);
        vec3 paint=mix(c,sky.rgb,.12*clarity*altitude);
        paint+=dab.b*(separation*.307+.104)*(.39+.61*daylight);
        paint+=dab.g*vec3(.132,.112,.092);
        paint+=dab.r*glow*vec3(.136,.053,.007);
        return mix(c,paint,artAmount());
    }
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
    // Leave a warm strip of unpainted sky above the eaves.
    float dark=1.-daylight;
    float bank=smoothstep(.018,.658,altitude+.087*(field-.5));
    float clouds=bank*(.145*overcast+.131*dark+.133)*(field-.51);
    float ink=.003+.128*dark+.021*overcast+(.071+.113*overcast+.233*dark)*bank+clouds;
    vec3 tint=mix(vec3(.004,.036,.051),vec3(.002,.106,.173),dark)*(.39+bank);
    tint+=vec3(.132,.074,.009)*warmth*clarity*(1.-bank);
    vec3 skyWash=washPigment(ink,tint);
    skyWash=mix(skyWash,vec3(.969,.461,.252),solar*.95);
    return mix(skyWash,vec3(1.),lunar);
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
    if(style==3){
        // Lengthwise streaks break the reflected facades into flat patches.
        vec3 dab=loadedDab(st*vec2(1.79,8.74));
        float light=smoothstep(.204,.739,luma(c));
        vec3 tide=mix(vec3(.032,.179,.328),vec3(.176,.637,.604),daylight);
        vec3 gold=vec3(.983,.542,.118)*(.42+.58*warmth);
        vec3 glints=gold*max(.0,dab.b)*(.47+light);
        vec3 paint=mix(c,tide,.24*(1.-light));
        paint+=vec3(.134,.204,.337)*dab.g;
        paint+=glints*(.27+.73*daylight)+lip*vec3(.096,.151,.211);
        return mix(c,paint,artAmount());
    }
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
    // Short horizontal breaks and strips of bare paper interrupt the vertical
    // reflections. The same drifting marks carry a little ochre from the lamps.
    float dark=1.-daylight;
    float reflection=1.-smoothstep(.212,.953,luma(c));
    vec2 trail=texture(surface,st*vec2(.167,3.58)+flowMark*.047).rg-.5;
    float gap=smoothstep(.078,.217,trail.x+.6*trail.y+.61*(flowMark.g-.5));
    float streak=smoothstep(.158,.269,trail.y+.59*trail.x)*near;
    float ink=.018+.148*dark+.322*reflection+.052*(1.-shadowFactor);
    ink+=.073*(flowMark.x-.5)+.174*streak+.114*lip-.283*gleam;
    ink=mix(ink,.009+.119*dark,gap*near*.65);
    ink=mix(ink,.022+.121*dark,.75*depthFade);
    float gold=smoothstep(.022,.231,c.r-c.g);
    vec3 tint=mix(vec3(.013,.111,.108),vec3(.001,.088,.146),dark);
    tint*=.48+.42*reflection+.21*flowMark.x-.279*gap;
    tint=mix(tint,vec3(.298,.157,.022),gold*(.61+.35*streak));
    return washPigment(sat(ink),tint);
}
