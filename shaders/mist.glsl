// The real camera and the virtual cameras behind water, paving and the
// garden pool share the colour and extinction of one suspended medium.
// Photographic radiance is linear HDR. The painted passes work in pigment.
vec3 mistColour(vec3 dir){
    float front=sat(dot(dir,key.xyz));
    float beam=front*front;
    beam*=beam;
    beam*=beam;
    float light=beam*(1.-.78*overcast);
    float glow=warmth*(1.-.53*overcast);
    if(style==0){
        vec3 night=vec3(.036,.073,.132)+light*vec3(.059,.079,.088);
        vec3 day=mix(vec3(.322,.429,.487),vec3(.492,.369,.246),glow);
        day+=vec3(.254,.201,.136)*light;
        return mix(night,day,daylight);
    }
    vec3 night=vec3(.225,.331,.489)+light*vec3(.173,.193,.214);
    vec3 day=mix(vec3(.697,.811,.827),vec3(.915,.744,.537),glow);
    if(style==2){
        day=mix(vec3(.844,.783,.679),mix(day,vec3(.572,.818,.764),.22),settings.y);
        night=mix(vec3(.396,.417,.448),night,settings.y);
    }
    if(style==3){
        night*=vec3(.71,.86,1.079);
        day*=vec3(.937,.957,1.);
    }
    return mix(night,day+vec3(.143,.121,.095)*light,daylight);
}

#ifdef MIST_POST
// Preintegrated hemispherical visibility is trilinear and continuous at a
// doorway, even if the floor above the player has overhanging balconies.
uniform sampler3D mistOpening;
vec3 riverMist(vec3 scene,vec2 coords,float z){
    if(climate.w<=.0001||z<.77)return scene;
    // Reconstruct distance in metres, also for the shifted ink film gate.
    vec4 rayPoint=invVP*vec4(2.*coords-1.,1.,1.);
    vec3 delta=(rayPoint.xyz-rayPoint.w*eye)*z;
    float distanceToHit=length(delta);
    vec3 dir=delta/max(.01,distanceToHit);
    float span=clamp(distanceToHit-1.55,.0,65.);
    if(span<.001)return scene;
    float densityScale=style==0?mix(.053,.039,daylight):.052;
    float concentration=climate.w*densityScale*smoothstep(0.,style==0?7.2:5.5,span);
    vec3 source=mistColour(dir);
    vec3 glow=vec3(.258,.098,.032)*lampPower;
    if(style==2)glow=mix(vec3(.108)*lampPower,glow,settings.y);
    float through=1.;
    vec3 radiance=vec3(0.);
    int count=modes.w==2?6:modes.w==1?4:3;
    // Quadratic intervals favour the first few metres. Do not jitter these
    // locations in screen space. Discrete samples would glitter while walking.
    for(int i=0;i<count;++i){
        float t=(float(i)+.5)/float(count);
        float reach=1.55+span*t*(.38+.62*t);
        float width=span*(.38+1.24*t)/float(count);
        vec3 p=eye+dir*reach;
        vec2 w=p.xz-flow.zw*.224;
        vec2 vapour=textureLod(surface,w*vec2(.0127,.0084)+p.y*vec2(.022,.047),2.).rg;
        float fold=textureLod(surface,w.yx*vec2(.011,.035)+p.y*vec2(-.053,.08)
                              +.16*vapour+.0017*flow.wz,2.).r;
        float cloud=.61*vapour.r+.39*fold;
        float height=3.81+9.4*(cloud-.5);
        float bank=exp(-.303*max(.0,p.y-height));
        float density=mix(.043,bank,.957)*(.426+1.162*smoothstep(.318,.663,cloud));
        // Thin curling ribbons collect just above the water.
        float canal=1.-smoothstep(2.8,5.8,abs(p.x));
        float sheet=p.y-(.61+.76*(vapour.g-.5)+1.34*(fold-.5));
        density+=canal*exp(-3.62*sheet*sheet)*(.193+2.69*fold);
        vec3 volume=(p+vec3(29.,1.,56.))/vec3(58.,14.,112.);
        vec4 openSky=textureLod(mistOpening,volume.xzy,0.);
        float outside=smoothstep(.447,.504,max(max(abs(volume.x-.5),abs(volume.z-.5)),volume.y-.5));
        float uncovered=mix(smoothstep(.006,.24,openSky.w),1.,outside);
        float sunlit=mix(sat(.6*openSky.w+dot(openSky.xyz,key.xyz)),1.,outside);
        float local=0.;
        if(lampPower>.001)local=textureLod(irradiance,volume,0.).r;
        float shelter=mix(.092,1.,uncovered);
        float extinction=concentration*width*density*shelter;
        float transmit=exp(-extinction);
        vec3 scattering=source*(.78+.126*uncovered+.183*sunlit);
        scattering+=glow*smoothstep(.024,1.4,local);
        radiance+=through*(1.-transmit)*scattering;
        through*=transmit;
    }
    // Keep saturated lamp cores from punching straight through a thick bank.
    if(style==0)scene/=1.+.45*(1.-through)*(1.-through)*max(scene-1.,0.);
    return through*scene+radiance;
}
#else
// A planar reflection has two legs. Only integrate the segment above its
// plane here. The main post pass adds the leg from the surface to the eye.
vec3 reflectedMist(vec3 c,vec3 p){
    if(passID!=2||climate.w<=.0001)return c;
    float rise=max(.0,p.y-extra.y);
    vec3 d=p-eye;
    float dist=max(.001,length(d));
    float path=dist*sat(rise/max(.001,d.y));
    float optical=path*.047*climate.w/(1.+.078*rise);
    return mix(mistColour(d/dist),c,exp(-optical));
}
float skyMistDepth(float altitude){
    return 4.3*climate.w/(1.+4.9*max(.0,altitude));
}
vec3 reflectedSkyMist(vec3 c,vec3 dir){
    if(passID!=2||climate.w<=.0001)return c;
    return mix(mistColour(dir),c,exp(-skyMistDepth(dir.y)));
}
#endif
