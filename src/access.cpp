#include "world.hpp"
#include "traversal.hpp"
#include "ridge_layout.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace zh {
namespace {
vec2 horizontal(vec3 p){return {p.x,p.z};}
vec3 xz(vec2 v,float y){return {v.x,y,v.y};}
vec2 across(vec2 direction){return {direction.y,-direction.x};}
Obstacle footprint(const World& w,vec3 center,float width,float depth){
    vec2 x=horizontal(vec3(w.frame[0])),z=horizontal(vec3(w.frame[2]));
    float sx=glm::length(x),sz=glm::length(z);
    return {horizontal(w.pos(center)),{.5f*width*sx,.5f*depth*sz},x.x/sx,-x.y/sx};
}
// Positive padding includes points exactly on a riser.
constexpr float footprintTolerance=.0003f;
constexpr float rockReach=.39f; // Surface search and ledgeFloor must agree.
}
float RoofFacet::at(vec2 p,float tolerance) const{
    vec2 d=p-a;
    float s=(d.x*v.y-d.y*v.x)*inverse,t=(d.y*u.x-d.x*u.y)*inverse;
    return s>=-tolerance&&t>=-tolerance&&s+t<=1.f+tolerance?y.x+y.y*s+y.z*t:-1000.f;
}
float World::terrainAt(vec2 p,vec2* incline) const{
    // The quay stops at the waterline. A triangle's numerical tolerance
    // must not grow a strip of dry land into the channel.
    if(incline)*incline={};
    if(std::abs(p.x)<bank&&std::abs(p.y)<50.5f)return -1000.f;
    float high=-1000.f;
    for(const auto& f:nearTerrain(p)){
        float h=f.at(p);
        if(h<=high)continue;
        high=h;
        if(incline)*incline=vec2(f.y.y*f.v.y-f.y.z*f.u.y,
                                 f.y.z*f.u.x-f.y.y*f.v.x)*f.inverse;
    }
    return high;
}
float World::springAt(vec2 p) const{
    Neighbors<RoofFacet> surface{springs,!grid.surfaces.empty()&&grid.nSprings==springs.size()?
                                      &grid.surface(p).springs:nullptr};
    float level=-1000.f;
    // The narrowest rivulets have much shorter edges than the terrain.
    // Absorb roundoff at shared vertices without widening the shore.
    for(const auto& f:surface)level=std::max(level,f.at(p,.00025f));
    return level;
}
void World::indexPaths(){
    grid.cells.clear();
    grid.cells.resize(WalkGrid::rows*WalkGrid::columns);
    auto assign=[&](const Obstacle& box,unsigned index,std::vector<unsigned> WalkGrid::Cell::* field,
                    float margin=1.12f){
        vec2 h=std::abs(box.c)*box.half+std::abs(box.s)*vec2(box.half.y,box.half.x)+vec2(margin);
        int x0=WalkGrid::col(box.center.x-h.x),x1=WalkGrid::col(box.center.x+h.x);
        int z0=WalkGrid::row(box.center.y-h.y),z1=WalkGrid::row(box.center.y+h.y);
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)
            (grid.cells[z*WalkGrid::columns+x].*field).push_back(index);
    };
    for(unsigned i=0;i<walls.size();i++)assign(walls[i],i,&WalkGrid::Cell::walls);
    for(unsigned i=0;i<barriers.size();i++)assign(barriers[i].area,i,&WalkGrid::Cell::barriers);
    for(unsigned i=0;i<decks.size();i++)assign(decks[i].area,i,&WalkGrid::Cell::decks);
    for(unsigned i=0;i<steps.size();i++){
        const auto& s=steps[i];
        float half=.5f*s.run*s.count;
        assign({horizontal(s.lower)+s.forward*half,{.5f*s.width,half},s.forward.y,s.forward.x},
               i,&WalkGrid::Cell::steps);
    }
    for(unsigned i=0;i<faces.size();i++)assign(faces[i].area,i,&WalkGrid::Cell::faces);
    grid.surfaces.clear();
    grid.surfaces.resize(WalkGrid::width*WalkGrid::height);
    auto facets=[&](const auto& list,auto field,float margin){
        for(unsigned i=0;i<list.size();i++){
            const auto& t=list[i];
            vec2 lo=t.a+glm::min(glm::min(t.u,t.v),vec2(0))-vec2(margin);
            vec2 hi=t.a+glm::max(glm::max(t.u,t.v),vec2(0))+vec2(margin);
            int x0=WalkGrid::surfaceX(lo.x),x1=WalkGrid::surfaceX(hi.x);
            int z0=WalkGrid::surfaceZ(lo.y),z1=WalkGrid::surfaceZ(hi.y);
            for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)
                (grid.surfaces[z*WalkGrid::width+x].*field).push_back(i);
        }
    };
    facets(tiles,&WalkGrid::Surface::tiles,rockReach+.01f);
    // A leg can clip a corner between samples in two different bins.
    // Include the face at the nearer sample even for a grazing contact.
    facets(terrain,&WalkGrid::Surface::terrain,pathProbeInterval*.5f+.005f);
    facets(springs,&WalkGrid::Surface::springs,.01f);
    grid.nTerrain=terrain.size();grid.nSprings=springs.size();
    grid.nFaces=faces.size();grid.nTiles=tiles.size();
    grid.nWalls=walls.size();grid.nBarriers=barriers.size();
    grid.nDecks=decks.size();grid.nSteps=steps.size();
}
void World::deck(vec3 center,float width,float depth,const char* label,bool passBelow){
    decks.push_back({footprint(*this,center,width,depth),pos(center).y,label,passBelow});
}
void World::shelter(vec3 ceiling,float width,float depth){
    shelters.push_back({footprint(*this,ceiling,width,depth),pos(ceiling).y,nullptr});
}
void World::faceBarrier(vec3 center,vec3 size){
    float y=pos(center).y,r=.5f*size.y*std::abs(frame[1].y);
    faces.push_back({footprint(*this,center,size.x,size.z),y-r,y+r});
}
void World::barrier(vec3 center,vec3 size){
    float y=pos(center).y,r=.5f*size.y*std::abs(frame[1].y);
    barriers.push_back({footprint(*this,center,size.x,size.z),y-r,y+r});
}
vec2 StairRun::local(vec2 p) const{
    vec2 d=p-horizontal(lower);
    return {glm::dot(d,across(forward)),glm::dot(d,forward)};
}
float StairRun::height(float along,bool smooth) const{
    // The ankle follows the real top of a board. The eyes follow a ramp
    // through the board centres, including the half tread before step one.
    float tread=along/run;
    float level=smooth?tread+.5f:std::floor(tread+.0001f)+1.f;
    return lower.y+glm::clamp(level,0.f,float(count))*rise;
}
namespace {
// Local Z goes up the flight. The builder and the contact query share
// the same tread, horizontal lip and recessed vertical riser.
enum class Member { Tread, Riser, Lip };
float treadThickness(const StairRun& s){return std::min(.059f,s.rise*.47f);}
template<class Emit>
void stairMembers(const StairRun& s,int index,Emit emit){
    float z=index*s.run,y=(index+1)*s.rise;
    if(s.build==StairRun::Timber){
        float thickness=treadThickness(s);
        emit(Member::Tread,vec3(0,y-thickness*.5f,z+s.run*.5f),vec3(s.width,thickness,s.run));
        emit(Member::Riser,vec3(0,y-(s.rise+thickness)*.5f,z+.016f),
             vec3(s.width-.018f,s.rise-thickness,.032f));
        emit(Member::Lip,vec3(0,y-thickness*.54f,z-.005f),vec3(s.width,.73f*thickness,.012f));
    }else{
        emit(Member::Tread,vec3(0,y*.5f,z+s.run*.5f),vec3(s.width,y,s.run));
        emit(Member::Lip,vec3(0,y-.031f,z-.006f),vec3(s.width-.018f,.039f,.013f));
    }
}
}
std::optional<StairBlock> World::stairBlock(vec2 p,float foot,float height,float radius,float curb) const{
    std::optional<StairBlock> out;
    float best=0;
    for(const auto& s:nearSteps(p)){
        // Water stairs have their own submerged extension in waterway.cpp.
        if(s.build==StairRun::Dock||foot>=s.lower.y+s.count*s.rise||
           foot+height<=s.lower.y)continue;
        vec2 q=s.local(p);
        if(std::abs(q.x)>s.width*.5f+radius||q.y<-.013f-radius||q.y>radius+s.run*s.count)continue;
        float level=s.height(q.y,true);
        // On the route the eyes use the grade and the boots use the
        // horizontal boards. Neither should hit the next riser by radius.
        if(foot+curb>=std::min(level,s.height(q.y,false)))continue;
        int first=std::max(0,int(std::floor((q.y-radius)/s.run)));
        int last=std::min(s.count-1,int(std::floor((q.y+radius+.013f)/s.run)));
        for(int i=first;i<=last;i++)stairMembers(s,i,[&](Member,vec3 center,vec3 size){
            float bottom=s.lower.y+(center.y-.5f*size.y),top=s.lower.y+(center.y+.5f*size.y);
            if(bottom>=foot+height||top<=foot+curb)return;
            vec2 half=horizontal(size)*.5f;
            vec2 edge=glm::max(glm::abs(q-horizontal(center))-half,vec2(0));
            float d=glm::dot(edge,edge);
            if(d>sq(radius+footprintTolerance))return;
            if(out&&(bottom>out->bottom||(bottom==out->bottom&&d>=best)))return;
            vec2 middle=horizontal(s.lower)+s.forward*center.z;
            out=StairBlock{{middle,half,s.forward.y,s.forward.x},bottom,top,level};
            best=d;
        });
    }
    return out;
}
void World::stairs(vec3 lower,vec3 upper,float width,int count,const char* label,Surface finish){
    vec3 from=pos(lower),to=pos(upper);
    vec2 dir=horizontal(to-from);
    float length=glm::length(dir);
    if(count<=0||length<.01f||width<=0||to.y<=from.y)
        throw std::invalid_argument("Invalid stair run");
    dir/=length;
    vec2 side=across(dir);
    vec3 axis=glm::mat3(glm::inverse(frame))*xz(side,0.f);
    float span=width/glm::length(axis);
    StairRun s{from,dir,span,length/count,(to.y-from.y)/count,count,label,
               finish==Wood?StairRun::Timber:StairRun::Solid};
    steps.push_back(s);
    // A single source of dimensions for the visible tops, risers, player
    // support, step cadence and the inverse kinematics of each boot.
    mat4 saved=frame;
    frame=mat4(vec4(xz(side,0),0),vec4(up(1),0),vec4(xz(dir,0),0),vec4(from,1));
    for(int i=0;i<count;i++){
        float z=i*s.run,y=(i+1)*s.rise;
        float patina=.958f+.044f*sinf(i*4.11f+from.x);
        stairMembers(s,i,[&](Member part,vec3 center,vec3 size){
            if(finish==Wood){
                vec3 color=part==Member::Lip?rgb(0xc08856):
                    (part==Member::Tread?rgb(0xa96840):rgb(0x70402b))*patina;
                box(center,size,color,Wood);
            }else{
                vec3 color=rgb(0xa6a39a)*patina;
                if(part==Member::Lip)box(center,size,color*1.073f,Trim);
                else box(center,size,color,finish);
            }
        });
        if(finish==Wood)for(float k:{-1.f,1.f})
            box({k*(span*.5f-.068f),y-.026f,z-.012f},{.018f,.016f,.006f},rgb(0xb98b4d),Metal);
    }
    frame=saved;
}
const StairRun* World::stepAt(vec2 p,float y) const{
    const StairRun* result=nullptr;
    float best=1.e6f;
    for(const auto& s:nearSteps(p)){
        vec2 q=s.local(p);
        if(std::abs(q.x)>s.width*.5f+.035f)continue;
        float along=std::max(-q.y,q.y-s.run*s.count);
        if(along>.31f)continue;
        float h=std::abs(y-s.height(q.y,true));
        if(h>.54f)continue;
        float score=h+std::max(0.f,along)*2.f;
        if(score<best){result=&s;best=score;}
    }
    return result;
}

namespace {
// The eye follows a continuous incline as the leading boot steps onto a
// small rock. For an edge a + u*e, maximize its height minus the horizontal
// distance to p. A steep edge attains the maximum at its high endpoint.
float approach(vec2 p,vec2 e,float y,float dy){
    float span=glm::dot(e,e),d=span-dy*dy;
    float u=dy>0?1.f:0.f;
    if(d>0){
        float area=std::abs(p.x*e.y-p.y*e.x);
        u=glm::clamp((glm::dot(p,e)+dy*area/std::sqrt(d))/span,0.f,1.f);
    }
    return y+u*dy-glm::length(p-u*e);
}
float ledgeFloor(const World& w,vec2 p,float level,bool smooth){
    float floor=level,grade=level;
    for(const auto& f:w.nearTiles(p)){
        // A rock rises at most 17 cm above its terrace and can straddle a
        // single 22 cm step down to the hillside. Keep higher layers apart.
        float a=f.y.x,b=a+f.y.y,c=a+f.y.z,top=std::max({a,b,c});
        if(top<=floor||top>level+rockReach)continue;
        vec2 q=p-f.a;
        vec2 lo=glm::min(vec2(0),glm::min(f.u,f.v)),hi=glm::max(vec2(0),glm::max(f.u,f.v));
        vec2 gap=q-glm::clamp(q,lo,hi);
        if(glm::dot(gap,gap)>sq(top-floor))continue;
        floor=std::max(floor,f.at(p));
        if(smooth&&grade<top){
            grade=std::max(grade,approach(q,f.u,a,f.y.y));
            grade=std::max(grade,approach(q,f.v,a,f.y.z));
            grade=std::max(grade,approach(q-f.u,f.v-f.u,b,c-b));
        }
    }
    // Outside the ledge, the soil can fall away almost as steeply as the
    // stone. Keep the eye within half a riser of the actual boot contact.
    return glm::clamp(grade,floor,floor+.075f);
}
// A floor is selected using the previous height, never simply the highest
// polygon at X/Z. A pedestrian can pass beneath a balcony without jumping
// onto it. The same applies to the open space under a wooden flight.
float support(const World& w,vec2 p,float y,bool smooth){
    if(inPond(p)&&y<pondLevel+.045f)return waterBed(p);
    if(inRiver(p)){
        // A bridge and the bed beneath it are separate layers. The last
        // granite tread joins the gravel shelf without raising the floor
        // to a fictitious street a metre above the water.
        if(std::abs(p.x)<2.44f&&y<.62f){
            float ramp=dockFloor(p);
            if(ramp>=0.f)return smooth?ramp:std::abs(p.x)<2.19f?0.f:std::abs(p.x)<2.33f?.17f:.34f;
            // A trailing foot can still be on the gravel as the leading
            // foot reaches the first stone. There is no dry tread at sea.
            return waterBed(p);
        }
        if(y<.11f)return waterBed(p);
    }
    float earth=w.terrainAt(p);
    float base=earth<=-999.f?ground(p):std::abs(p.y)<50.5f?std::max(earth,ground(p)):earth;
    float floor=base;
    // The low street-level decks are solid. A ceiling more than two
    // metres overhead leaves the space below available for a second floor.
    for(const auto& d:w.nearDecks(p)){
        if(!d.area.contains(p,footprintTolerance))continue;
        // A bridge has a second walking surface on the stream bed.
        // Keep probes from below on that layer, including the boot IK.
        if(d.passBelow&&std::abs(y-base)<.42f&&base+walkHeight<d.height-.14f)continue;
        bool plinth=d.height<=base+2.12f||p.x< -18.5f||std::abs(p.y)>46.8f||
                     (std::abs(p.y)>44.f&&std::abs(p.x)<bank+.17f);
        if((plinth&&floor==base)||std::abs(d.height-y)<std::abs(floor-y))floor=d.height;
    }
    float nearest=1.e6f;
    for(const auto& s:w.nearSteps(p)){
        vec2 q=s.local(p);
        if(std::abs(q.x)>s.width*.5f+footprintTolerance||
           q.y<-(smooth?.5f*s.run:0.f)||q.y>s.run*s.count+footprintTolerance)continue;
        float top=s.height(q.y,smooth);
        // A slab on the upper level may span the first few low risers.
        if(floor>top+2.12f&&std::abs(floor-y)<.55f)continue;
        if(q.y<0&&std::abs(s.lower.y-y)>.34f)continue;
        // Keep a lower walkable surface when the stair is overhead. A
        // nearby riser or stringer still blocks the body in clearStep.
        float underside=s.build==StairRun::Timber?s.height(q.y,false)-treadThickness(s):s.lower.y;
        if(s.build!=StairRun::Dock&&std::abs(floor-y)<.34f&&floor+walkHeight<=underside)continue;
        float error=std::abs(y-top);
        if(error<nearest){floor=top;nearest=error;}
    }
    if(p.x<ridge::brow&&floor>ridge::top)return ledgeFloor(w,p,floor,smooth);
    return floor;
}
}
float World::footing(vec2 p,float y,bool perched) const{
    float h=support(*this,p,y,false);
    return perched&&std::abs(h-y)>.32f?perchHeight(*this,p,y,h):h;
}
float World::floorAt(vec2 p,float y) const{return support(*this,p,y,true);}
const char* World::place(vec3 feet) const{
    vec2 p=horizontal(feet);
    if(auto stair=stepAt(p,feet.y)){
        float u=stair->local(p).y;
        if(u>=0&&u<=stair->run*stair->count)return stair->label;
    }
    for(auto it=decks.rbegin();it!=decks.rend();++it)
        if(std::abs(it->height-feet.y)<.165f&&it->area.contains(p,footprintTolerance))return it->label;
    return nullptr;
}
}
