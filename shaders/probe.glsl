// Ground-floor sampling locations match the original 58 x 14 x 112 m grid.
// Continue the grid at both river gates, and above the last low probe.
// ProbeGrid::level in render.cpp is the inverse of this Y transform.
const float probeSpan=112.*432./352.;
vec3 probeUV(vec3 p){
    float layer=min((p.y+1.)*(48./14.),47.5+(p.y+1.-47.5*14./48.)/.68);
    return vec3((p.x+36.25)/65.25,layer/72.,p.z/probeSpan+.5);
}
