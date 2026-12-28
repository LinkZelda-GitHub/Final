// The water pass uses the transmission of the *visible* actor fragment.
// Its depth test still hides the swimmer behind stone and boat hulls.
// The projected length under water increases at grazing angles.
void submerged(vec3 p,inout vec4 color){
    if(passID!=0||swimWater.y<.001||swimWater.x>.01||p.y>=0.)return;
    float down=clamp((eye.y-p.y)/max(distance(p,eye),.001),.055,1.);
    float path=-p.y/max(down,.19);
    float grazing=1.-down;
    float reflectance=.021+.979*grazing*grazing*grazing*grazing*grazing;
    // Reddish cloth loses its warm detail first. Preserve the gold trim
    // and the near side of a hand just skimming the surface.
    color.rgb*=exp(-vec3(.89,.093,.048)*min(path,1.6));
    float transmission=.863*(1.-.86*reflectance)*exp(-1.72*path);
    color.a=1.-transmission;
}
