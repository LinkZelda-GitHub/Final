#version 410 core
#include "frame.glsl"
// The transform feedback stream is already in world space. A separate
// vertex program keeps the near-eye fit out of every house and leaf.
invariant gl_Position;
layout(location=0) in vec3 position;
#ifdef DEPTH_ONLY
void main(){gl_Position=vp*vec4(position,1.);}
#else
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 vertexColor;
layout(location=8) in vec4 modelTint;
layout(location=9) in vec3 vertexHook;
out vec3 worldPos,N,color;
out vec2 tex;
flat out int mat;
#ifdef ACTOR_PASS
flat out vec3 grainAxis;
flat out vec2 imprint;
#endif
uniform vec3 eyeFit; // horizontal clearance, collar setback, fixed lower edge
#ifdef TRAVELER
layout(location=11) in vec3 lastPosition;
uniform mat4 priorCamera;
uniform vec4 priorLean;
uniform vec2 priorSleeves;
out vec4 priorClip;
#endif
float viewLean(float h,vec2 sleeves,float collar){
    // Only the near-view mesh is shifted. The two sleeve weights let one
    // wrist clear the wall without hiding the boots behind the tunic.
    float freedom=1.-dot(1.-sleeves,vertexHook.xz);
    return freedom*(.31*smoothstep(.19,1.37,h)+.073*smoothstep(.13,.65,h))-vertexHook.y*collar;
}
void main(){
    vec3 p=position;
    color=vertexColor.rgb;
    mat=int(vertexColor.w+.5);
    worldPos=p;
#ifdef TRAVELER
    vec3 earlier=lastPosition;
    if(viewParams.w>.5&&modelTint.w>=0.)earlier.xz+=priorLean.xy*ACTOR_SCALE*viewLean((earlier.y-priorLean.z)/ACTOR_SCALE,priorSleeves,priorLean.w);
    priorClip=priorCamera*vec4(earlier,1.);
#endif
    if(passID==0&&viewParams.w>.5&&modelTint.w>=0.){
        // The stable walking anchor is over the feet. Set the shoulders
        // back relative to the eyes for the near view only. Both sole
        // contacts and all world-space shadows stay at the true pose.
        vec2 right=normalize(invVP[0].xz);
        float h=(p.y-eyeFit.z)/ACTOR_SCALE;
        // The greaves sit ahead of the knees. Let the lower leg recede
        // gradually above the ankle so a downward glance can see the toe cap.
        float lean=ACTOR_SCALE*viewLean(h,viewParams.xy,eyeFit.y);
        p.xz+=vec2(-right.y,right.x)*lean;
        // Keep the near-view garment inside the available space. Contract
        // along the optical ray to retain the outline and perspective of the
        // shoulder armour. No bias or override of the depth test is needed.
        vec3 rayToCloth=p-eye;
        float radius=max(.001,length(rayToCloth.xz)/ACTOR_SCALE);
        // A strictly increasing distance map preserves layer order. A hard
        // clamp to the cylinder would flatten every sleeve onto one depth.
        float pad=min(.44*eyeFit.x,1.-eyeFit.x);
        float scale=mix(1.,min(1.,eyeFit.x/(radius+pad)),smoothstep(.32,.63,h));
        p=eye+rayToCloth*scale;
#ifdef TRAVELER
        // Match the perspective interpolation of the uncontracted triangle.
        priorClip*=scale;
#endif
    }
    tex=uv;
    N=normalize(normal);
#ifdef ACTOR_PASS
    grainAxis=vec3(0,0,1);
    imprint=vec2(0);
#endif
    gl_ClipDistance[0]=p.y-extra.y+.024;
    gl_Position=vp*vec4(p,1.);
}
#endif
