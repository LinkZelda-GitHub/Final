#include "world.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace zh;
namespace {
void check(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
}
vec2 flat(vec3 p){return {p.x,p.z};}
vec2 doorNormal(const Door& d){return {-d.axis.y,d.axis.x};}
bool firstShops(const Door& d){
    return std::string(d.label)=="桂花酿"||std::string(d.label)=="锦绣坊";
}
struct Walk {
    World& w;
    float stride;
    Camera c;
    unsigned frames=0;
    vec2 here()const{return flat(c.feet());}
    void start(vec2 p){
        c.eye=w.landing(p,lane)+up(eyeHeight);
        check(glm::distance(p,here())<.002f,"blocked route start");
    }
    void move(vec2 d,float step){
        c.yaw=glm::degrees(atan2f(d.x,-d.y));
        c.move(w,{0,0,1},step);
        check(w.canStand(here(),c.feet().y),"entered an obstacle");
        ++frames;
    }
    void go(vec2 p){
        for(int n=0;glm::distance(p,here())>.001f;n++){
            vec2 from=here();
            float y=c.feet().y;
            move(p-from,std::min(stride,glm::distance(p,from)));
            if(n>2800||glm::distance(p,from)-glm::distance(p,here())<.0001f){
                std::cerr<<"Stopped at "<<from.x<<" "<<y<<" "<<from.y<<" heading to "<<p.x<<" "<<p.y<<"\n";
                throw std::runtime_error("indoor route blocked");
            }
            check(std::abs(y-c.feet().y)<stride*.9f+.009f,"step discontinuity");
        }
    }
    void height(float y)const{
        check(std::abs(c.feet().y-y)<.002f,"incorrect floor");
    }
    void tag(const std::string& name)const{
        auto place=w.place(c.feet());
        check(place&&std::string(place)==name,"missing "+name);
    }
    void toggle(Door& d){
        check(w.toggleDoor(c.feet()),"cannot slide door");
        w.tickDoors(1.f,c.feet());
        check((d.opening&&d.progress==1)||(!d.opening&&!d.progress),"blocked sliding leaf");
    }
    void rear(Door& d){
        vec2 front=flat(d.sill),out=doorNormal(d),outside=front+out*1.24f;
        const Deck* back=nullptr;
        for(auto& deck:w.decks)if(deck.label&&std::string(deck.label)=="穿堂后门"){
            auto q=d.local(deck.area.center);
            if(std::abs(q.x)<.01f&&q.y<-3.f&&q.y>-7.f)back=&deck;
        }
        check(back!=nullptr,"missing alley gate");
        start(outside);
        move(-out,3.2f); // A sprint cannot enter before the shutters slide open.
        check(d.local(here()).y>.24f,"slipped through a closed door");
        toggle(d);go(front);height(d.sill.y);
        go(front-out*1.36f);toggle(d);
        check(!d.opening,"front door did not close");
        go(back->area.center);height(d.sill.y);tag("穿堂后门");
        go(back->area.center-out*1.01f);height(lane);
        // An off-centre walk must also clear the jambs and furniture.
        for(float side:{-.434f,.434f}){
            vec2 end=back->area.center-out*.823f+side*d.axis;
            vec2 inner=front-out*1.328f+side*d.axis;
            go(end);go(inner);height(d.sill.y);go(end);height(lane);
        }
        go(front-out*1.36f);height(d.sill.y);tag(d.label);
        toggle(d);go(outside);height(lane);toggle(d);
    }
    void roof(){
        auto same=[](const char* label){return label&&std::string(label)=="云水居 · 木梯";};
        Door* door=nullptr;
        for(auto& d:w.doors)if(d.sill.x<0&&std::string(d.label)=="云水居")door=&d;
        const StairRun* first=nullptr;const StairRun* second=nullptr;
        for(auto& r:w.steps)if(same(r.label)&&r.count==9)
            (r.lower.y<lane+.7f?first:second)=&r;
        check(door&&first&&second,"missing courtyard stair");
        auto end=[](const StairRun& r){return flat(r.lower)+r.forward*(r.run*r.count);};
        float y=second->height(second->run*second->count,false);
        vec2 out=doorNormal(*door),front=flat(door->sill);
        vec2 entry=flat(first->lower)+out*.502f,foyer={entry.x,front.y};
        vec2 turn=end(*first)-out*.482f,exit=flat(second->lower)-out*.482f;
        vec2 top=end(*second)+out*.624f,deck={top.x,front.y};
        vec2 canal=front-out*.609f,alley=end(*first)-out*.504f;alley.y=front.y;
        vec2 garden=deck+vec2(-1.693f,1.683f);
        start(front+out*1.24f);toggle(*door);
        go(foyer);go(entry);go(turn);height(second->lower.y);go(exit);go(top);height(y);
        go(deck);tag("云水居 · 花台");go(canal);move(out,2.f);height(y);go(canal);
        go(garden);height(y);go(alley);height(y);move(-out,2.f);height(y);go(alley);
        go(deck);go(top);go(exit);go(turn);go(entry);go(foyer);height(door->sill.y);
        go(front-out*1.275f);toggle(*door);go(front-out*6.92f);height(lane);
        // The gate to the western trail is visible from the back threshold.
        go({-16.66f,6.66f});height(lane);
    }
    // Through one shop, up the returning flight, over the side street,
    // down the neighbour's L stair and back out to the canal. Return
    // along the complete path without repositioning the walking camera.
    void circuit(bool east){
        Door* a=nullptr;Door* b=nullptr;
        for(auto& d:w.doors){
            if((d.sill.x>0)!=east)continue;
            if(std::string(d.label)==(east?"兰亭茶":"听雨阁"))a=&d;
            if(std::string(d.label)==(east?"桂花酿":"锦绣坊"))b=&d;
        }
        check(a&&b,"pair of linked shops missing");
        auto find=[&](Door& d,int n,bool upper)->const StairRun&{
            for(auto& r:w.steps)if(r.count==n&&glm::distance(flat(d.sill),flat(r.lower))<6.f
                &&(r.lower.y>lane+.7f)==upper)return r;
            throw std::runtime_error("missing stair flight");
        };
        auto end=[](const StairRun& r){return flat(r.lower)+r.forward*(r.run*r.count);};
        auto& ra=find(*a,9,false);auto& sa=find(*a,9,true);
        auto& rb=find(*b,6,false);auto& sb=find(*b,13,true);
        vec2 out=doorNormal(*a);
        vec2 throat=flat(ra.lower)+out*.486f;
        vec2 outsideA=flat(a->sill)+out*1.23f,entry={throat.x,a->sill.z};
        vec2 turnA=end(ra)-out*(ra.width*.5f);
        vec2 turnB=flat(sa.lower)-out*(sa.width*.5f);
        vec2 top=end(sa)+out*.686f,hall={top.x,a->sill.z};
        vec2 view=flat(a->sill)+out*(east?.928f:.615f);
        const std::string label=east?"茶香连廊":"绣桥连廊";
        const Deck* span=nullptr;
        for(auto& d:w.decks)
            if(d.label&&std::string(d.label)==label&&d.area.half.x>.5f)span=&d;
        check(span!=nullptr,"missing gallery");
        vec2 center=span->area.center;
        vec2 from{center.x,a->sill.z},to{center.x,b->sill.z};
        vec2 viewB=flat(b->sill)+out*.95f;
        vec2 loft=flat(b->sill)-out*2.23f,exit=end(sb)+sb.forward*.6f;
        vec2 loftTurn{loft.x,exit.y},corner=end(rb)+.5f*sb.width*rb.forward;
        vec2 aisle=flat(rb.lower)+out*.48f;
        vec2 foyer=flat(b->sill)-out*1.407f,outsideB=flat(b->sill)+out*1.24f;

        // The covered walk must leave a continuous street-level route.
        vec2 under=center-out*3.52f;
        check(std::any_of(w.shelters.begin(),w.shelters.end(),[&](const Deck& roof){
            return roof.area.contains(center,.0003f)&&roof.height>span->height+2.f;
        }),"uncovered upper gallery");
        start(under);go(center);height(lane);
        vec2 side=center+out*(east?3.f:2.142f);
        go(side);height(lane);
        // Pass behind the west stall and turn back onto the quay.
        if(!east){go(side+vec2(0,1.68f));go(side+vec2(1.375f,1.68f));}
        height(lane);

        start(outsideA);toggle(*a);go(entry);height(a->sill.y);
        go(throat);go(turnA);height(sa.lower.y);go(turnB);go(top);height(span->height);
        go(hall);go(view);height(span->height);
        move(out,3.8f);height(span->height);go(view);
        go(hall);go(from);go(center);tag(label);height(span->height);
        for(float s:{-1.f,1.f}){
            move(out*s,2.2f);
            check(glm::distance(here(),center)<.668f,"gallery rail failed");
            go(center);
        }
        go(to);go(viewB);height(span->height);
        go(loft);go(loftTurn);go(exit);go(corner);height(sb.lower.y);go(aisle);go(foyer);
        height(b->sill.y);toggle(*b);go(outsideB);height(lane);toggle(*b);
        c.perspective(w,!c.thirdPerson);
        toggle(*b);go(foyer);toggle(*b);go(aisle);go(corner);go(exit);go(loftTurn);go(loft);
        go(to);go(center);height(span->height);go(from);go(hall);
        go(top);go(turnB);go(turnA);go(throat);go(entry);go(outsideA);height(lane);
        toggle(*a);
    }
};
}
int main(){
    try{
        World w;w.build();
        int through=0,original=0;
        for(auto& d:w.doors)(firstShops(d)?original:through)++;
        check(through==14&&original==4,"missing main-street shop");
        unsigned n=0;
        for(float stride:{.86f/120,2.15f/60,5.84f/24}){
            Walk route{w,stride,{}};
            for(auto& d:w.doors)if(!firstShops(d))route.rear(d);
            for(bool east:{true,false})route.circuit(east);
            route.roof();
            n+=route.frames;
        }
        std::cout<<through<<" through houses, roof terrace, two elevated links, both directions, "<<n<<" movement frames\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
