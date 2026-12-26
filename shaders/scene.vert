#version 410 core
#include "animate.glsl"
invariant gl_Position;
out vec3 worldPos;
out vec3 N;
out vec2 tex;
out vec3 color;
flat out vec3 grainAxis;
flat out vec4 panelS,panelT;
flat out vec2 imprint;
flat out int mat;
void main(){
    vec3 p=animate(mat,color);
    worldPos=p;
    if(kind==-2&&passID==0&&viewParams.w>.5){
        // The stable walking anchor is over the feet. Set the shoulders
        // back relative to the eyes for the near view only. Both sole
        // contacts and all world-space shadows stay at the true pose.
        vec2 right=normalize(invVP[0].xz);
        float h=p.y-playerInfo.y;
        // The greaves sit ahead of the knees. Let the lower leg recede
        // gradually above the ankle so a downward glance can see the toe cap.
        float lean=.31*smoothstep(.19,1.37,h)+.073*smoothstep(.13,.65,h);
        p.xz+=vec2(-right.y,right.x)*lean;
    }
    tex=uv;
    mat3 m=mat3(model);
    vec3 size=vec3(dot(m[0],m[0]),dot(m[1],m[1]),dot(m[2],m[2]));
    if(kind==Shade)imprint=vec2(hinge.w,sqrt(size.x/size.y));
#ifdef INK_SPRIG
    // One stable seed per four-vertex leaf card. Never choose its
    // silhouette from a fragment-interpolated normal.
    if(kind==Sprigs)imprint=vec2(fract(gl_VertexID/4*.618034+model[3].x*.739),0.);
#endif
    grainAxis=normalize(size.x>max(size.y,size.z)?m[0]:(size.z>size.y?m[2]:m[1]));
    if(kind==Box){
        vec3 u=abs(normal.y)>.5?vec3(0,0,1):cross(vec3(0,1,0),normal);
        vec3 a=m*u,b=m*cross(normal,u);
        panelS=vec4(normalize(a),length(a));
        panelT=vec4(normalize(b),length(b));
    }
    vec3 n=normalize(m*(normal/size));
    N=n;
    gl_ClipDistance[0]=mat==Pool&&extra.y>1.25?-1.:p.y-extra.y+.024;
    gl_Position=vp*vec4(p,1);
    if(passID==3){
        vec2 dir=(vp*vec4(n,0)).xy;
        gl_Position.xy+=normalize(dir+1e-7)*settings.x*screen.zw*gl_Position.w*3.;
    }
}

