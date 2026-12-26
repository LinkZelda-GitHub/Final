uniform sampler2DArray materialMaps;
const int brickScan=0,slabScan=1,rosewoodScan=2,timberScan=3,mossScan=4,roofScan=5,
    barkScan=6,limeScan=7,stoneScan=8,graniteScan=9,cobbleScan=10,quayScan=11;

struct Finish{
    vec3 albedo;
    vec3 normal;
    float rough;
    float metallic;
    float cavity;
};
struct Board{
    vec2 uv;
    vec3 u;
    vec3 v;
};
Board projectBoard(vec3 p,vec3 n){
    vec3 a=abs(n);
    vec3 t=a.y>max(a.x,a.z)?vec3(1,0,0):
           (a.x>a.z?vec3(0,0,-sign(n.x)):vec3(sign(n.z),0,0));
    vec3 b=normalize(cross(n,t));
    vec3 u=cross(b,n);
    vec2 coord=a.y>max(a.x,a.z)?vec2(p.x,-sign(n.y)*p.z):vec2(dot(p,t),p.y);
    return Board(coord,u,b);
}
float stripe(float t,float width){
    float aa=max(.002,fwidth(t)*.53);
    return (1.-smoothstep(width-aa,width+aa,abs(fract(t+.5)-.5)))*(1.-smoothstep(.28,.58,aa));
}
void scan(inout Finish f,Board board,int id,vec2 coords,vec3 tint,float strength){
    float index=float(id*2);
    vec4 albedo=texture(materialMaps,vec3(coords,index));
    vec4 detail=texture(materialMaps,vec3(coords,index+1.));
    vec2 slope=(detail.rg*2.-1.)*strength;
    f.normal=normalize(f.normal+board.u*slope.x+board.v*slope.y);
    f.albedo=albedo.rgb*tint;
    f.rough=clamp(detail.b,.19,1.);
    f.metallic=smoothstep(.2,.97,detail.a);
    f.cavity=mix(1.,albedo.a,id==limeScan?.22:.78);
}
vec3 paleStone(vec3 a,float keep){
    return mix(vec3(luma(a)),a,keep);
}
void oldStone(inout Finish f,Board b,vec3 p,vec3 col,vec3 grain,float dist){
    float stain=grain.r-.5;
    if(mat==BlueBrick){
        // Small hand-laid bricks with fine grey joints, distinct from the
        // long granite courses on the embankments and the stone bridge.
        scan(f,b,brickScan,b.uv/vec2(2.08,1.51),vec3(1),.72);
        f.albedo=paleStone(f.albedo,.21)*vec3(.947,1.014,1.067)*col*2.24;
        f.albedo*=.97+.27*stain;
        f.rough=.14+.76*f.rough;
    }else if(mat==Bricks){
        int atlas=p.y<.93&&abs(p.x)>3.5?quayScan:stoneScan;
        vec2 period=atlas==quayScan?vec2(3.74,2.18):vec2(2.41,2.83);
        scan(f,b,atlas,b.uv/period,vec3(1),.87);
        f.albedo=paleStone(f.albedo,.26)*col*(atlas==quayScan?3.72:2.61);
        f.albedo*=vec3(.96,.995,1.05);
        f.rough=.24+.72*f.rough;
    }else if(mat==Paving){
        bool alley=abs(p.x)>10.4;
        float dampRim=1.-smoothstep(.02,.64,abs(abs(p.x)-4.25));
        vec2 grid=b.uv/(alley?2.24:4.18);
        vec3 grit=texture(surface,b.uv*1.28).rgb;
        grid+=.0028*(grain.rg-.5)+.00136*(grit.rg-.5);
        scan(f,b,alley?cobbleScan:slabScan,grid,col*(alley?1.4:1.116),alley?.97:1.82);
        f.albedo=paleStone(f.albedo,.64)*vec3(.959,1.,1.043);
        if(!alley){
            vec2 tile=grid*vec2(5.,10.);
            // In metres, follow the staggered joints of the scanned slabs.
            // Erosion is greatest at the corners and beside the water.
            vec2 cell=tile+vec2(.5*mod(floor(tile.y),2.),0.);
            vec2 edge=(.5-abs(fract(cell)-.5))*vec2(.836,.418);
            float nearest=min(edge.x,edge.y);
            float variation=hash(floor(cell));
            float speck=texture(materialMaps,vec3(b.uv*.56,graniteScan*2)).r;
            float radius=.006+.013*smoothstep(.36,.72,grit.g+.31*stain);
            radius+=.011*(1.-smoothstep(.01,.051,max(edge.x,edge.y)));
            float aa=clamp(.43*length(fwidth(b.uv)),.0008,.027);
            float groove=(1.-smoothstep(.001-aa,.004+aa,nearest))*.39;
            float worn=(1.-smoothstep(.001-aa,radius+aa,nearest))*(1.-smoothstep(.012,.027,aa));
            vec2 slope=(1.-smoothstep(vec2(.0),vec2(radius+aa),edge))*sign(fract(cell)-.5);
            f.normal=normalize(f.normal+(b.u*slope.x+b.v*slope.y)*(.14+.39*grit.g)*worn);
            f.albedo*=.984+.37*stain+.43*(speck-.39)+.18*(variation-.5);
            float deposit=sat(.76*worn+.44*dampRim)*smoothstep(.41,.83,grain.g+.27*(grit.g-.5));
            vec3 moss=texture(materialMaps,vec3(b.uv*.74,mossScan*2)).rgb;
            f.albedo=mix(f.albedo,moss*vec3(.83,.97,1.12),deposit*.74);
            f.cavity*=1.-groove;
            f.rough=mix(f.rough,.93,worn*.78);
            f.cavity*=1.-.17*dampRim;
        }
        f.rough=clamp(f.rough*.61+.14*grain.g+.115,.42,.93);
        float dirt=sat(.22*dampRim+.25*smoothstep(.57,.69,grain.r)+.12*(1.-f.cavity));
        f.albedo=mix(f.albedo,vec3(.243,.266,.168),dirt);
        if(!smallMirror)f.albedo=fallen(f.albedo,p.xz,sat(.085+.65*dampRim+stain*.42));
    }else if(mat==Plaster){
        // Blend chipped plaster at two independent scales. The broad humidity
        // field breaks up the repeating dark flecks on long white walls.
        float flake=smoothstep(.36,.64,grain.g+.39*stain);
        vec2 uv=b.uv*.68+.018*grain.rb;
        Finish second=f;
        scan(f,b,limeScan,uv,vec3(1),.57);
        scan(second,b,limeScan,b.uv*.438+vec2(.295,.714),vec3(1),.45);
        f.normal=normalize(mix(f.normal,second.normal,flake));
        f.cavity=mix(f.cavity,second.cavity,flake);
        float fleck=luma(mix(f.albedo,second.albedo,flake));
        f.albedo=col*(1.+1.22*(max(.293,fleck)-.54)+stain*.21);
        f.albedo=mix(f.albedo,vec3(luma(f.albedo)),.49);
        float streak=texture(surface,b.uv*vec2(.73,.108)).r;
        f.albedo*=1.-.16*smoothstep(.568,.81,streak+.031*grain.g);
        f.rough=.66+.24*f.rough;
    }else if(mat==Tile){
        // Roof coordinates already follow the curved eave in metres.
        vec2 dp=vec2(dot(dFdx(worldPos),b.u),dot(dFdy(worldPos),b.u));
        vec2 dt=vec2(dFdx(tex.x),dFdy(tex.x));
        if(abs(dot(dp,dt))<.35*length(dp)*length(dt))b=Board(b.uv.yx,b.v,-b.u);
        scan(f,b,roofScan,tex*vec2(.364,.46),vec3(1),.93);
        f.albedo=paleStone(f.albedo,.12)*vec3(.774,.841,.948)*(.65+luma(col)*.95);
        f.rough=.41+.53*f.rough;
    }else{
        // Granite on balustrades, sills and caps. Broken edge staining is
        // projected in metres so narrow mouldings do not each repeat a tile.
        scan(f,b,graniteScan,b.uv*.632,vec3(1),.94);
        float scale=mat==Trim?2.45:2.62;
        f.albedo=col*paleStone(f.albedo,.19)*scale*(1.+stain*.27);
        f.rough=.31+.57*f.rough;
    }
    if(mat!=Paving&&mat!=Tile&&p.y<1.8&&dist<46.){
        float tide=1.-smoothstep(.04,.43,p.y+.24*stain);
        float splash=1.-smoothstep(.0,.48,p.y-1.+.34*stain);
        float moss=sat(.92*tide+.33*splash*smoothstep(.42,.65,grain.r));
        vec3 pigment=texture(materialMaps,vec3(b.uv*.61,float(mossScan*2))).rgb;
        f.albedo=mix(f.albedo,pigment*vec3(.61,.754,.8),moss);
        f.cavity*=1.-.25*tide;
    }
}
void cane(inout Finish f,vec3 p,vec3 col,vec3 grain){
    // Joint spacing follows each leaning culm. The circumferential ridge,
    // pale sheath scar and longitudinal fibres occupy different scales.
    float seed=hash(floor(col.rg*351.));
    float h=dot(p,grainAxis);
    float s=kind==Rod?tex.x:dot(p,vec3(.71,.0,.73));
    vec3 fibre=texture(surface,vec2(3.*s,.267*h)+seed).rgb;
    float a=h*(2.19+.57*seed)+seed*7.+.025*sin(s*tau+17.*seed)+.019*(fibre.r-.5);
    float aa=clamp(.58*fwidth(a),.001,.16);
    float node=fract(a+.5)-.5;
    float lip=1.-smoothstep(.006-aa,.018+aa,abs(node));
    float scar=1.-smoothstep(.006-aa,.013+aa,abs(node+.024));
    float bloom=1.-smoothstep(.023,.124,abs(node));
    float light=.723+.16*seed+.321*fibre.r+.138*(fibre.g-.5)+.35*(grain.r-.5);
    vec3 base=paleStone(col,.85)*light;
    base=mix(base,vec3(.69,.615,.379),.28*lip+.147*bloom);
    f.albedo=base*(1.-.44*scar);
    vec3 side=cross(grainAxis,f.normal);
    vec3 slope=grainAxis*(scar-lip)*.37+side*(fibre.g-.5)*.107;
    f.normal=normalize(f.normal+slope);
    f.rough=.368+.129*fibre.g+.25*bloom;
}
void oldWood(inout Finish f,Board b,vec3 p,vec3 col,vec3 grain){
    if(mat==Bark){
        vec2 barkUV=kind<0?tex*vec2(2.,3.8):b.uv*vec2(1.26,.754);
        scan(f,b,barkScan,barkUV,vec3(1),1.24);
        f.albedo=paleStone(f.albedo,.65)*(1.11+.71*luma(col));
        f.rough=.83;
    }else if(mat==Blind){
        scan(f,b,timberScan,kind<0?tex*vec2(2.7,1.46):b.uv*.77,vec3(1),.59);
        f.albedo=col*(.51+1.13*luma(f.albedo))*(1.-.17*stripe(p.y*23.+p.z*.54,.17));
        f.rough=.79;
    }else{
        vec3 along=grainAxis-f.normal*dot(f.normal,grainAxis);
        if(dot(along,along)>.03){
            b.u=normalize(along);
            b.v=cross(f.normal,b.u);
            b.uv=vec2(dot(b.u,p),dot(b.v,p));
        }
        vec2 uv=b.uv*vec2(.51,.81);
        float patina=sat(.25+.64*(grain.r-.5)+.38*(1.-smoothstep(.64,1.51,p.y)));
        scan(f,b,rosewoodScan,uv,vec3(1),.67);
        float grainLine=luma(f.albedo)/.202;
        // Sun-bleached wood with a remaining layer of reddish varnish.
        vec3 aged=texture(materialMaps,vec3(uv.yx*1.37,timberScan*2)).rgb;
        f.albedo=paleStone(col,.79)*(.52+.46*grainLine)*mix(vec3(1.),aged*2.48,patina);
        f.albedo=mix(f.albedo,paleStone(f.albedo,.35),patina);
        f.rough=clamp(.09+.54*f.rough+.32*patina,.19,.92);
    }
}
