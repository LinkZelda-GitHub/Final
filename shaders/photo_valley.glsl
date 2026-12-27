// The valley is seen at arm's length from the upper footbridge. Sample
// the same moss scan across all three projections in world metres. Bumps
// are reoriented into the face tangent plane before lighting.
void valley(inout Finish f,vec3 p,vec3 face,vec3 tint,bool stone){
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
