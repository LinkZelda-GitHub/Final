// A local opening through leaves or spray between the eye and the player.
// The footprint follows the projected walking/climbing pose, including
// off-axis views. It never affects shadow casting or reflections.
bool veilCurtain(float slope,float height){
    // Let the camera see through spray, but retain the water below
    // the local surface. Otherwise a cut in the curtain reveals dry
    // boots underneath an opaque pool when looking back up a fall.
    return abs(slope)<.71&&(swimWater.y<=.001||height>swimWater.x-.012);
}
bool veilForeground(bool pine){
    if(sight.w<=0.||gl_FragCoord.w*max(sight.w,wingSight.w)<1.)return false;
    float depth=1./gl_FragCoord.w;
    vec2 delta=(gl_FragCoord.xy-sight.xy)*sight.z;
    // A broader opening near the lens keeps an individual leaf or twig
    // from filling the screen. Keep branches beyond the player intact.
    float nearEye=1.-smoothstep(.32,1.8,depth);
    float opening=smoothstep(0.,.42,sight.w-depth);
    vec2 size=vec2(.71,1.22)+vec2(.98,.79)*nearEye;
    // Mountain pines are broad crossing cards. Enlarge the clear area
    // smoothly as a card approaches the lens, so its texture never
    // fills the edge of the image a frame before the near cut.
    float closeCard=pine?1.-smoothstep(.74,2.45,depth):0.;
    size+=vec2(.54,.32)*closeCard;
    float r=length(delta/size);
    float feather=opening*(1.-smoothstep(.69,2.05,r));
    feather=max(feather,opening*closeCard*closeCard);
    if(wingSight.z>0.){
        vec2 q=(gl_FragCoord.xy-wingSight.xy)*sight.z;
        vec2 span=vec2(.68+1.6*wingSight.z,.93)+vec2(.43,.57)*nearEye;
        float canopy=wingSight.z*smoothstep(0.,.61,wingSight.w-depth);
        feather=max(feather,canopy*(1.-smoothstep(.71,1.68,length(q/span))));
    }
    if(feather<=0.)return false;
    // Stable, high-frequency coverage rather than alpha sorting the crown.
    vec2 pixel=floor(gl_FragCoord.xy);
    float threshold=fract(52.982*fract(dot(pixel,vec2(.06711056,.00583715))));
    return feather>threshold;
}
