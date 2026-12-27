// Weighted sky coverage and bent directions are pre-integrated once per town.
// The sky radiance (and hence the light in every recess) remains time-dependent.
uniform sampler3D skyTransfer;
vec4 ambientProbe(vec3 p,vec3 n){
    vec3 q=(p.xzy+vec3(29.,56.,1.)+.193*n.xzy)/vec3(58.,112.,14.);
    vec4 skyTerm=texture(skyTransfer,q);
    vec3 beyond=abs(q-.5);
    float border=smoothstep(.46,.5,max(max(beyond.x,beyond.y),beyond.z));
    return mix(skyTerm,vec4(0.,.56,0.,1.),border);
}
float skyOpening(vec4 probe,vec3 n){
    return clamp(.5*probe.a+.84*dot(n,probe.xyz),.0,1.);
}
vec3 bouncedSky(vec3 p,vec3 n,vec4 probe){
    float opening=skyOpening(probe,n);
    float floorBounce=.5-.5*n.y;
    vec3 reflected=vec3(.215,.167,.117)*(.46+.54*daylight)*floorBounce;
    reflected*=.43+.57*probe.a;
    vec3 c=skyLight()*(.125+.881*opening+reflected);
    // Indirect fill from pale masonry on the opposite bank.
    c+=directLight()*(.031+.052*floorBounce)*(.36+.64*probe.a);
    return c;
}
vec3 schlick(vec3 reflectance,float cosAngle){
    return reflectance+(1.-reflectance)*fifth(1.-sat(cosAngle));
}
vec3 microfacet(vec3 f0,float roughness,vec3 n,vec3 v,vec3 l){
    vec3 h=normalize(l+v);
    float a=roughness*roughness;
    float a2=a*a;
    float nv=max(.025,dot(n,v)),nl=max(0.,dot(n,l));
    float nh=max(0.,dot(n,h)),vh=max(0.,dot(v,h));
    float den=nh*nh*(a2-1.)+1.;
    float d=a2/max(.000015,den*den);
    float lambdaV=nl*sqrt(nv*nv*(1.-a2)+a2);
    float lambdaL=nv*sqrt(nl*nl*(1.-a2)+a2);
    float g=.5/max(.0001,lambdaV+lambdaL);
    return schlick(f0,vh)*min(116.,d*g*nl);
}
vec3 bouncedSpecular(vec3 n,vec3 v,vec3 f0,float rough,vec4 probe){
    vec3 r=reflect(-v,n);
    float cut=skyOpening(probe,r);
    vec3 occ=mix(vec3(.13,.096,.075),skyLight()*.74,.49)*(.25+.51*probe.w);
    vec3 env=mix(occ,skyLight()*1.43,cut);
    if(!smallMirror&&rough<.31&&r.y>.0)env=mix(env,atmosphere(r,3.+8.*rough),cut*(1.-smoothstep(.0,.31,rough)));
    // The grazing Fresnel shoulder is occluded by broad microfacet lobes.
    vec3 fresnel=f0+(max(vec3(1.-rough),f0)-f0)*fifth(1.-sat(dot(n,v)));
    return fresnel*env*(1.-.70*rough);
}
vec3 lightFinish(Finish f,vec3 p,vec3 face,vec3 v,float ao,bool plant,bool translucent){
    vec3 n=f.normal;
    vec3 base=linearRGB(f.albedo);
    vec3 f0=mix(vec3(plant?.022:.037),base,f.metallic);
    float rough=f.rough;
    float lambert=dot(n,key.xyz);
    float ndl=max(.0,lambert);
#ifdef TRAVELER
    if(mat==ActorSkin)ndl=sat((lambert+.21)/1.21);
#endif
    if(plant)ndl=.16+.84*max(.0,lambert);
    // Skin wrap and leaf transmission already contribute to ndl. Where it
    // is zero, both direct BRDF lobes vanish. Skylight and lamps still apply.
    float shadow=visibility(p,face,ndl>0.);
    float visibilityTerm=shadow*(.28+.72*f.cavity);
    vec4 probe=ambientProbe(p,face);
    vec3 fill=bouncedSky(p,n,probe);
    float interior=roomLight(p,face);
    if(interior>0.){
        // Lime wash and warm timber return light to the stairwell. The
        // projected sky still controls the directional shadow at a window.
        float facing=sat(.51+.35*n.y-.42*n.x*sign(p.x));
        fill+=interior*(.65+.5*facing)*mix(vec3(.077,.061,.049),vec3(.317,.269,.214),daylight);
    }
#ifdef TRAVELER
    {
        float edge=pow(1.-sat(dot(n,v)),2.);
        fill+=vec3(.064,.078,.103)*(1.+1.5*edge);
        fill+=vec3(.106,.078,.054)*lampPower;
        // Broad reflected light from the paving and the open strip of sky.
        // Apply it to diffuse irradiance, so the boot can still receive shadows
        // and a wet sole keeps its own colour and specular response.
        if(mat==ActorBoot){
            float shade=1.-visibilityTerm*ndl;
            vec3 bounce=mix(vec3(.213,.166,.122),vec3(.139,.182,.253),sat(.46+.52*n.y));
            fill+=bounce*shade*(.75+.25*daylight+.62*edge);
        }
    }
#endif
    vec3 sunbeam=directLight()*visibilityTerm;
    vec3 diffuse=base*(1.-f.metallic);
    vec3 lit=diffuse*(fill*ao*f.cavity+sunbeam*ndl);
    if(plant){
        float against=sat(dot(-v,key.xyz));
        float translucency=max(-lambert,.0)*.31+.51*pow(against,4.);
        lit+=sunbeam*base*vec3(1.06,1.,.66)*translucency;
    }
#ifdef TRAVELER
    if(mat==ActorSkin){
        float softness=pow(1.-abs(dot(n,v)),2.);
        // Broad, slanted skylight keeps the bridge of the nose, cheeks and
        // brow modelled under the eaves without disturbing the iris colour.
        float dome=sat(.51+.49*dot(n,vec3(-.527,.786,-.325)));
        lit*=.787+.391*dome;
        lit+=vec3(.85,.254,.153)*base*(.039+.068*softness)*daylight;
        lit+=vec3(.087,.076,.068)*base*dome*(1.-visibilityTerm*ndl);
    }
#endif
    if(!plant&&mat!=Sign){
        if(ndl>0.)lit+=sunbeam*microfacet(f0,rough,n,v,key.xyz);
        lit+=bouncedSpecular(n,v,f0,rough,probe)*ao*f.cavity;
#ifdef TRAVELER
        if(mat==ActorPlate||mat==Gold){
            float strip=smoothstep(-.16,.38,reflect(-v,n).y);
            lit+=f0*mix(vec3(.082,.063,.051),vec3(.146,.183,.216),strip)*
                 (.42+.58*daylight)*f.cavity;
        }
#endif
    }
    // The irradiance volume stores both power and the weighted direction
    // towards local lamps. It cannot wash every face of a column equally.
    float source=max(lampPower,.18*smoothstep(.03,.48,interior));
    if(!translucent&&source>.006){
        vec4 lamp=texture(irradiance,(p+vec3(29,1,56))/vec3(58,14,112));
        vec3 dl=lamp.gba/max(lamp.r,.001);
        float concentration=sat(length(dl));
        vec3 l=dl/max(.001,concentration);
        float incidence=max(.0,dot(n,l));
        vec3 bulb=vec3(1.,.435,.178)*lamp.r*source*1.54;
#ifndef TRAVELER
        if(!smallMirror)bulb*=lampVisibility(p,face,lamp.r);
#endif
        float balance=.208+.79*mix(.42,incidence,concentration);
        lit+=diffuse*bulb*balance*f.cavity*ao;
        if(!smallMirror&&!plant&&rough<.79&&concentration>.18)
            lit+=bulb*microfacet(f0,max(.39,rough),n,v,l)*concentration*.74;
    }
    return lit;
}
