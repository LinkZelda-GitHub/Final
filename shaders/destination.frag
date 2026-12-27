#version 410 core
in vec2 uv;
out vec4 color;
uniform sampler2D depthMap,normalMap;
uniform mat4 unproject;
uniform vec4 destination,anchor;

void main(){
    vec2 size=vec2(textureSize(depthMap,0));
    vec2 sampleUV=(floor(uv*size)+.5)/size;
    float depth=texture(depthMap,sampleUV).r;
    vec4 h=unproject*vec4(sampleUV*2.-1.,depth*2.-1.,1.);
    vec3 offset=h.xyz/h.w-destination.xyz;
    float d=length(offset.xz);
    float aa=clamp(fwidth(d),.002,.048);
    vec3 jade=vec3(.54,1.,.88),gold=vec3(1.,.86,.51),ink=vec3(.025,.18,.18);
    // On flat sight lines the ground projection may be less than a pixel
    // high. A plumb line and a small inlaid diamond remain legible above
    // it. Reject occlusion using linear eye depth, including the player.
    if(anchor.w>0.){
        vec2 p=(uv-anchor.xy)*size/max(1.,size.y/900.);
        float lift=25.+1.5*sin(4.5*destination.w);
        float rhombus=abs(p.x)+abs(p.y-lift)*.84;
        float stem=max(abs(p.x),abs(p.y-9.)-6.);
        float badge=1.-smoothstep(8.,9.3,rhombus);
        float thread=1.-smoothstep(.75,1.7,stem);
        float visible=smoothstep(-.31,-.06,1./max(1.e-6,h.w)-anchor.z);
        float alpha=max(badge,thread)*anchor.w*visible;
        if(alpha>.01){
            float trim=smoothstep(4.6,5.8,rhombus)*(1.-smoothstep(6.,7.4,rhombus));
            vec3 paint=mix(ink,gold,trim);
            paint=mix(paint,jade,1.-smoothstep(1.3,2.6,rhombus));
            color=vec4(mix(jade,paint,badge),alpha);
            return;
        }
    }
    if(depth>=1.||abs(offset.y)>.185||d>.48)discard;
    // Avoid stretching the footprint down a riser, railing or door.
    float ground=smoothstep(.42,.72,texture(normalMap,sampleUV).y*2.-1.);
    if(ground==0.)discard;

    // Pale jade ripple with a warm inlaid diamond. Let the expanding
    // outer wave disappear before the next one begins.
    float phase=fract(destination.w*.82);
    float rim=1.-smoothstep(.009,.009+aa,abs(d-.246));
    float wave=(1.-smoothstep(.004,.004+aa,abs(d-.25-.18*phase)))*(1.-phase);
    float pin=1.-smoothstep(.072,.072+aa,abs(offset.x)+abs(offset.z));
    float shade=1.-smoothstep(.25,.295+aa,d);
    float edge=smoothstep(.12,.185,abs(offset.y));
    vec3 glow=mix(ink,jade,max(rim,wave));
    color=vec4(mix(glow,gold,pin),
               ground*(1.-edge)*max(max(rim*.95,wave*.67),max(.38*shade,pin)));
}
