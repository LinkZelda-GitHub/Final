// Two 108 by 22 metre orthographic captures face across the canal at
// x = +/-6.52 m. They contain depth, albedo and a separate lighting mask.
uniform sampler2D facadeColor,facadeDepth;
vec2 facadeUV(vec3 p,float side){
    return vec2(.5+p.z/108.,(p.y+2.)/44.+(side>0.?.5:0.));
}
vec3 reflectedStreet(vec3 p,vec3 n,vec3 v,float blur){
    vec3 r=reflect(-v,n);
    vec3 skyColor=atmosphere(r,blur+1.1);
    vec3 fallback=mix(distantAir(r)*.186,skyColor,smoothstep(.0,.49,r.y));
    if(abs(n.x)<.72||abs(p.x)>10.05||abs(p.x)<5.7||abs(r.x)<.094)return fallback;
    float side=sign(p.x);
    if(side*r.x>=0.)return fallback;
    // Reproject to the opposite shop row, then solve for the first blocking
    // tree, railing, lamp or house along the reflected ray.
    float t=0.;
    vec3 hit=p;
    float d=1.;
    for(int i=0;i<6;i++){
        float x=6.52-2.62*float(i);
        vec3 q=p+r*((side*x-p.x)/r.x);
        if(q.y<.03||q.y>19.7||abs(q.z)>53.95)break;
        float depthX=6.52-33.*textureLod(facadeDepth,facadeUV(q,side),0.).r;
        if(depthX>=x-2.62){
            t=(side*depthX-p.x)/r.x;
            hit=p+r*t;
            if(hit.y<0.||hit.y>19.68||abs(hit.z)>53.95)break;
            d=textureLod(facadeDepth,facadeUV(hit,side),0.).r;
            break;
        }
    }
    if(d>=.999)return fallback;
    vec4 sampleBank=textureLod(facadeColor,facadeUV(hit,side),blur);
    vec3 daytime=skyLight()*.92+directLight()*(.38+.49*sat(hit.y*.16));
    vec3 lit=sampleBank.rgb*daytime;
    lit+=vec3(1.,.452,.138)*sampleBank.a*lampPower*1.65;
    lit+=vec3(.029,.019,.012)*lampPower;
    lit=mix(lit,distantAir(r),sat(t*.004*sky.w));
    return mix(fallback,lit,1.-smoothstep(25.,56.,t));
}
vec3 behindGlass(vec3 p,vec3 v,vec3 n,float rough){
    // Two different optical depths move independently inside the shop.
    // The back wall has pendant pools of light. In front there are uprights
    // and shallow shelves with varying rows of vessels.
    float facing=max(.19,dot(n,v));
    vec3 farWall=p-v*(1.94/facing),shelf=p-v*(.645/facing);
    vec3 u=normalize(cross(vec3(0.,1.,0.),n)+1.e-6);
    vec2 room=vec2(dot(farWall,u),farWall.y);
    vec2 wood=vec2(dot(shelf,u),shelf.y);
    float vignette=texture(surface,room*vec2(.12,.32)).r;
    vec2 pool=vec2(fract(room.x/2.41)-.5,fract((room.y-1.)/3.34)-.63);
    float brightness=.18+.84*exp(-dot(pool,pool)*10.9);
    float noise=texture(surface,room*vec2(.46,.063)).r;
    vec3 interior=mix(vec3(.339,.198,.092),vec3(1.12,.852,.562),brightness);
    interior*=.42+.39*vignette+.46*noise;
    float aa=clamp(.016+rough*.024+length(fwidth(wood)),.023,.19);
    float visible=1.-smoothstep(.026,.14,aa);
    float support=1.-smoothstep(.023,.026+aa,abs(fract(wood.x/1.17)-.5));
    float row=fract((wood.y-.37)*2.26);
    float plank=1.-smoothstep(.052,.052+aa*2.,abs(row-.125));
    vec2 cell=vec2(wood.x*4.13,(wood.y-.37)*2.26);
    float jar=hash(floor(cell));
    float cy=(row-.19)/(.31+jar*.36);
    float radius=.26+.066*sin(3.14159*cy)-.16*smoothstep(.62,.86,cy);
    float shape=(1.-smoothstep(radius-aa,radius+aa,abs(fract(cell.x)-.5)))*
                smoothstep(.0,aa,cy)*(1.-smoothstep(1.-aa,1.,cy))*step(.32,jar);
    float hasShelf=1.-smoothstep(2.28,2.46,wood.y);
    float occlusion=max(support,max(.68*shape,.89*plank)*hasShelf);
    interior*=1.-.78*occlusion*visible;
    return interior;
}
