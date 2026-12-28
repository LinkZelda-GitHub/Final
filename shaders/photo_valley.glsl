// Warm granite, pale quartz threads and mineral stains on Qiyun Peak.
// Bedding planes dip across the whole spur, while flutes run almost
// vertically. World-space cuts meet across the octagonal facet edges.
void peakStone(inout Finish f,vec3 p,vec3 face,vec3 tint){
    Board b=projectBoard(p,face);
    vec2 field=vec2(p.z-.67*p.x,p.y+.32*p.z+.413*p.x);
    vec3 broad=texture(surface,field*.036).rgb-.5;
    vec3 worn=texture(surface,p.zy*vec2(.057,.029)+p.xy*vec2(.069,.036)+.049*broad.xy).rgb-.5;
    vec3 dust=texture(surface,b.uv*vec2(.241,.124)+.036*broad.yz).rgb-.5;
    vec2 cuts=vec2(.648*p.y-.211*p.x+.246*p.z,.584*p.z-.52*p.x-.067*p.y)
              +.591*broad.xy+.342*worn.yx+.104*dust.xy;
    vec2 d=fract(cuts)-.5;
    vec2 aa=min(vec2(.3),fwidth(cuts)*.5);
    vec2 fissure=(1.-smoothstep(.001-aa,vec2(.018,.015)+aa,abs(d)))
                *(1.-smoothstep(vec2(.045),vec2(.24),aa));
    fissure*=smoothstep(vec2(-.116),vec2(.216),worn.xy+.42*dust.yz);
    float groove=max(fissure.x,fissure.y);
    // Use only the mineral grains within a scanned stone. Suppress the
    // straight saw joints in the existing granite texture.
    vec2 uv=mat2(.358,.262,-.262,.358)*b.uv;
    vec2 tile=abs(fract(uv*vec2(3.,2.)+.5)-.5);
    float grainWidth=max(fwidth(uv.x)*3.,fwidth(uv.y)*2.);
    float solid=smoothstep(.023+grainWidth,.059+grainWidth,min(tile.x,tile.y));
    vec4 chip=texture(materialMaps,vec3(uv,graniteScan*2),-.41);
    vec4 earth=texture(materialMaps,vec3(b.uv*.333+.102*broad.xy,mossScan*2));
    vec3 speck=texture(surface,b.uv*vec2(1.41,1.27)+.17*worn.yx,-.21).rgb-.5;
    float grit=(chip.g-.34)*solid+.039*speck.y;
    float quartz=smoothstep(.18,.43,.63*worn.y+.39*broad.z+grit+.24*dust.x+.183*speck.z);
    float wet=smoothstep(-.21,.227,.35*dust.y+broad.y+.36*worn.x);
    float moss=smoothstep(.074,.449,.275*face.y+.56*broad.x+.47*worn.x+.34*dust.y+
                                         1.17*(earth.g-.36)+.119*wet+.089*speck.z);
    vec3 granite=mix(vec3(.381,.345,.283),vec3(.198,.211,.213),wet);
    granite*=.739+.503*tint+.412*broad.x+.317*worn.z+.427*dust.y+1.32*grit;
    granite+=vec3(.208,.191,.173)*quartz;
    vec2 striation=vec2(cuts.x*6.74+.3*speck.b,cuts.y*8.31+.22*speck.r);
    vec2 mica=(1.-smoothstep(vec2(.026),vec2(.178),abs(fract(striation)-.5)))
              *(1.-smoothstep(vec2(.08),vec2(.42),fwidth(striation)));
    granite*=1.+dot(mica,vec2(.204,-.149))*(.57+.86*dust.z);
    vec3 growth=mix(vec3(.073,.137,.047),vec3(.258,.308,.129),sat(.53+1.15*worn.y+dust.z));
    growth*=vec3(.887,1.,1.)+vec3(.27,-.12,-.14)*season.z;
    f.albedo=mix(granite,growth*(.318+1.79*earth.g),moss);
    f.albedo*=1.-groove*.398;
    f.cavity=mix(.998,.587,groove)*(1.-.131*wet);
    if(!smallMirror){
        vec2 crystal=texture(materialMaps,vec3(uv,graniteScan*2+1)).rg-.5;
        vec3 bevel=vec3(-.52,0.,.433)*fissure.y*sign(d.y)+vec3(-.273,.726,.211)*fissure.x*sign(d.x);
        vec3 relief=vec3(dust.z,dust.y,dust.x)*.237+speck*.148-.816*bevel+
                    (b.u*crystal.x+b.v*crystal.y)*solid*.772;
        f.normal=normalize(face+relief-face*dot(relief,face));
    }
    f.rough=.847-.132*wet+.118*moss;
}

// The valley is seen at arm's length from the upper footbridge. Sample
// the same moss scan across all three projections in world metres. Bumps
// are reoriented into the face tangent plane before lighting.
void valley(inout Finish f,vec3 p,vec3 face,vec3 tint,bool stone){
    if(stone&&tex.x<-.5){peakStone(f,p,face,tint);return;}
    vec3 w=face*face;w*=w;w/=dot(w,vec3(1.));
    vec3 q=p*(stone?.492:.302);
    vec2 u=vec2(q.z,q.y),v=vec2(q.x,-q.z),h=q.xy;
    float layer=float(mossScan*2);
    vec4 lichen=texture(materialMaps,vec3(u,layer))*w.x+
                texture(materialMaps,vec3(v,layer))*w.y+
                texture(materialMaps,vec3(h,layer))*w.z;
    vec3 relief=vec3(0.);
    if(!smallMirror){
        vec2 rx=texture(materialMaps,vec3(u,layer+1.)).rg-.5;
        vec2 ry=texture(materialMaps,vec3(v,layer+1.)).rg-.5;
        vec2 rz=texture(materialMaps,vec3(h,layer+1.)).rg-.5;
        relief=w.x*vec3(0.,rx.y,rx.x)+w.y*vec3(ry.x,0.,-ry.y)+w.z*vec3(rz,0.);
    }
    vec2 cut=texture(surface,.34*p.zy+p.x*vec2(.106,.09)).rg-.5;
    vec2 breakUp=texture(surface,p.xy*.58+p.z*vec2(-.37,.18)).gb-.5;
    float stratum=p.y*1.67+.32*p.z+.26*p.x+.45*cut.x+.25*breakUp.x;
    float seam=1.-smoothstep(.021,.084+fwidth(stratum),abs(fract(stratum)-.5));
    seam*=1.-smoothstep(.12,.44,fwidth(stratum));
    float detail=clamp((lichen.g-.317)*3.,-.52,.61);
    float cover=face.y+.61*cut.y+.81*breakUp.y+.43*detail;
    float moss=smoothstep(.17,.82,cover+(stone?-.26:.133));
    vec3 granite=mix(vec3(.127,.121,.102),vec3(.264,.263,.249),sat(tint.g+.76*cut.y+detail));
    granite*=.963-.35*seam+.85*detail+.42*breakUp.x;
    vec3 green=mix(vec3(.081,.151,.052),vec3(.241,.289,.082),sat(.52+cut.x+detail));
    green=mix(green,green*vec3(1.39,.88,.70),season.z*.74);
    green=mix(green,green*vec3(.823,.971,1.07),season.y);
    green*=.944+.794*detail+.62*cut.y;
    f.albedo=mix(granite,green,moss);
    f.cavity=mix(.24,1.,lichen.a)*(.942+.056*moss);
    vec3 r=relief*1.76+vec3(.14*breakUp.x,.14*(cut.y+seam),.162*cut.x);
    f.normal=normalize(face+r-face*dot(r,face));
    f.rough=.652+.218*moss;
}
