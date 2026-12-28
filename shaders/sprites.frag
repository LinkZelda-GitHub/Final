#version 410 core
in vec2 st;
flat in vec4 tint;
flat in int type;
layout(location=0)out vec4 outColor;
void main(){
    float r=length(st);
    if(r>=1.&&type!=5)discard;
    float a;
    if(type==5)a=(1.-abs(st.x))*(1.-abs(st.y)*.71);
    else if(type==0)a=pow(1.-r,2.4);
    else if(type==2)a=exp(-r*r*5.)*.58+.42*(1.-smoothstep(.1,.24,r));
    else if(type==4)a=1.-smoothstep(.28,1.,r);
    else if(type==6){
        float rim=smoothstep(.29,.86,r);
        float sparkle=1.-smoothstep(.06,.45,length(st-vec2(-.22,.42)));
        a=(1.-smoothstep(.68,1.,r))*(.47+.24*rim+.55*sparkle);
    }
    else a=1.-smoothstep(.74,.98,r+abs(st.x)*.19);
    outColor=vec4(tint.rgb,a*tint.a);
}

