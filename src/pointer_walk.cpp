#include "pointer_walk.hpp"
#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace zh {
namespace {
vec2 flat(vec3 p){return {p.x,p.z};}
vec3 at(vec2 p,float y){return {p.x,y,p.y};}
float span(vec3 from,vec3 to){return glm::distance(flat(from),flat(to));}
bool walking(const Camera& c){return !(c.fly||c.tour||c.inspecting||c.boat.active()||c.traverse.controlling());}

// Sample the same supports and clearances as Camera::move. A path edge must
// stay on its own segment. The player may slide along a wall when driving
// manually, but a slide cannot certify that a waypoint beyond it is reachable.
bool clear(const World& w,vec3 a,vec3 b,float pad=0.f){
    vec2 margin=pad*vec2(b.z-a.z,a.x-b.x)/std::max(.001f,span(a,b));
    int n=std::max(1,int(std::ceil(span(a,b)/.065f)));
    float y=a.y;
    for(int k=1;k<=n;k++){
        vec2 p=glm::mix(flat(a),flat(b),float(k)/n);
        float h=w.floorAt(p,y);
        if(std::abs(y-h)>.219f||!w.canStand(p,h))return false;
        if(pad>0&&(!w.canStand(p-margin,h)||!w.canStand(p+margin,h)))return false;
        y=h;
    }
    return std::abs(y-b.y)<.025f;
}

// Favour passing slightly wide of posts. Leave the full legal footprint
// available for narrow passages where the extra room does not exist.
bool tight(const World& w,vec3 foot){
    vec2 p=flat(foot);
    if(foot.y<lane+2.48f)
        for(auto& o:w.nearWalls(p))if(o.contains(p,shoulderRadius+.09f))return true;
    for(auto& b:w.nearBarriers(p)){
        if(b.top<=foot.y+.031f||b.bottom>=foot.y+walkHeight)continue;
        if(b.area.contains(p,shinRadius+.09f))return true;
    }
    return false;
}
}

// A straight click never allocates a grid. If the line crosses a post,
// corner or landing, grow only the portion of a local grid that is needed.
// Use the starting position as the origin so that even a player already
// resting against a wall has a valid initial sample.
struct PointerWalk::Search {
    struct Node {
        vec3 p;
        int x,z,parent;
        float length,cost;
        int key()const{
            // Search radius <= 30 m at 20 cm spacing. Distinguish floors
            // at identical horizontal positions, e.g. a gallery over a lane.
            return ((x+160)*321+z+160)*128+int(std::round(p.y*2));
        }
    };
    struct Ticket {
        float estimate;
        int id;
        bool operator<(Ticket b)const{
            return estimate==b.estimate?id>b.id:estimate>b.estimate;
        }
    };
    std::vector<Node> nodes;
    std::priority_queue<Ticket> pending;
    std::unordered_map<int,int> best;
    vec3 origin,target;
    float budget;
    int expanded=0;
    Search(vec3 from,vec3 to):origin(from),target(to){
        // Allow two returning flights of stairs, but not a long detour
        // to another bridge when the opposite bank was clicked.
        budget=std::min(30.f,1.22f*span(from,to)+3.f+2.55f*std::abs(from.y-to.y));
        nodes.reserve(256);
        best.reserve(256);
        nodes.push_back({from,0,0,-1,0,0});
        best[nodes[0].key()]=0;
        pending.push({0,0});
    }
    // Round each corner with a quadratic curve. Trim it progressively
    // tighter at a narrow stair landing. Never infer walkability from
    // visual smoothness: test the support under every piece of the bend.
    static void bend(const World& w,vec3 a,vec3 b,vec3 c,std::vector<Point>& route){
        vec2 incoming=glm::normalize(flat(b-a)),out=glm::normalize(flat(c-b));
        float turn=glm::clamp(1-glm::dot(incoming,out),0.f,1.95f);
        float d=std::min({1.03f,.45f*span(a,b),.45f*span(b,c)});
        for(;d>.067f&&turn>.01f;d*=.66f){
            std::array<vec3,11> points;
            bool valid=true;
            for(int k=0;k<=10;k++){
                float t=k*.1f;
                auto q=flat(b)+d*(sq(t)*out-sq(1-t)*incoming);
                points[k]=at(q,w.floorAt(q,b.y));
                if(std::abs(points[k].y-b.y)>d*.86f+.05f||
                   (k&&!clear(w,points[k-1],points[k],std::min(.032f,d*.135f)))){valid=false;break;}
            }
            if(!valid)continue;
            float speed=glm::clamp(.21f+.68f*d/std::sqrt(turn),.26f,1.f);
            for(auto p:points)route.push_back({p,speed});
            return;
        }
        route.push_back({b,turn>.01f?.26f:1.f});
    }
    void finish(const World& w,int id,std::vector<Point>& route){
        // Collapse straight grid runs, then pull out redundant turns only
        // where the actual traversable surface permits the shorter chord.
        std::vector<vec3> reverse{target};
        for(int i=id;i>0;){
            const auto& a=nodes[i];
            int j=a.parent;
            reverse.push_back(a.p);
            int dx=a.x-nodes[j].x,dz=a.z-nodes[j].z;
            while(j>0){
                int k=nodes[j].parent;
                if(nodes[j].x-nodes[k].x!=dx||nodes[j].z-nodes[k].z!=dz)break;
                j=k;
            }
            i=j;
        }
        std::vector<vec3> corners{origin};
        for(auto it=reverse.rbegin();it!=reverse.rend();++it){
            if(span(*it,corners.back())<.001f)continue;
            while(corners.size()>1&&clear(w,corners[corners.size()-2],*it,.057f))corners.pop_back();
            corners.push_back(*it);
        }
        route.push_back({origin,1.f});
        for(size_t k=1;k+1<corners.size();k++)bend(w,corners[k-1],corners[k],corners[k+1],route);
        route.push_back({target,.19f});
    }
    bool advance(const World& w,float dt,std::vector<Point>& route){
        // Budget by elapsed time to keep click latency similar at 20 and
        // 120 Hz. Also bound stale queue entries and the total search.
        int allowance=std::clamp(int(dt*6600.f),54,232);
        int until=expanded+allowance;
        for(int k=0;k<3*allowance&&expanded<until;k++){
            if(pending.empty()||expanded>=1400)return true;
            int id=pending.top().id;
            pending.pop();
            const Node cur=nodes[id];
            if(best.at(cur.key())!=id)continue;
            ++expanded;
            if(span(cur.p,target)<.46f&&clear(w,cur.p,target)){
                finish(w,id,route);
                return true;
            }
            for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++){
                if(!dx&&!dz)continue;
                int x=cur.x+dx,z=cur.z+dz;
                vec2 q=flat(origin)+.20f*vec2(x,z);
                float leg=dx&&dz?.2828427f:.2f;
                float length=cur.length+leg,remaining=glm::distance(q,flat(target));
                if(length+remaining>budget)continue;
                float y=w.floorAt(q,cur.p.y);
                Node candidate{at(q,y),x,z,id,length,cur.cost+leg};
                int key=candidate.key();
                auto previous=best.find(key);
                if(previous!=best.end()&&nodes[previous->second].cost<=candidate.cost+.0001f)continue;
                if(!w.canStand(q,y)||!clear(w,cur.p,candidate.p))continue;
                if(tight(w,candidate.p))candidate.cost+=.1f;
                if(auto run=w.stepAt(q,y);run&&run->count>1){
                    auto local=run->local(q);
                    if(local.y>0&&local.y<run->run*run->count){
                        float edge=std::abs(local.x)/run->width;
                        float across=std::abs(run->forward.x*dz-run->forward.y*dx);
                        candidate.cost+=.34f*glm::smoothstep(.09f,.37f,edge)+.12f*across;
                    }
                }
                if(cur.parent>=0){
                    auto& before=nodes[cur.parent];
                    if(dx!=cur.x-before.x||dz!=cur.z-before.z)candidate.cost+=.031f;
                }
                if(previous!=best.end()&&nodes[previous->second].cost<=candidate.cost+.0001f)continue;
                float estimate=1.34f*remaining+1.85f*std::abs(y-target.y);
                int index=int(nodes.size());
                nodes.push_back(candidate);
                best[key]=index;
                pending.push({candidate.cost+estimate,index});
            }
        }
        return false;
    }
};

void PointerWalk::cancel(){
    search.reset();
    route.clear();
    next=0;
    heading={};
    stalled=0;
    stopped=false;
}
void PointerWalk::fail(){
    cancel();
    stopped=true;
}
bool PointerWalk::start(const World& w,const Camera& c,vec3 hit){
    cancel();
    if(!walking(c)||!std::isfinite(hit.x)||!std::isfinite(hit.y)||!std::isfinite(hit.z))return false;
    vec3 from=c.feet();
    if(span(from,hit)>range||hit.y<.25f||hit.y>26.f)return false;
    vec2 p=flat(hit);
    float y=w.floorAt(p,hit.y);
    if(!w.canStand(p,y))return false;
    // Depth can hit the riser, tread, or rounded nosing, whereas the
    // eye travels on a continuous ramp. Elsewhere require the floor itself.
    float tread=w.footing(p,y);
    bool step=w.stepAt(p,y)&&std::abs(hit.y-y)<.116f;
    if(!step&&std::abs(hit.y-tread)>.056f)return false;
    destination=at(p,y);
    marker=at(p,tread);
    if(glm::distance(from,destination)<.068f)return true;
    relocation=c.relocation;
    previous=from;
    if(clear(w,from,destination))route={{from,1.f},{destination,.19f}};
    else search=std::make_shared<Search>(from,destination);
    return true;
}

vec2 PointerWalk::direction(const World& w,const Camera& c,float dt){
    if(!active()||!(dt>0))return {};
    dt=std::min(.05f,dt);
    if(!walking(c)||relocation!=c.relocation){cancel();return {};}
    if(search){
        if(!search.unique())search=std::make_shared<Search>(*search);
        if(!search->advance(w,dt,route))return {};
        search.reset();
        if(route.empty()){fail();return {};}
    }
    vec3 here=c.feet();
    if(span(here,previous)<dt*.025f)stalled+=dt;
    else stalled=0;
    previous=here;
    if(stalled>.29f){fail();return {};}
    next=std::max(next,size_t(1));
    while(next<route.size()){
        auto a=route[next-1],b=route[next];
        vec2 delta=flat(b.p-here);
        float d=glm::length(delta);
        bool last=next+1==route.size();
        // Cut across the corner's bisector. Testing the incoming leg
        // alone can turn the player backwards after a short inside cut.
        bool passed=!last&&d<.35f&&glm::dot(delta,glm::normalize(flat(b.p-a.p))+
                                      glm::normalize(flat(route[next+1].p-b.p)))<=0;
        if(d<(last?.065f:.018f)||passed){
            if(std::abs(b.p.y-here.y)>.31f){fail();return {};}
            ++next;
            continue;
        }

        // Pursue a point a short way down the verified curve. Chords
        // through the scenery are rejected even when the curve is clear.
        float speed=glm::mix(b.speed,1.f,glm::smoothstep(0.f,.81f,d));
        if(!last)speed=std::min(speed,glm::mix(a.speed,1.f,glm::smoothstep(0.f,.41f,span(here,a.p))));
        float look=std::max(.138f,dt*6.32f*speed)-d;
        for(size_t i=next+1;look>0&&i<route.size();i++){
            vec3 p=route[i-1].p,q=route[i].p;
            float length=std::max(.0001f,span(p,q));
            vec2 target=glm::mix(flat(p),flat(q),std::min(look/length,1.f));
            if(!clear(w,here,at(target,w.floorAt(target,p.y)),.013f))break;
            delta=target-flat(here);
            look-=length;
        }
        float length=glm::length(delta);
        if(length<.002f){++next;continue;}
        speed=std::min(speed,length/(dt*5.85f));
        // Round the remaining steering change even at a sharp, unfilleted
        // jamb. Take a small pivot step until facing the new direction.
        vec2 desired=delta/length;
        float limit=dt*7.8f;
        float cosine=glm::dot(desired,heading);
        if(heading!=vec2{}&&cosine<std::cos(limit)){
            vec2 left(-heading.y,heading.x);
            heading=glm::normalize(std::cos(limit)*heading+
                std::copysign(std::sin(limit),glm::dot(desired,left))*left);
            speed=std::min(speed,.08f+.33f*glm::smoothstep(.76f,1.f,cosine));
        }else heading=desired;
        return heading*speed;
    }
    cancel();
    return {};
}
} // namespace zh
