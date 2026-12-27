// Geometric contact occlusion. Reconstruct relative positions at the centre
// and its neighbours from camera-space Z, including the shifted film gate.
float photoOcclusion(vec2 coords,float z){
    if(extra.x<.5||z>45.)return 1.;
    vec4 descriptor=texture(normalMap,coords);
    if(descriptor.a<.2)return 1.;
    vec3 n=normalize(descriptor.xyz*2.-1.);
    vec3 across=invVP[0].xyz*2.,vertical=invVP[1].xyz*2.;
    vec3 dir=across*(coords.x-.5)+vertical*(coords.y-.5)+invVP[3].xyz+invVP[2].xyz;
    // Remove the camera translation term (a point on the far plane).
    dir-=eye*(invVP[3].w+invVP[2].w);
    float radius=clamp(.29*screen.y/(z*length(vertical)),3.,36.);
    float offset=hash(floor(coords*screen.xy*.5))*.87;
    vec2 stepDir=vec2(cos(offset),sin(offset));
    float sum=0.;
    // Constant bounds keep all depth taps in flight independently of
    // the shader's uniform quality choice.
    int samples=modes.w==2?14:8;
    float invCount=1./float(samples);
    for(int i=0;i<14;i++){
        if(i==8&&samples==8)break;
        stepDir=mat2(-.737369,.67549,-.67549,-.737369)*stepDir;
        float t=(float(i)+.65)*invCount;
        vec2 diff=stepDir*screen.zw*(1.+radius*t*t);
        float other=depth(coords+diff);
        vec3 r=dir*(other-z)+other*(across*diff.x+vertical*diff.y);
        float rr=dot(r,r);
        float cosine=sat((dot(n,r)-.0018)*inversesqrt(rr+.000025)-.065);
        sum+=cosine*sat(1.-rr*3.15);
    }
    return 1.-min(.62,1.68*sum/float(samples))*(1.-smoothstep(24.,45.,z));
}
vec3 cameraCurve(vec3 x){
    // Smooth highlight shoulder with a short toe. Apply a small part to
    // luminance only so rich lacquer and lamp reds retain hue.
    x=max(vec3(0),x);
    vec4 t=vec4(x,luma(x));
    vec4 film=t*(2.51*t+.03)/(t*(2.43*t+.59)+.14);
    vec3 y=mix(film.rgb,film.a*x/max(t.a,.0001),.18);
    return mix(y,vec3(luma(y)),.056+.16*smoothstep(.78,1.65,t.a));
}
// A 24 mm image gate and the actual vertical field of view define the
// focal length. Blur is opt-in. No focus hunting or camera-speed blur.
float lensRadius(float z){
    float f=.012/tan(radians(params.w)*.5);
    float focus=artParams.z;
    float diameter=.86*f*artParams.y;
    return clamp(.5*screen.y/.024*diameter*f/(focus-f)*abs(1.-focus/max(.075,z)),0.,7.8);
}
vec3 lensBlur(vec2 coords,vec3 c,float z){
    float r=lensRadius(z);
    if(r<.48)return c;
    vec3 sum=c;
    float weight=1.;
    for(int i=0;i<14;i++){
        float a=2.399963*float(i),d=sqrt((float(i)+.56)/14.);
        vec2 q=coords+screen.zw*vec2(cos(a),sin(a))*(d*r);
        float sampleZ=depth(q);
        float blend=smoothstep(d*r-.6,d*r+.33,lensRadius(sampleZ));
        if(sampleZ<z-.12)blend*=1.-smoothstep(.0,.46,z-sampleZ);
        sum+=color(q)*blend;
        weight+=blend;
    }
    return mix(c,sum/weight,smoothstep(.48,1.23,r));
}
vec3 photoPost(vec2 coords,vec3 c,vec3 glow,float z){
    if(artParams.y>.001)c=lensBlur(coords,c,z);
    c*=photoOcclusion(coords,z);
    c+=min(vec3(9),glow)*sunlight.w*mix(.112,.046,daylight);
    c+=vec3(1.,.83,.61)*sunlightShafts()*(.065+.138*warmth)*sunlight.w;
    c=riverMist(c,coords,z);
    vec2 field=(coords-.5)*vec2(1.1,1.);
    c*=ambient.w*(1.-.28*dot(field,field));
    c=cameraCurve(c);
    vec3 srgb=mix(12.92*c,1.055*pow(max(c,0.),vec3(1./2.4))-.055,step(.0031308,c));
    // Fixed sub-code-value dithering does not flicker when standing still.
    return clamp(srgb+(hash(gl_FragCoord.xy)-.5)/255.,0.,1.);
}
