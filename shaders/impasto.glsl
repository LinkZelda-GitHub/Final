// Two sizes of impasto stay attached to the surface as the camera moves.
// Mips remove the fine bristles first. The larger strokes take over in depth.
uniform sampler2D paintMap;
float brushFrequency(){return mix(1.84,.44,artParams.z);}
float brushRelief(){return artParams.w*1.54;}
vec4 paintStrokes(vec2 p,float dist,float slope){
    p*=brushFrequency();
    vec2 warp=texture(surface,p*.092).rg-.5;
    vec2 st=p+vec2(.077*warp.g,.083*warp.r)+slope*vec2(0.,.043*sin(1.6*p.x+.5*p.y));
    vec4 a=texture(paintMap,st*.726);
    vec4 b=texture(paintMap,st*.231+vec2(.327,.251));
    float size=smoothstep(4.28,15.5,dist);
    vec4 marks=mix(a,b,.087+.914*size);
    marks.gba=2.*(marks.gba-.5);
    marks.b*=brushRelief();
    return marks;
}

vec3 oilSurface(vec3 c,vec3 base,vec3 p,vec3 n,vec3 v,float lambert,float shade,
                float visibilityFactor,float local,vec3 emission,float ao,int material,bool plant){
    bool person=kind==-2;
    bool lamp=material==Lantern||material==Glow;
    bool sign=material==Sign||material==Tablet;
    bool glass=material==Window||material==ArtGlass;
    bool timber=material==Wood||material==Bark||material==Blind||material==Lacquer;
    bool road=material==Paving;
    bool hills=material==Hill||material==Pine;
    bool plaster=material==Plaster;
    bool wall=plaster||material==BlueBrick||material==Bricks;
    bool stone=material==Rock||material==Trim||road;
    bool leafy=plant||material==WaterPlant||material==Petal||material==Bamboo;
    float dark=1.-daylight;
    float dist=length(p-eye);
    float albedo=luma(base);
    float value=luma(c);
    float sunlit=smoothstep(-.15,.61,lambert)*visibilityFactor*(1.-.86*overcast);
    float heat=smoothstep(.015,.619,local);
    float warm=sat(sunlit*daylight+local*1.07+luma(emission)*.84);
    vec2 plane=paintPlane(p,n);
    // Drag down plaster, along a timber and across the paving, with the
    // narrower end of each mark turned towards the top of a leaf.
    if(hills){
        // The hills rise in two rings. Expand the footprint towards each
        // crest to keep a dab legible on both shallow and steep slopes.
        vec2 ridge=p.xz*(1.+.47*p.y/max(1.,length(p.xz)));
        plane=mat2(.906,.423,-.423,.906)*ridge*vec2(.172,.194);
    }
    else if(road)plane*=vec2(1.446,.652);
    else if(material==Bark||plaster||material==Blind)plane=plane.yx*vec2(.71,1.14);
    else if(timber)plane=woodStroke(p,n,abs(n.y)>.66?plane:plane.yx)*vec2(.78,1.23);
    else if(material==Tile)plane*=vec2(.865,1.467);
    else if(leafy)plane=mat2(.86,.52,-.52,.86)*vec2(p.x+.634*p.z,p.y+.284*p.z-.42*p.x);
    else if(stone)plane*=vec2(1.15,.847);
    vec4 stroke=paintStrokes(plane,dist,leafy||stone?1.:.32);
    float seed=stroke.g;
    float raised=stroke.b;
    float load=stroke.a;
    float brush=stroke.r;
    float warmthMix=sat(warm+.07*load);
    vec3 gold=vec3(.998,.726,.113),lemon=vec3(1.,.901,.379);
    vec3 ultramarine=vec3(.086,.199,.469);
    vec3 blue=vec3(.158,.411,.627),violet=vec3(.314,.267,.54);
    // Local lamps colour the whole lit plane. Under the arcade let
    // patches of intense cobalt remain beside the golden patches.
    vec3 paint=mix(vec3(value),c,1.206);
    vec3 keyHue=mix(mix(violet,blue,.58),gold,warmthMix);
    float lift=(.11+.23*value)*(.46+.54*daylight);
    paint=mix(paint,keyHue*(.41+.83*value),.15)+lift*keyHue*.33;
    vec3 coolPaint=mix(ultramarine,blue,daylight*.78);
    vec3 warmPaint=mix(vec3(.821,.449,.119),lemon,warmthMix);
    float broken=.24,relief=.174;
    if(stone||wall){
        vec3 coolWall=mix(vec3(.046,.135,.391),vec3(.136,.372,.588),sat(1.47*albedo-.141));
        vec3 litWall=mix(vec3(.734,.301,.033),vec3(1.,.839,.158),sat(.391+.884*albedo));
        float pool=smoothstep(.066,.493,local+.103*load);
        vec3 blueHour=mix(coolWall,litWall,pool);
        blueHour*=.79+.34*albedo+.24*(shade-1.);
        if(road){
            // Alternating cobalt, turquoise and ochre arcs under the lights.
            vec3 cobbles=mix(vec3(.095,.196,.412),vec3(.443,.471,.57),.36+.432*brush);
            blueHour=mix(cobbles,vec3(.951,.588,.121),smoothstep(.021,.247,local+.047*load));
            blueHour*=.71+.36*shade;
            if(wetness>.01)blueHour=mix(blueHour,c,.58*wetness);
        }
        vec3 shadowPaint=mix(vec3(.224,.296,.506),vec3(.516,.607,.738),sat(albedo+.24*n.y));
        vec3 lightPaint=mix(vec3(.858,.569,.219),vec3(1.,.88,.535),sat(albedo+.17));
        vec3 outdoor=mix(shadowPaint,lightPaint,.138+.81*sunlit);
        vec3 tone=mix(blueHour,outdoor,daylight);
        paint=mix(paint,tone,road?.574:plaster?.646:.483);
        paint*=1.+.74*(shade-1.);
        paint+=vec3(.019,.046,.077)*(1.-warm);
        coolPaint=mix(ultramarine,vec3(.28,.708,.779),smoothstep(-.91,-.21,seed));
        warmPaint=mix(vec3(.839,.386,.105),lemon,smoothstep(.06,.97,seed));
        broken=road?.782:plaster?.306:.455;
        relief=road?.307:.253;
    }else if(hills){
        // Scumble the sunlit ridge across the cooler base wash.
        float slope=sat(.29+.45*n.y-.42*n.x+.34*n.z+.157*load);
        coolPaint=mix(ultramarine,vec3(.068,.29,.378),daylight);
        warmPaint=mix(vec3(.217,.526,.398),vec3(.846,.627,.194),season.z);
        warmPaint=mix(warmPaint,vec3(.833,.864,.807),season.w);
        warmPaint=mix(ultramarine,warmPaint,daylight);
        paint=mix(paint,mix(coolPaint,warmPaint,slope),.346);
        if(material==Pine)paint*=.692;
        broken=.537;
        relief=.268;
    }else if(timber||material==Tile){
        float darkWood=1.-smoothstep(.157,.54,albedo);
        vec3 pigment=mix(vec3(.091,.136,.302),vec3(.932,.466,.091),smoothstep(.017,.627,local));
        paint=mix(paint,pigment,.17+.31*dark);
        paint*=1.-.097*darkWood;
        if(material==Tile)paint=mix(paint,blue,.25);
        coolPaint=material==Tile?ultramarine:vec3(.106,.121,.277);
        warmPaint=mix(vec3(.681,.337,.042),gold,warm);
        relief=.231;
        broken=.311;
    }else if(leafy){
        float pink=material==Blossom?season.x:material==Petal?1.:0.;
        vec3 leaves=mix(vec3(.038,.229,.25),vec3(.664,.76,.085),sat(.16+.289*n.y+.51*warm));
        leaves=mix(leaves,vec3(.927,.406,.064),season.z);
        leaves=mix(leaves,vec3(.902,.391,.597),pink);
        leaves=mix(leaves,vec3(.463,.708,.807),season.w);
        paint=mix(paint,leaves*(.52+.542*daylight)*shade,.451);
        coolPaint=mix(vec3(.031,.278,.236),vec3(.491,.122,.378),pink);
        coolPaint=mix(coolPaint,blue,season.w);
        warmPaint=mix(vec3(.782,.839,.147),vec3(.998,.694,.535),pink);
        warmPaint=mix(warmPaint,vec3(.892,.851,.61),season.w);
        broken=.547;
    }else if(glass){
        float brightness=smoothstep(.24,.977,value);
        paint=mix(paint,mix(vec3(.048,.144,.258),lemon,brightness),.533);
        warmPaint=lemon;
        broken=.139;
    }else if(lamp){
        float wick=smoothstep(.229,.92,value);
        paint=mix(paint,mix(vec3(.891,.169,.017),lemon,wick),.663*smoothstep(.171,.382,base.r));
        paint*=.49+.55*shade;
        coolPaint=vec3(.744,.223,.072);
        warmPaint=lemon;
        broken=.18;
    }
    // One brushful can cross a nearby hue without mixing neighbouring
    // pixels. A ridge and a groove occupy opposite ends of the same dab.
    float change=smoothstep(.064,.77,abs(seed));
    float glaze=sat(.62*warmthMix+.52*seed+.198);
    vec3 loaded=mix(coolPaint,warmPaint,glaze);
    float range=.471+.65*min(1.,value+.31*heat+.13*daylight);
    loaded*=range;
    if(road){
        // A lit paving stone picks up many more yellow strokes than a
        // blue slab under the awning. Keep a little of the opposite hue.
        float pool=smoothstep(.014,.206,local);
        float spots=smoothstep(-.48,.57,seed+.59*pool+.245*daylight*sunlit-.106);
        loaded=mix(coolPaint,warmPaint,spots)*(.542+.29*daylight+.317*pool+.178*sunlit);
        broken*=.89+.095*sunlit+.107*pool;
    }
    if(sign||person){
        paint=mix(c,paint,.186);
        if(person){
            float wrap=smoothstep(-.42,.59,dot(n,vec3(-.37,.89,.26)));
            float rim=1.-abs(dot(n,v));
            paint*=.891+.22*wrap-.12*rim;
            vec3 bounce=material==ActorSkin?vec3(.172,.154,.135):vec3(.087,.116,.223);
            paint+=bounce*smoothstep(.04,.67,albedo)*(.37+.63*daylight)*(.68+.46*wrap);
        }
    }else{
        paint=mix(paint,loaded,broken*brush*(.39+.74*change));
        paint+=(.068+.17*value)*load*(.43+.57*brush)*mix(vec3(.657,.819,1.),vec3(1.,.903,.583),glaze);
        paint+=raised*vec3(1.,.891,.739)*relief*(.58+.59*value+.18*daylight);
    }
    // The opaque pigments must sit underneath the shadows cast by feet,
    // pots and stalls. A cool glaze unifies adjacent dabs in the shade.
    if(road||stone||wall){
        paint*=mix(vec3(.17,.28,.47),vec3(1.),sat(ao));
        float shadow=daylight*(1.-visibilityFactor)*(1.-overcast);
        paint*=1.-vec3(.26,.195,.092)*shadow;
    }
    float veil=1.-exp(-max(0.,dist-4.7)*sky.w*(hills?.0063:.009));
    vec3 air=mix(mix(ultramarine,blue,.232),mix(blue,horizon.rgb,.46),daylight);
    paint=mix(paint,air,veil);
    return max(vec3(.009),mix(fog(c,p),paint,artAmount()));
}

vec3 oilSky(vec3 c,vec3 r,float field,float h,float sunRadius,float moonRadius){
    float dark=1.-daylight;
    // Project the signed direction. Clamping the elevation at zero
    // stretches the final row of brushstrokes vertically below the horizon.
    vec2 sphere=r.xz/max(.22,1.+r.y);
    vec2 skyFlow=sphere-flow.zw*.00042;
    vec2 twist=texture(surface,skyFlow*.34).rg-.5;
    vec2 q=skyFlow+twist.yx*vec2(.027,.032);
    q.y+=.046*sin(8.*q.x+q.y)+.033*sin(6.*q.y-4.*q.x);
    vec4 d=texture(paintMap,q*vec2(2.57,2.83)*brushFrequency());
    d.gba=d.gba*2.-1.;
    d.b*=brushRelief();
    float cloud=smoothstep(.491,.623,field+.061*d.a);
    vec3 azure=mix(vec3(.056,.26,.571),vec3(.038,.108,.332),smoothstep(.04,.688,h));
    azure+=mix(vec3(.009,.074,.081),vec3(.049,.069,.125),cloud)*(.47+.53*cloud);
    vec3 sunset=mix(vec3(.98,.614,.143),vec3(.255,.362,.637),smoothstep(.0,.58,h));
    vec3 day=mix(mix(vec3(.442,.807,.793),vec3(.093,.408,.821),smoothstep(.0,.61,h)),sunset,warmth);
    day=mix(day,vec3(1.,.872,.474),cloud*.56);
    vec3 paint=mix(azure,day,daylight);
    paint=mix(paint,c,.28+.369*overcast);
    vec3 relief=mix(vec3(.049,.145,.196),vec3(.176,.133,.059),daylight);
    paint+=d.a*relief*.711+d.b*vec3(.095,.104,.089);
    paint+=vec3(.181,.217,.104)*d.r*d.g*.284*daylight;
    // Star centres and their surrounding rings are distinct brush marks.
    // Project onto a disc to avoid a texture seam at the meridian.
    vec2 grid=sphere*10.7;
    vec2 keyCell=floor(grid);
    vec2 scatter=vec2(hash(keyCell+59.4),hash(keyCell+7.24))-.5;
    vec2 pos=fract(grid)-.5-.541*scatter;
    float radius=length(pos+vec2(d.a,d.g)*.027);
    float seed=hash(keyCell+43.21);
    float size=.023+.089*seed*seed;
    float rad=radius/size+.32*d.b;
    float spot=1.-smoothstep(.486,1.14,rad);
    float ring=smoothstep(.964,1.26,rad)*(1.-smoothstep(1.26,1.864,rad));
    float light=sat(spot*(.89+.19*d.a)+(.27+.226*d.g)*ring+.16*exp(-rad*.81));
    vec3 star=mix(vec3(.93,.683,.139),vec3(1.,.97,.708),sat(.71*spot+.32*d.a));
    float energy=dark*(1.-overcast)*smoothstep(.037,.197,h)*smoothstep(.11,.32,seed);
    paint=mix(paint,star,energy*light);
    vec3 gold=vec3(1.,.868,.366);
    float clear=1.-overcast;
    paint+=gold*daylight*exp(-sunRadius*4.74)*.57*clear;
    paint+=vec3(.347,.379,.326)*dark*clear*exp(-moonRadius*8.);
    paint=mix(paint,gold,daylight*clear*(1.-smoothstep(.028,.03,sunRadius)));
    paint=mix(paint,vec3(1.,.977,.712),dark*clear*(1.-smoothstep(.026,.03,moonRadius)));
    return mix(c,paint,artAmount());
}
vec3 oilWater(vec3 c,vec2 st,float dist,float lip,float lightBand){
    vec4 d=paintStrokes(st*vec2(.76,1.06),dist,0.);
    float light=smoothstep(.19,.634,luma(c));
    vec3 cobalt=mix(vec3(.036,.107,.339),vec3(.028,.231,.484),daylight);
    vec3 green=mix(vec3(.051,.352,.484),vec3(.273,.692,.616),daylight);
    vec3 gold=vec3(.997,.724,.139);
    float amber=smoothstep(.014,.29,c.r-c.g);
    vec3 stroke=mix(cobalt,green,sat(.5+.674*d.g+.216*light));
    stroke=mix(stroke,gold,sat(amber+.37*light*smoothstep(.216,.71,d.g)));
    vec3 paint=mix(c,stroke,.247+.465*d.r);
    paint+=d.b*vec3(.198,.213,.168)+d.a*mix(vec3(.081,.157,.213),vec3(.242,.191,.038),amber);
    float shine=lip*.267+lightBand*.532+.262*smoothstep(.551,.879,d.a);
    paint+=mix(vec3(.357,.584,.71),gold,sat(.174+amber+.266*light))*shine;
    return mix(c,max(vec3(.01),paint),artAmount());
}
