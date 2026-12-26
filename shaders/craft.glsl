// Prints are evaluated in the paper's coordinates. The width of a panel
// depends on the shade's circumference, so a tall tea lamp has just two
// cartouches, where a round red one can carry four.
flat in vec2 imprint;
float giltLine(float d,float w,float aa){
    return 1.-smoothstep(w-aa,w+aa,abs(d));
}
float plumFlower(vec2 q,float r,float aa){
    float a=atan(q.y,q.x+.000001);
    float petal=r*(.86+.172*cos(5.*a)-.055*cos(10.*a));
    return (1.-smoothstep(petal-aa,petal+aa,length(q)))*
           (.23+.77*smoothstep(.13*r,.31*r,length(q)));
}
// Underpainting, dark ink and gilding. Adjacent lamps share one draw call.
vec3 paperMark(vec2 uv,float dist){
    float id=imprint.x;
    if(id==-1.||dist>21.)return vec3(0.);
    float count=imprint.y<.69?2.:4.;
    float width=2.*imprint.y/count;
    vec2 q=vec2((fract(.5-uv.x*count)-.5)*width,uv.y-.5);
    vec2 unwrapped=uv*vec2(-2.*imprint.y,1.);
    float aa=clamp(.51*length(fwidth(unwrapped)),.00052,.038);
    float fade=(1.-smoothstep(8.,21.,dist))*(1.-smoothstep(.012,.036,aa));
    if(id==-2.){
        // Staggered rows of nested arcs around the bow. Each bank is
        // cropped against the next one to produce overlapping waves.
        vec2 p=vec2(uv.x*12.,(uv.y-.5)*13.5);
        float edge=smoothstep(.11,.208,abs(uv.y-.5));
        float wave=0.;
        for(int i=0;i<=1;i++){
            float y=floor(p.y)-float(i);
            vec2 cell=vec2(fract(p.x+.5*y)-.5,(p.y-y)*.332);
            float r=length(cell);
            float stroke=min(abs(r-.471),min(abs(r-.356),abs(r-.236)));
            float mask=smoothstep(.456,.488,length(vec2(.5-abs(cell.x),cell.y+.332)));
            wave+=giltLine(stroke,.023,aa*5.)*mask;
        }
        return vec3(0.,0.,sat(wave)*(.19+.74*edge)*fade*(1.-smoothstep(.243,.294,abs(q.y))));
    }
    if(id==-3.||(id>=16.&&count>3.&&abs(fract(uv.x*2.+.5)-.5)>.25)){
        vec2 b=vec2(q.x,q.y-.55*q.x-.024*sin(19.*q.x));
        float twig=giltLine(b.y+.025,.006-.013*q.x,aa);
        twig+=giltLine(q.y+.36*q.x-.009,.0039,aa)*(1.-smoothstep(.041,.074,abs(q.x+.047)));
        twig*=1.-smoothstep(.122,.193,abs(q.x));
        float flowers=plumFlower(q-vec2(-.081,.046),.048,aa)+
                      plumFlower(q-vec2(.044,.026),.061,aa)+
                      plumFlower(q-vec2(.106,.095),.029,aa)+
                      plumFlower(q-vec2(-.047,-.079),.035,aa);
        float fleck=giltLine(length(q-vec2(-.147,-.021)),.009,aa)+
                    giltLine(length(q-vec2(.126,.041)),.011,aa);
        return vec3(0.,sat(twig)*(1.-sat(flowers)),sat(flowers+fleck))*fade;
    }
    // Use the original UV gradients at the seam between stamps. Filtering a
    // wrapped atlas coordinate would otherwise pull in a neighbouring word.
    vec2 cell=vec2(mod(id,8.),floor(id/8.));
    float diameter=id>=16.?.256:.287;
    vec2 lookup=(cell+clamp(q/diameter+.5,.004,.996))/8.;
    vec2 dx=dFdx(unwrapped)/(diameter*8.),dy=dFdy(unwrapped)/(diameter*8.);
    float glyph=textureGrad(brush,lookup,dx,dy).r;
    float radius=length(q);
    float disk=1.-smoothstep(.146-aa,.146+aa,radius);
    float trim=giltLine(radius-.164,.0047,aa);
    if(id==7.)trim+=giltLine(radius-.182,.0027,aa);
    if(id>=16.){
        // The chamfered corners on shop seals echo the coloured glazing.
        radius=max(max(abs(q.x),abs(q.y)),.69*(abs(q.x)+abs(q.y)));
        disk=1.-smoothstep(.124-aa,.124+aa,radius);
        trim=giltLine(radius-.143,.0049,aa);
    }
    return vec3(disk,glyph*disk,sat(trim))*fade;
}

// The recessed strokes on the front of the keystone run right to left.
// Sample across the cut in stone-space, using the same mip on both lips.
vec3 inscription(vec2 uv){
    vec2 p=(uv-.5)*vec2(-3.72,1.15)+vec2(1.5,.5);
    vec2 gradX=dFdx(p)/8.,gradY=dFdy(p)/8.;
    gradX.x=-gradX.x;gradY.x=-gradY.x;
    if(p.x<=0.||p.x>=3.||p.y<=0.||p.y>=1.)return vec3(0.);
    vec2 page=vec2(floor(p.x),5.);
    vec2 q=(page+vec2(1.-fract(p.x),p.y))/8.;
    vec2 h=vec2(.0022,0.);
    float a=textureGrad(brush,q,gradX,gradY).r;
    vec2 plus=vec2(textureGrad(brush,q+h,gradX,gradY).r,textureGrad(brush,q+h.yx,gradX,gradY).r);
    vec2 minus=vec2(textureGrad(brush,q-h,gradX,gradY).r,textureGrad(brush,q-h.yx,gradX,gradY).r);
    return vec3(a,plus-minus);
}

// Follow the potter's wheel. Bands and scrolls are painted on the ceramic
// beneath a continuous glossy coat, using the same design in all four styles.
vec3 potDesign(vec3 glaze,vec2 uv){
    float y=uv.y;
    float aa=clamp(fwidth(y)*.59,.00045,.025);
    float bands=min(abs(y-.303),abs(y-.418));
    bands=min(bands,min(abs(y-.318),abs(y-.404)));
    bands=min(bands,abs(y-.762));
    float pattern=1.-smoothstep(.004-aa,.004+aa,bands);
    float phase=uv.x*tau*14.;
    float wave=sin(phase)*.019;
    float stem=1.-smoothstep(.004-aa,.004+aa,abs(y-.361-wave));
    vec2 bud=vec2((fract(14.*uv.x+.25)-.5)*.12,y-.361-.008*cos(phase));
    float leaf=length(bud*vec2(1.26,.79));
    float dotInk=1.-smoothstep(.010-aa,.010+aa,leaf);
    float fade=1.-smoothstep(.005,.022,aa);
    float mask=sat(pattern+stem+dotInk)*fade;
    vec3 pigment=glaze.r>glaze.g?vec3(.94,.637,.287):vec3(.956,.89,.731);
    vec3 body=glaze*(.91+.23*smoothstep(.21,.5,y));
    return mix(body,pigment,.84*mask)*(1.-.48*smoothstep(.869,1.,y));
}
float basketWeft(vec2 uv){
    vec2 p=uv*vec2(48.,13.);
    float stagger=mod(floor(p.y),2.);
    float twist=cos((p.x+stagger)*tau*.5);
    float thread=1.-smoothstep(.32,.5,abs(fract(p.y)-.5));
    float detail=1.-smoothstep(.31,.91,length(fwidth(p)));
    return 1.+detail*(.211*twist*thread-.38*(1.-thread));
}
// Split bamboo runs along the boat. The binder crosses it, following
// the arch. Filter the two frequencies independently in distant views.
vec2 oiledMat(vec2 uv){
    vec2 grid=uv*vec2(109.,52.);
    vec2 cover=1.-smoothstep(vec2(.14),vec2(.68),fwidth(grid));
    float reed=fract(grid.x);
    float gap=smoothstep(.391,.49,abs(reed-.5))*cover.x;
    float twine=(1.-smoothstep(.0,.119,abs(fract(grid.y)-.5)))*cover.y;
    float over=cos(3.14159*(floor(grid.x)+floor(grid.y)))*cover.x;
    float edge=abs(fract(uv.y*4.+.517)-.5);
    float tie=1.-smoothstep(.04,.193,edge);
    float grain=(hash(vec2(floor(grid.x),11.))-.5)*cover.x;
    return vec2((1.+.23*grain-.35*gap+twine*(.15+.18*over))*(1.-.32*tie),
                (.145*sin(reed*tau)-.073*twine*over)*cover.x);
}
