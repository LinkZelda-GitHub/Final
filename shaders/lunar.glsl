// Lunar detail is evaluated only inside the disc. Its basis follows the
// celestial direction, so the moon does not turn with the camera or the
// reflected view. The radius is deliberately large enough to read at 720p.
float lunarRadius(){
    return mix(.048,.056,1.-smoothstep(.17,.55,moon.y));
}
float basin(vec2 uv,vec2 centre,vec2 radius){
    vec2 delta=(uv-centre)/radius;
    return dot(delta,delta);
}
float crater(vec2 q,vec2 centre,float radius,float pixel){
    vec2 v=(q-centre)/radius;
    float d=length(v);
    float a=.14+.57*pixel/radius;
    float rim=1.-smoothstep(.04,.04+a,abs(d-.92));
    float bowl=1.-smoothstep(.52,.93+a,d);
    float flank=clamp(dot(v,vec2(.75,.47)),-1.,1.);
    return rim*(.34+.26*flank)-bowl*(.19+.37*flank);
}
vec3 lunarRelief(vec2 uv,float pixel){
    float h=sqrt(max(0.,1.-dot(uv,uv)));
    // The lunar limb foreshortens. Perturb the coastlines on two scales
    // before cutting the basalt plains out of the lighter highlands.
    vec2 q=uv*(.85+.15*(1.-h));
    float lod=max(0.,log2(pixel*68.));
    vec2 rock=textureLod(surface,q*.334+vec2(.13,.38),lod).rg-.5;
    vec2 grain=textureLod(surface,q*.882+vec2(.617,.247),lod+1.).rg-.5;
    vec2 p=q+.15*rock+.085*grain;
    float d=basin(p,vec2(-.285,.303),vec2(.313,.245));
    d=min(d,basin(p,vec2(-.442,.073),vec2(.239,.307)));
    d=min(d,basin(p,vec2(-.262,-.146),vec2(.136,.163)));
    d=min(d,basin(p,vec2(.145,.302),vec2(.151,.165)));
    d=min(d,basin(p,vec2(.271,.077),vec2(.209,.164)));
    d=min(d,basin(p,vec2(.457,-.078),vec2(.142,.127)));
    d=min(d,basin(p,vec2(.573,.221),vec2(.098,.084)));
    d=min(d,basin(p,vec2(-.018,.029),vec2(.118,.094)));
    d=min(d,basin(p,vec2(-.635,.376),vec2(.113,.147)));
    d=min(d,basin(p,vec2(-.601,-.287),vec2(.073,.148)));
    d=min(d,basin(p,vec2(.564,-.265),vec2(.118,.098)));
    d=min(d,basin(p,vec2(.238,-.332),vec2(.111,.067)));
    float sea=1.-smoothstep(.52,1.46,d+1.14*rock.r+.62*grain.g);
    float flecks=textureLod(surface,q*2.65,lod+2.65).r-.5;
    float relief=crater(q,vec2(-.184,.035),.087,pixel)
                +crater(q,vec2(-.567,.47),.074,pixel)
                +crater(q,vec2(.328,-.423),.083,pixel)
                +crater(q,vec2(.016,-.286),.04,pixel)
                +crater(q,vec2(.416,-.224),.058,pixel)
                +crater(q,vec2(-.341,-.298),.041,pixel)
                +crater(q,vec2(.011,.532),.039,pixel);
    // A bright impact in the southern uplands throws out tapered rays.
    vec2 star=q-vec2(-.069,-.503);
    float r=length(star);
    vec2 a=abs(star.x*vec2(.399,.935)+star.y*vec2(-.917,.355));
    vec2 b=abs(star.x*vec2(.742,.245)+star.y*vec2(.672,.969));
    float spoke=min(min(a.x,a.y),min(b.x,b.y));
    float scatter=1.-smoothstep(.002,.014+pixel*.76,spoke+.012*grain.g);
    relief+=scatter*exp(-4.1*r)*.96+crater(star,vec2(0.),.079,pixel);
    float rough=.94*rock.x+.26*grain.y+1.37*flecks;
    float angle=.82*h+.386*uv.x+.196*uv.y;
    float light=.164+.836*smoothstep(-.19,.772,angle);
    float value=mix(1.013,.251,sea)*(1.+rough)+relief;
    // Small neighbouring pits gathered near the limb.
    vec2 roughness=textureLod(surface,q*.79+vec2(.603,.81),lod+1.).rg;
    value*=1.-.415*smoothstep(.704,.94,roughness.g)*(1.-h);
    vec3 colour=mix(vec3(1.,.92,.74),vec3(.68,.801,1.),sea*.64);
    vec3 peach=mix(vec3(1.14,.816,.503),vec3(.962,.986,1.),smoothstep(.15,.49,moon.y));
    return peach*colour*max(.083,value)*light+vec3(.036,.047,.062);
}
vec3 moonlight(vec3 c,vec3 r,float distanceToMoon,float footprint){
    float visible=(1.-overcast)*(1.-daylight)*smoothstep(-.01,.052,r.y);
    if(visible<.0001)return c;
    float radius=lunarRadius();
    float border=max(0.,distanceToMoon-radius);
    vec3 halo=vec3(.55,.711,1.)*.075*exp(-distanceToMoon*7.8);
    if(distanceToMoon<.78){
        float coverage=1.-smoothstep(.31,.78,distanceToMoon);
        // Wind advects the cirrus in sky coordinates, independently of the
        // moving Moon. Offset the light-facing edge to give it a silver rim.
        vec2 sheet=r.xz/(.24+max(0.,r.y))-flow.zw*.0026;
        vec2 loc=sheet*vec2(.174,.341)+vec2(.563,.711);
        vec2 high=textureLod(surface,loc*vec2(1.87,2.46)+flow.zw*.0007,1.).rg;
        float body=textureLod(surface,loc,1.2).r;
        float front=textureLod(surface,loc+vec2(.003,.009),1.2).r;
        float cirrus=.69*body+.23*high.r+.08*high.g+.077*overcast;
        float cloud=smoothstep(.478,.655,cirrus);
        float rim=smoothstep(.006,.07,body-front);
        float shade=cloud*(.42+.39*overcast);
        float corona=exp(-border*21.);
        vec3 silver=vec3(.431,.692,1.)*(.118*corona+.12*exp(-border*69.));
        silver+=vec3(.96,.837,.625)*.142*exp(-border*187.);
        vec3 lit=vec3(.64,.79,1.)*(.028+.057*rim+.159*corona)*cloud;
        halo+=coverage*(silver*(1.-.61*shade)+lit);
        c*=1.-visible*coverage*.39*shade;
        if(distanceToMoon<radius+footprint){
            vec3 east=normalize(vec3(-moon.z,0.,moon.x));
            vec3 north=cross(east,moon.xyz);
            vec2 uv=vec2(dot(r,east),dot(r,north))/radius;
            vec3 face=lunarRelief(uv,footprint/radius);
            float disc=1.-smoothstep(radius-.57*footprint,radius+.57*footprint,distanceToMoon);
            vec3 base=c+visible*halo;
            return mix(base,c+visible*(face*(1.-shade)+lit),disc);
        }
    }
    return c+visible*halo;
}
