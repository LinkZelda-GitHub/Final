// The thin line is drawn on the geometry. A second wider stroke dips in
// and out according to local brush pressure, especially under a roof.
float inkEdge(vec2 d,float center,float conversion,float size){
    vec2 x=vec2(d.x,0.)*size,y=vec2(0.,d.y)*size;
    vec2 a=vec2(texture(depthMap,uv+x).r,texture(depthMap,uv+y).r)-center;
    vec2 b=vec2(texture(depthMap,uv-x).r,texture(depthMap,uv-y).r)-center;
    vec2 jump=(a+b)*conversion;
    // Suppress the far side of shared boundaries: the foreground contributes
    // most of the line. Thin branches still get a little ink on the outside.
    vec2 mark=smoothstep(vec2(.016),vec2(.121),jump);
    mark+=.79*smoothstep(vec2(.127),vec2(.47),-jump);
    return sat(max(mark.x,mark.y)+.329*min(mark.x,mark.y));
}

vec3 inkFinish(vec3 c,vec3 glow,float z,vec4 normals){
    float skin=strokeTag(normals.a,.64),cloth=strokeTag(normals.a,.72);
    float figure=skin+cloth;
    float lamp=strokeTag(normals.a,.87);
    float water=strokeTag(normals.a,.12);
    float blank=strokeTag(normals.a,.51);
    float leaf=strokeTag(normals.a,.28);
    float paperSky=1.-step(.06,normals.a);
    float wet=artParams.z;
    float dark=1.-daylight;
    float scale=clamp(screen.y/826.,.74,2.);
    float fade=1.-smoothstep(4.,36.,z);
    // Keep brush pressure attached to the scene during camera movement.
    vec4 q=invVP*vec4(uv*2.-1.,1.,1.);
    vec3 point=eye+z*(q.xyz-eye*q.w);
    vec2 ground=vec2(dot(point,vec3(1.,.367,.733)),dot(point,vec3(-.487,1.,.664)));
    float mip=max(0.,log2(max(z,.05)*139./screen.y));
    vec2 flowMark=textureLod(surface,ground*.217,mip).rg-.5;
    vec2 scratch=textureLod(surface,ground*.518+flowMark*.183,mip+.38).rg-.5;
    float load=smoothstep(-.224,.192,.77*flowMark.x+.59*flowMark.y+.42*scratch.x+.27*scratch.y);
    load=mix(load,.62,figure+paperSky);
    float drying=smoothstep(.107,.289,scratch.x+.49*flowMark.y+.21*scratch.y);
    vec2 sheet=gl_FragCoord.xy/512.;
    vec3 fibers=texture(surface,sheet).rgb-.5;
    vec2 striae=texture(surface,sheet*vec2(.81,4.26)+fibers.rg*.081).rg-.5;
    float grain=.062*fibers.x+.041*striae.y+.044*fibers.b;
    vec2 offset=mix(flowMark.gr+.51*scratch,fibers.rg,.31+.61*figure);
    vec2 p=uv+screen.zw*offset*(1.13+1.68*wet)*scale*(1.-.74*figure);
    vec4 wash=texture(inkMap,p);
    float slope=length(wash.ba);
    vec2 along=vec2(-wash.a,wash.b)/max(.056,slope);
    along=mix(along,vec2(.86,0.),water);
    vec2 pull=screen.zw*along*scale*(1.32+2.47*wet+water);
    vec2 drawn=.5*(texture(inkMap,p+pull).rg+texture(inkMap,p-pull).rg);
    float joint=sat(2.42*slope);
    vec2 bloom=mix(wash.rg,drawn,.14+.43*joint);
    c=mix(c,color(p),(.38+.197*wet)*(1.-.76*figure));
    float density=1.-sat(luma(c));
    float area=mix(bloom.r,bloom.g,.18+.126*leaf);
    float preserve=.823*skin+.648*cloth+.57*lamp;
    float spread=mix(.043,.292,wet)*(1.-preserve);
    float sediment=max(0.,bloom.r-bloom.g);
    float spill=max(0.,area-density);
    float inkDensity=density+(area-density)*spread+
        (.39*sediment+.41*spill)*wet*(1.-preserve)*(.79+.73*load);
    float strokeWidth=artParams.x;
    float press=mix(.41,1.,load)*(.48+.52*fade);
    float sep=clamp(scale*(1.55+2.64*press)*(.39+strokeWidth),1.,5.);
    float raw=texture(depthMap,uv).r;
    float conversion=z*(1./params.x-1./params.y);
    float hairline=inkEdge(screen.zw,raw,conversion,1.);
    float broad=inkEdge(screen.zw,raw,conversion,sep);
    vec2 stepX=vec2(screen.z,0.),stepY=vec2(0.,screen.w);
    vec3 dx=texture(normalMap,uv+stepX).rgb-texture(normalMap,uv-stepX).rgb;
    vec3 dy=texture(normalMap,uv+stepY).rgb-texture(normalMap,uv-stepY).rgb;
    float crease=smoothstep(.109,.468,max(dot(dx,dx),dot(dy,dy)));
    float rim=1.-smoothstep(.274,.753,normals.g);
    float pen=clamp(strokeWidth*1.87,0.,1.34);
    // The printed outer line carries more ink than the creases within.
    float broken=1.-.68*drying*(1.-.69*wet)*(1.-figure);
    float heavy=broad*press*broken*(1.04+.38*rim)*(1.-.58*leaf-.37*figure-.34*lamp);
    float fine=hairline*(.724+.263*load)*(1.-.714*leaf-.311*figure);
    float edge=max(fine,max(heavy,crease*(.364+.209*rim)*(1.-.84*leaf-.58*skin)));
    edge*=mix(.281,1.,exp(-max(0.,z-6.)*mix(.025,.091,artParams.w)));
    edge*=1.-.63*water-.42*paperSky;
    float brush=pen*(edge+joint*.316*spill*(1.-figure));
    float contact=(1.-ambientOcclusion(z))*(1.-paperSky-.74*leaf);
    float blackPool=smoothstep(.118,.263,contact+.085*(load-.5));
    brush+=mix(.31,.78,load)*blackPool*(1.-.76*figure)*sat(pen);
    inkDensity+=.312*contact;
    inkDensity+=grain*(.44+.74*joint+.67*inkDensity)*(1.-.72*figure);
    inkDensity-=(ambient.w-1.)*.38;
    // The darkest ink is a separate, almost opaque layer, never a global
    // desaturation. At zero tint the same drawing remains on warm paper.
    inkDensity=sat(inkDensity*mix(.697,1.107,artParams.y));
    float value=1.-inkDensity;
    vec3 paper=mix(vec3(1.,.935,.774),vec3(.771,.846,.909),dark*.72);
    vec3 neutral=mix(vec3(.045,.037,.061),paper,value);
    float glaze=settings.y*1.116;
    vec3 pigment=vec3(value)+(c-luma(c))*1.069;
    pigment+=vec3(.023,.009,-.021)*value;
    vec3 paint=mix(neutral,pigment,glaze);
    paint+=vec3(.144,.079,.013)*max(0.,glow.r-glow.g)*lampPower*sunlight.w*settings.y;
    vec3 soot=mix(vec3(.053,.035,.052),vec3(.035,.044,.097),dark);
    soot+=max(paint,vec3(0.))*.064*(1.-.58*load);
    return clamp(mix(paint,soot,sat(brush)),.011,1.);
}
