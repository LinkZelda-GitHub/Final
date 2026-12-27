#include "world.hpp"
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
}
void World::indexPaths(){
    grid.cells.clear();
    grid.cells.resize(WalkGrid::rows*WalkGrid::columns);
    auto assign=[&](const Obstacle& box,unsigned index,std::vector<unsigned> WalkGrid::Cell::* field){
        vec2 h=std::abs(box.c)*box.half+std::abs(box.s)*vec2(box.half.y,box.half.x)+vec2(1.12f);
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
    grid.nWalls=walls.size();grid.nBarriers=barriers.size();
    grid.nDecks=decks.size();grid.nSteps=steps.size();
}
void World::deck(vec3 center,float width,float depth,const char* label){
    decks.push_back({footprint(*this,center,width,depth),pos(center).y,label});
}
void World::shelter(vec3 ceiling,float width,float depth){
    shelters.push_back({footprint(*this,ceiling,width,depth),pos(ceiling).y,nullptr});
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
    StairRun s{from,dir,span,length/count,(to.y-from.y)/count,count,label};
    steps.push_back(s);
    // A single source of dimensions for the visible tops, risers, player
    // support, step cadence and the inverse kinematics of each boot.
    mat4 saved=frame;
    frame=mat4(vec4(xz(side,0),0),vec4(up(1),0),vec4(xz(dir,0),0),vec4(from,1));
    for(int i=0;i<count;i++){
        float z=i*s.run,y=(i+1)*s.rise;
        float patina=.958f+.044f*sinf(i*4.11f+from.x);
        if(finish==Wood){
            float thickness=std::min(.059f,s.rise*.47f);
            box({0,y-thickness*.5f,z+s.run*.5f},{span,thickness,s.run},rgb(0xa96840)*patina,Wood);
            box({0,y-(s.rise+thickness)*.5f,z+.008f},{span-.018f,s.rise-thickness,.032f},
                rgb(0x70402b)*patina,Wood);
            box({0,y-thickness*.54f,z-.005f},{span,.73f*thickness,.012f},rgb(0xc08856),Wood);
            for(float k:{-1.f,1.f})
                box({k*(span*.5f-.068f),y-.026f,z-.012f},{.018f,.016f,.006f},rgb(0xb98b4d),Metal);
        }else{
            vec3 color=rgb(0xa6a39a)*patina;
            box({0,y*.5f,z+s.run*.5f},{span,y,s.run},color,finish);
            box({0,y-.031f,z-.006f},{span-.018f,.039f,.013f},color*1.073f,Trim);
        }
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
// A floor is selected using the previous height, never simply the highest
// polygon at X/Z. A pedestrian can pass beneath a balcony without jumping
// onto it. A stair run occupies its entire footprint down to the base.
float support(const World& w,vec2 p,float y,bool smooth){
    float base=ground(p),floor=base;
    // The low street-level decks are solid. A ceiling more than two
    // metres overhead leaves the space below available for a second floor.
    for(const auto& d:w.nearDecks(p)){
        if(!d.area.contains(p,footprintTolerance))continue;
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
        float error=std::abs(y-top);
        if(error<nearest){floor=top;nearest=error;}
    }
    return floor;
}
}
float World::footing(vec2 p,float y) const{return support(*this,p,y,false);}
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
