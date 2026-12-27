// Colour ink. Lay broad stains in the object's plane, then load the brush
// again only at a shadow break or the end of a stroke. Pigment is RGB here.
// The paper/outline pass uses its luminance to compute the water spread.
vec3 inkAir(float altitude){
    vec3 horizonWash=mix(vec3(1.,.839,.546),vec3(.39,.788,.784),altitude);
    horizonWash=mix(horizonWash,vec3(.983,.578,.265),warmth*(1.-altitude)*.72);
    vec3 air=mix(mix(vec3(.239,.388,.532),vec3(.083,.219,.378),altitude),horizonWash,daylight);
    return mix(air,mix(vec3(.209,.332,.439),vec3(.66,.771,.696),daylight),overcast*.78);
}

// Layered mineral washes. The longer strokes run downhill with shorter
// stipples between them. Fold direction and low fog are in world space.
vec3 washHill(vec3 p,vec3 n,float dist,bool pine){
    float distant=smoothstep(21.,147.,dist);
    vec2 face=vec2(p.x+.764*p.z-.39*p.y,p.y+.137*p.z);
    vec2 fold=texture(surface,face*vec2(.014,.0071)).rg-.5;
    vec2 marks=texture(surface,face*vec2(.063,.0091)+fold*.129).rg-.5;
    float slope=.5+.39*n.x-.26*n.z-.19*n.y+.62*fold.r;
    float ridge=smoothstep(.176,.416,slope+.14*marks.g);
    float crack=smoothstep(.106,.328,marks.r+.134*marks.g+.193*fold.g);
    float light=sat(.527+.348*n.y+.317*fold.r+.15*marks.g-.268*ridge);
    vec3 green=mix(vec3(.078,.234,.244),vec3(.262,.576,.488),light);
    vec3 blue=mix(vec3(.136,.313,.461),vec3(.387,.648,.643),light);
    vec3 grass=mix(green,blue,distant+.16*season.w);
    grass+=vec3(.306,.218,.061)*season.z*light;
    grass=mix(grass,vec3(.773,.886,.809),season.w*smoothstep(.54,.94,n.y+fold.r));
    grass*=1.-(.171+.128*ridge)*crack-.047*marks.x;
    if(pine)grass*=.73;
    vec3 paint=mix(grass*vec3(.384,.507,.681),grass,daylight);
    paint+=vec3(.114,.057,.02)*warmth*daylight*light;
    float height=p.y+5.7*fold.r+3.2*fold.g;
    float foot=1.-smoothstep(2.,15.+12.*distant,height);
    float vapor=texture(surface,vec2(.0027*face.x,.051*p.y)-flow.zw*.00019).r;
    float mist=smoothstep(.418,.712,vapor+.23*foot)*foot;
    // Bound heavy-rain fog so the rear skyline keeps its blue separation.
    float depth=.056+distant*(.148+.354*artParams.w)+.107*overcast+
                .174*sat(.008*dist*(sky.w-1.));
    float veil=1.-(1.-depth)*(1.-.38*mist-.212*foot);
    vec3 air=inkAir(.37+.258*distant);
    air=mix(air,vec3(.434,.637,.715),overcast*.51*daylight);
    return mix(paint,air,veil);
}

vec3 washSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                 float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    bool person=kind==-2;
    bool lamp=material==Lantern||material==Glow;
    bool foliage=plant||material==WaterPlant||material==Petal||material==Bamboo;
    bool stone=material==Rock||material==Trim;
    bool road=material==Paving;
    bool plaster=material==Plaster;
    bool brick=material==Bricks||material==BlueBrick;
    bool wood=material==Wood||material==Blind||material==Lacquer||material==Bark||material==Canopy;
    float dist=length(p-eye);
    if(material==Hill||material==Pine)return washHill(p,n,dist,material==Pine);
    float nearMark=1.-smoothstep(5.,25.,dist);
    float edge=1.-sat(abs(dot(n,v)));
    float albedo=luma(base);
    vec2 q=foliage?p.xz*.73+vec2(.31,.56)*p.y:paintPlane(p,n);
    vec2 tide=texture(surface,mat2(.094,.032,-.046,.116)*q).rg-.5;
    vec2 bristle=texture(surface,vec2(q.x*.63+q.y*.085,q.y*.26)+tide.gr*.134).rg-.5;
    float pool=.8*tide.x+.46*tide.y+.34*bristle.y;
    float load=smoothstep(-.115,.136,pool+.56*bristle.x);
    float grain=.093*pool+.068*bristle.x;
    float lam=smoothstep(-.32,.6,lambert+.21*pool);
    float footprint=min(.46,.71*fwidth(visibilityFactor));
    float soft=max(.33,footprint),hard=max(.18,footprint);
    float lit=smoothstep(.5-soft,.5+soft,visibilityFactor)*(.14+.86*lam);
    // Wide banks of glazing, a crisp seam at the end of the shadow and
    // a second fresh stroke on the sunny side.
    float sunlit=mix(.45,lit,1.-.72*overcast);
    float castInk=(1.-smoothstep(.46-hard,.46+hard,visibilityFactor+.47*pool))*daylight*(1.-overcast);
    float upFacing=sat(.53+.46*n.y+.48*pool);
    float keyLight=sat(.195+.539*sunlit+.311*upFacing+grain);
    float wick=smoothstep(.027,.68,local);
    vec3 paint=base;
    if(person){
        float wrap=dot(n,vec3(-.41,.876,.225));
        float band=.52*smoothstep(-.21,.12,wrap)+.48*smoothstep(.37,.67,wrap);
        float turn=.61+.26*band+.19*keyLight-.151*edge;
        paint=base*turn*(.86+.17*shade);
        paint+=vec3(.093,.129,.136)*(.36+.64*band)*(.31+.69*albedo);
        if(material==ActorHair)paint=base*(.55+.52*band)+vec3(.081,.046,.054)*band;
        if(material==ActorSkin){
            float skin=smoothstep(.133,.438,albedo);
            paint=base*(.86+.148*band)+vec3(.135,.071,.052)*skin;
        }
        if(material==ActorBoot)paint=base*(.79+.24*band)+vec3(.18,.113,.061);
        if(material==Gold)paint=mix(vec3(.57,.267,.088),vec3(.992,.821,.325),sat(albedo+.27*band));
    }else if(foliage){
        // Layer two or three broad strokes per bough, with sparse darker
        // marks inside them. Petals keep a warm core even in silhouette.
        vec2 fleck=texture(surface,vec2(q.x*1.15,q.y*.84)+tide*.36).rg-.5;
        float planes=.48+.27*n.y+.68*pool+.37*(shade-1.)+.14*(sunlit-.5);
        float leaves=planes+.43*bristle.x+.298*fleck.y;
        float halfTone=smoothstep(.243,.436,leaves);
        float tip=smoothstep(.614,.745,leaves);
        float bloom=material==Blossom?season.x:material==Petal?1.:0.;
        vec3 root=season.x*vec3(.077,.254,.158)+season.y*vec3(.043,.226,.163)+
                  season.z*vec3(.405,.088,.093)+season.w*vec3(.143,.264,.317);
        vec3 middle=season.x*vec3(.383,.604,.134)+season.y*vec3(.166,.532,.305)+
                    season.z*vec3(.905,.343,.056)+season.w*vec3(.423,.609,.618);
        vec3 sunTip=season.x*vec3(.776,.853,.236)+season.y*vec3(.616,.807,.196)+
                    season.z*vec3(1.,.741,.109)+season.w*vec3(.913,.892,.713);
        root=mix(root,vec3(.544,.108,.237),bloom);
        middle=mix(middle,vec3(.958,.381,.536),bloom);
        sunTip=mix(sunTip,vec3(1.,.766,.725),bloom);
        paint=mix(mix(root,middle,halfTone),sunTip,tip);
        float dotting=smoothstep(.17,.293,.78*fleck.g+.65*fleck.r+.38*bristle.r);
        paint*=1.-dotting*(.267+.31*load)*(.47+.53*nearMark);
        paint=mix(paint,base,.082)+grain;
        if(material==Willow)paint*=vec3(.883,.93,.84);
    }else if(plaster||road||brick||stone){
        // Warm sizing shows through the plaster. Blue-grey step faces and a
        // darker earth-colour street separate the walls from the waterline.
        vec3 lightPigment=plaster?vec3(.979,.849,.566):
                          road?vec3(.916,.769,.537):stone?vec3(.911,.808,.624):vec3(.562,.59,.485);
        vec3 shadePigment=plaster?vec3(.668,.685,.575):
                          road?vec3(.502,.514,.479):stone?vec3(.367,.452,.459):vec3(.209,.324,.341);
        if(material==BlueBrick)lightPigment=vec3(.563,.631,.622);
        float brush=sat(.154+.63*sunlit+.28*upFacing-.089*castInk+grain);
        paint=mix(shadePigment,lightPigment,brush);
        float stain=1.-smoothstep(.05,.64,p.y-1.+.276*pool);
        if(plaster||brick)paint=mix(paint,paint*vec3(.55,.707,.668),stain*.55);
        float joint=smoothstep(.103,.289,1.-shade);
        float streak=joint*(.12+.427*load)*(.65+.35*nearMark);
        paint*=1.-streak-.074*castInk+.46*(shade-1.)+.092*pool;
        paint+=vec3(.63,.53,.22)*max(0.,shade-1.05);
        if(road){
            float curb=1.-smoothstep(.05,.56,abs(abs(p.x)-4.10)+.23*pool);
            paint=mix(paint,vec3(.287,.401,.174),curb*load*.51);
            float fallen=smoothstep(.078,.292,base.r-base.g);
            paint=mix(paint,base,fallen);
        }
        paint=mix(paint,paint*vec3(.44,.512,.57)+.487*c,wetness*.83);
    }else if(wood||material==Tile){
        bool tile=material==Tile;
        bool bark=material==Bark;
        vec2 fiber=tile?q.yx:q;
        if(!tile&&!bark)fiber=woodStroke(p,n,abs(n.y)>.53?q:q.yx).yx;
        vec2 hair=texture(surface,fiber*vec2(2.61,.143)+.041*tide.gr).rg-.5;
        float drag=smoothstep(.0,.216,hair.y+.39*hair.x+.21*tide.x);
        float split=smoothstep(.087,.193,bristle.r+.516*tide.r)*drag;
        float grainBand=smoothstep(.22,.78,keyLight+.32*hair.x);
        if(tile)paint=mix(vec3(.058,.076,.103),vec3(.233,.35,.377),grainBand);
        else if(bark)paint=mix(vec3(.177,.109,.087),vec3(.599,.367,.166),grainBand);
        else{
            vec3 ochre=vec3(.45,.218,.083)+vec3(.386,.383,.288)*albedo;
            paint=mix(vec3(.159,.079,.068),ochre,grainBand);
            if(material==Lacquer)paint=mix(paint,vec3(.77,.139,.064),.43);
            paint=mix(paint,base,.32);
        }
        paint*=1.-.106*castInk+.69*(shade-1.)+.39*pool+.19*bristle.x-.204*drag;
        paint+=vec3(.283,.208,.114)*nearMark*split*(1.-.53*artParams.z);
        if(tile)paint+=vec3(.328,.357,.341)*smoothstep(1.085,1.247,shade);
    }else if(material==Window||material==ArtGlass){
        float litGlass=smoothstep(.184,.82,luma(c));
        paint=mix(vec3(.123,.138,.16),mix(vec3(.346,.609,.627),vec3(1.,.724,.243),lampPower),litGlass);
        paint=mix(paint,base,.23)+emission*.158;
    }else if(material==Sign||material==Tablet){
        paint=mix(vec3(.112,.065,.046),vec3(1.,.842,.489),smoothstep(.213,.714,albedo)*shade);
    }else if(material==Pool){
        paint=mix(vec3(.033,.36,.354),vec3(.278,.77,.658),smoothstep(.12,.555,luma(base)))+.19*(base-luma(base));
    }else{
        paint=.063+base*(.587+.452*keyLight)*shade+grain;
        paint=mix(vec3(luma(paint)),paint,1.16);
    }
    // Keep the snow blue and the noon sky coloured. The warm unpainted
    // paper is reserved for individual flecks and the lit edge of a roof.
    if(!person&&!foliage&&!lamp&&material!=Window&&material!=Sign){
        float snow=season.w*smoothstep(.63,.941,albedo)*smoothstep(.28,.89,n.y)*(1.-.73*wetness);
        paint=mix(paint,mix(vec3(.367,.57,.64),vec3(.97,.924,.741),keyLight),snow);
    }
    paint*=ao*(1.-.072*overcast);
    vec3 night=paint*vec3(.397,.558,.76)+vec3(.026,.059,.126)*(.51+.49*upFacing);
    if(person){
        float skin=material==ActorSkin?1.:0.;
        night=mix(night,paint,.25+.37*skin);
    }
    if(material==Window||material==ArtGlass)night=mix(night,paint,smoothstep(.156,.62,luma(emission)));
    paint=mix(night,paint,daylight);
    paint+=vec3(.068,.024,-.019)*warmth*daylight*sunlit*(1.-overcast);
    paint=mix(paint,paint*vec3(1.08,.95,.76)+vec3(.442,.191,.026),wick*(person?.58:.89)*ao);
    if(lamp){
        float silk=sat(.712*base.g+(.192+.62*lampPower)*(1.-edge)*(1.-edge));
        vec3 red=mix(vec3(.85,.076,.038),vec3(1.,.79,.154),silk);
        red=mix(red,vec3(.196,.072,.048),1.-smoothstep(.43,.816,base.r));
        red*=.981+.867*(shade-1.)+.144*pool;
        paint=material==Glow?mix(vec3(.961,.527,.104),vec3(1.,.897,.375),lampPower):red;
    }
    float depthRate=mix(.0046,.0158,artParams.w)*(.71+.29*sky.w);
    float lowMist=1.-smoothstep(.31,5.3+pool*1.43,p.y);
    float veil=1.-exp(-max(0.,dist-5.)*depthRate*(1.+.49*lowMist));
    veil*=1.-.131*overcast;
    if(lamp)veil*=.68;
    vec3 air=inkAir(.32+.31*smoothstep(1.,17.,p.y));
    return mix(clamp(paint,.014,1.1),air,veil);
}

// Separate the cloud mass and a thin rim of fresh paint. The brush is laid on
// the sky hemisphere, so the edge stays put when the viewer turns.
vec3 washSky(vec3 r,float cloud,float solar,float lunar){
    float h=sat(r.y);
    float clear=1.-overcast;
    float height=smoothstep(.0,.487,h+.048*(cloud-.5));
    vec3 upper=mix(vec3(.036,.129,.286),vec3(.083,.565,.772),daylight);
    upper=mix(upper,vec3(.393,.432,.63),daylight*warmth*.89);
    upper=mix(upper,inkAir(.98)*.81,overcast);
    vec3 skyPaint=mix(inkAir(.26),upper,height);
    vec2 v=r.xz/(.33+h)-flow.zw*.0021;
    vec2 rows=texture(surface,v*vec2(.09,.063)).rg-.5;
    float shape=cloud+.21*rows.x+.088*rows.y+.055*overcast;
    float bank=smoothstep(.035,.14,h)*(1.-.61*height);
    vec3 cloudInk=mix(vec3(.23,.422,.564),vec3(.997,.853,.551),daylight);
    vec3 top=mix(vec3(.451,.656,.744),vec3(1.,.942,.719),daylight);
    float ridge=smoothstep(.554,.572,shape)-smoothstep(.566,.589,shape);
    float wash=smoothstep(.524,.571,shape);
    skyPaint=mix(skyPaint,mix(cloudInk,top,smoothstep(.514,.655,shape)),bank*(.66*wash+.318*ridge));
    skyPaint+=vec3(.153,.078,.015)*daylight*clear*exp(-distance(r,sun.xyz)*4.8);
    skyPaint+=vec3(.076,.139,.176)*(1.-daylight)*clear*exp(-distance(r,moon.xyz)*4.1);
    skyPaint=mix(skyPaint,vec3(1.,.377,.106),solar);
    return mix(skyPaint,vec3(1.,.92,.645),lunar);
}
vec3 washWater(vec3 c,vec2 st,vec3 n,vec2 current,float nearMark,float shadow,float fogAmount){
    float value=sat(luma(c));
    vec2 thread=texture(surface,st*vec2(.113,1.95)+current*.098).rg-.5;
    float wave=.57*thread.y+.62*thread.x+.67*(current.g-.5);
    float stroke=smoothstep(.132,.235,wave)*nearMark;
    vec3 deep=mix(vec3(.037,.191,.323),vec3(.043,.379,.416),daylight);
    vec3 light=mix(vec3(.084,.456,.529),vec3(.224,.74,.678),daylight);
    vec3 river=mix(deep,light,sat(.092+.84*value+.17*shadow+.36*(current.x-.5)));
    vec3 paint=mix(river,c,.354+.17*smoothstep(.394,.817,value));
    float gold=smoothstep(.018,.194,c.r-c.g);
    paint=mix(paint,vec3(.978,.559,.106),gold*(.41+.363*stroke));
    paint*=1.-.314*smoothstep(.084,.17,-wave);
    // A fine broken glint follows the far side of each dark stroke.
    float curve=st.y*3.48+.27*sin(st.x*2.32+.76*st.y)+.21*current.x;
    float edge=abs(fract(curve)-.5);
    float width=clamp(fwidth(curve)*.58,.012,.314);
    float pen=(1.-smoothstep(.019,.052+width,edge))*smoothstep(.477,.688,current.g);
    pen*=1.-smoothstep(.15,.33,width);
    float fleck=smoothstep(.137,.179,n.z+.071*current.r);
    float load=sat(.81*pen+.51*stroke+fleck)*nearMark;
    vec3 foam=mix(vec3(.578,.834,.818),vec3(.998,.925,.646),daylight);
    paint=mix(paint,mix(foam,vec3(1.,.803,.342),gold),load);
    return mix(paint,inkAir(.54),fogAmount*.64);
}
