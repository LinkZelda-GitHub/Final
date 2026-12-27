#include "traveler.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace zh;
vec2 flat(vec3 p){return {p.x,p.z};}
vec3 line(vec2 direction){return {direction.x,0,direction.y};}
float facing(vec2 d){return glm::degrees(atan2f(d.x,-d.y));}
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

// Reconstruct the same blended arm vertices as the renderer, including
// the fingers' grip morph and the mixed shoulder and elbow seams.
struct Probe {
    Traveler actor{Traveler::Output::Palette};
    std::vector<Traveler::SkinVertex> vertices,legs;
    std::array<float,3> minimum;
    int contacts=0,samples=0;
    Probe(){
        for(auto v:actor.skinVertices()){
            // Arm, forearm and hand pairs in the renderer's joint palette.
            auto arm=[](float j){return j>=9&&j<=14;};
            if(arm(v.weights.x)||arm(v.weights.y))vertices.push_back(v);
            auto leg=[](int j){return (j>=3&&j<=8)||j==20||j==21;};
            if(leg(int(v.weights.x))||leg(int(v.weights.y)))legs.push_back(v);
        }
        check(vertices.size()>1000&&legs.size()>1000,"incomplete limb skin");
        minimum.fill(100.f);
    }
    void start(const World& w,vec3 p,float yaw){
        actor.setWorld(&w);
        actor.reset(p,yaw);
    }
    template<class Distance> void measure(vec3 p,float yaw,Distance distance,bool firstPerson=false,
                                          bool checkFeet=false){
        actor.update(p,yaw,1.f/45,firstPerson);
        auto a=actor.palette();
        bool hit=false;
        auto gapAt=[&](const Traveler::SkinVertex& v){
            vec4 rest(v.position+v.shift*a.expression.y,1);
            int j=int(v.weights.x),k=int(v.weights.y);
            return distance(glm::mix(vec3(a.joints[j]*rest),vec3(a.joints[k]*rest),v.weights.z));
        };
        if(checkFeet){
            auto boots=actor.boots();
            check(std::min(boots[0].clearance,boots[1].clearance)<.014f,"missing stair support");
            for(auto& v:legs)check(gapAt(v)>=-.001f,"leg clipped a stair or railing");
        }
        for(const auto& v:vertices){
            float gap=gapAt(v);
            int group=(int(std::max(v.weights.x,v.weights.y))-9)/2;
            minimum[group]=std::min(minimum[group],gap);
            if(!std::isfinite(gap)||gap<0)hit=true;
        }
        contacts+=hit;
        samples++;
    }
    void report(const char* name){
        std::cout<<name<<" frames="<<samples<<" hit="<<contacts<<" upper="<<minimum[0]
                 <<" wrist="<<minimum[1]<<" hand="<<minimum[2]<<"\n";
        check(samples>0&&contacts==0,"arm crossed contact face");
        minimum.fill(100.f);contacts=samples=0;
    }
};

void stairPasses(World& w,Probe& probe,int steps){
    for(const auto& run:w.steps){
        if(run.count!=steps)continue;
        bool stage=steps==14;
        bool enclosed=steps==4||steps==9||steps==10||steps==16;
        float length=run.count*run.run;
        vec2 across(run.forward.y,-run.forward.x);
        for(float side:{-1.f,1.f}){
            bool wall=!stage&&side>0;
            float centerline=.5f*run.width-(stage||wall?0.f:.028f);
            float limit=centerline-(stage?.079f:wall?0.f:.049f);
            // Walk up and down along the two extreme traversable lines.
            float offset=centerline;
            auto position=[&](float t,float x){
                vec3 p=run.lower+line(across)*(side*x)+line(run.forward)*t;
                p.y=run.height(t,true);
                return p;
            };
            for(int j=0;j<=55;j++){
                float t=.075f+(length-.15f)*j/55.f;
                while(offset>=0){
                    vec3 p=position(t,offset);
                    if(w.canStand(flat(p),p.y))break;
                    offset-=.004f;
                }
            }
            check(offset>.14f,"stair corridor narrowed too far");
            // Alternate the walking and sprint descent across the two
            // edges of each flight, including both sides of a switchback.
            std::array<float,3> speeds{-2.08f,3.39f,5.84f};
            if(enclosed)speeds={side<0?-1.24f:-2.10f,side<0?2.10f:1.24f,0};
            std::vector<const Barrier*> close;
            for(float speed:speeds){
                if(!speed)continue;
                float yaw=facing(run.forward*speed);
                int n=int(std::ceil((length-.15f)*45/std::abs(speed)));
                for(int i=0;i<=n;i++){
                    float t=.075f+(length-.15f)*(speed>0?i:n-i)/float(n);
                    vec3 p=position(t,offset);
                    if(!i)probe.start(w,p,yaw);
                    // Upper and lower runs of a stairway share a divider.
                    // Measure the nearest segments at this height, including
                    // the corner post at each end and the stair nosings.
                    if(enclosed){
                        close.clear();
                        for(auto& b:w.nearBarriers(flat(p))){
                            if(b.top>p.y-.35f&&b.bottom<p.y+1.67f&&b.area.contains(flat(p),.65f))
                                close.push_back(&b);
                        }
                        probe.measure(p,yaw,[&](vec3 v){
                            float gap=v.y-run.height(run.local(flat(v)).y,false);
                            for(auto b:close){
                                float y=std::max(v.y-b->top,b->bottom-v.y);
                                if(y>gap)continue;
                                const auto& o=b->area;
                                vec2 d=flat(v)-o.center;
                                vec2 q=glm::abs(vec2(o.c*d.x-o.s*d.y,o.s*d.x+o.c*d.y))-o.half;
                                gap=std::min(gap,std::max({q.x,q.y,y}));
                            }
                            return gap;
                        },speed<0,true);
                        continue;
                    }
                    probe.measure(p,yaw,[&](vec3 v){
                        vec2 local=run.local(flat(v));
                        if(local.y<0||local.y>length)return 1.f;
                        if(!wall){
                            float y=run.lower.y+local.y*run.rise/run.run;
                            float cap=stage?.987f+.104f*(1-local.y/length):.983f;
                            if(v.y>y+cap+.049f)return 1.f;
                        }
                        return limit-local.x*side;
                    },speed>5.f);
                }
            }
        }
    }
}

void bridgesAndBalconies(World& w,Probe& probe){
    for(float z:bridges)for(float side:{-1.f,1.f}){
        for(int i=0;i<=140;i++){
            float x=(i/70.f-1)*reach;
            float off=bridgeWidth(z)-.32f;
            while(off>0&&!w.canStand({x,z+side*off},bridgeHeight(x,z)))off-=.003f;
            check(off>.7f,"bridge narrowed too far");
            vec3 p{x,bridgeHeight(x,z),z+off*side};
            if(!i)probe.start(w,p,90);
            probe.measure(p,90,[&](vec3 v){
                float y=v.y-bridgeHeight(v.x,z);
                float gap=bridgeWidth(z)-(v.z-z)*side;
                float margin=y<.893f?.059f:0.f;
                float step=reach*8/(z==0?32.f:26.f);
                float d=std::abs(std::remainder(v.x+reach,step));
                if(y<1.278f&&d<.1325f)margin=.135f;
                if(std::abs(std::abs(v.x)-reach)<.195f&&v.y<2.23f)margin=.195f;
                return gap-margin;
            });
        }
    }
    probe.report("bridges");
    int original=0;
    for(auto& door:w.doors){
        std::string_view label(door.label);
        if(label!="锦绣坊"&&label!="桂花酿")continue;
        original++;
        vec2 front(-door.axis.y,door.axis.x);
        vec2 origin=flat(door.sill)-.15f*front;
        float half=0,level=0;
        for(auto& r:w.steps)if(r.count==6&&glm::distance(flat(r.lower),origin)<6){
            half=.33f+std::abs(door.local(flat(r.lower)).x);
            level=r.lower.y+3.402f;
        }
        check(half>2.f,"missing balcony");
        auto height=[&](float x){return 1.588f-.376f*sq(x/half);};
        for(float speed:{-1.f,1.f}){
            float yaw=facing(door.axis*speed);
            for(int i=0;i<=46;i++){
                float x=speed*(i/23.f-1)*1.195f;
                vec2 q=origin+x*door.axis+(height(x)-.265f)*front;
                vec3 p=line(q)+up(level);
                if(!i)probe.start(w,p,yaw);
                probe.measure(p,yaw,[&](vec3 v){
                    vec2 d=door.local(flat(v));
                    if(v.y>level+.971f)return 1.f;
                    return height(d.x)-.046f-(d.y+.15f);
                });
            }
        }
    }
    check(original==4,"missing original gallery");
    probe.report("balconies");
}
// The music room and the tea house have straight railings. The gallery
// bridges joining them to the existing shops are accessible on both sides.
void galleries(World& w,Probe& probe){
    int balconies=0,bridges=0;
    for(const auto& d:w.decks){
        if(!d.label)continue;
        std::string_view label(d.label);
        bool balcony=label=="兰亭茶 · 观景阳台"||label=="听雨阁 · 观景阳台";
        bool bridge=label=="绣桥连廊"||label=="茶香连廊";
        if(!balcony&&!bridge)continue;
        const auto& deck=d.area;
        if(deck.half.x<.20f)continue; // A short sill at either end of the bridge.
        balcony?++balconies:++bridges;
        vec2 axis(deck.c,-deck.s),normal(deck.s,deck.c);
        float span=deck.half.x-(balcony?.365f:.284f);
        float rail=deck.half.y-(balcony?.051f:.045f);
        for(float side:{-1.f,1.f}){
            if(balcony&&side<0)continue;
            for(float direction:{-1.f,1.f}){
                float yaw=facing(axis*direction);
                for(int i=0;i<=35;i++){
                    float u=direction*span*(2.f*i/35.f-1);
                    vec2 q=deck.center+axis*u+normal*(side*(rail-.247f));
                    vec3 p=line(q)+up(d.height);
                    check(w.canStand(q,p.y)&&std::abs(w.floorAt(q,p.y)-p.y)<.001f,"blocked gallery");
                    if(!i)probe.start(w,p,yaw);
                    probe.measure(p,yaw,[&](vec3 v){
                        vec2 delta=flat(v)-deck.center;
                        if(v.y>d.height+1.024f||std::abs(glm::dot(delta,axis))>deck.half.x)return 1.f;
                        return rail-.059f-side*glm::dot(delta,normal);
                    });
                }
            }
        }
    }
    check(balconies==2&&bridges==2,"incomplete upper galleries");
    probe.report("tea and music galleries");
}
void turns(World& w,Probe& probe){
    for(auto& low:w.steps)if(low.count==6){
        auto high=std::find_if(w.steps.begin(),w.steps.end(),[&](const StairRun& s){
            return s.count==13&&glm::distance(s.lower,low.lower)<4.f;
        });
        check(high!=w.steps.end(),"missing upper run");
        vec3 across=line(high->forward),along=line(low.forward);
        vec3 corner=high->lower-along*(.5f*high->width);
        float radius=.322f,arc=.5f*PI*radius;
        for(float sign:{-1.f,1.f}){
            for(int j=0;j<=55;j++){
                float s=(sign>0?j:55-j)*.045f-.896f;
                float a=glm::clamp(s/radius,0.f,PI*.5f);
                vec3 p=corner+radius*(along*std::sin(a)-across*std::cos(a))
                       +along*std::min(s,0.f)+across*std::max(s-arc,0.f);
                p.y=w.floorAt(flat(p),corner.y);
                check(w.canStand(flat(p),p.y),"corner clearance lost");
                float yaw=facing(sign*flat(along*std::cos(a)+across*std::sin(a)));
                if(!j)probe.start(w,p,yaw);
                probe.measure(p,yaw,[&](vec3 v){
                    float x=glm::dot(v-corner,across),z=glm::dot(v-corner,along);
                    float y=v.y-corner.y-1.043f;
                    // Signed distance to the end posts and the two banks of
                    // uprights on either side of the ninety-degree landing.
                    float a=std::max({std::abs(x+.028f)-.049f,z-.049f,y-z*low.rise/low.run});
                    float b=std::max({std::abs(z-.028f)-.049f,-x-.049f,y-x*high->rise/high->run});
                    return std::min(a,b);
                });
            }
        }
    }
    probe.report("wooden landings");
    for(float s:{-1.f,1.f})for(float sign:{-1.f,1.f}){
        float lip=48.4f-(s>0?3.287f:2.287f)+.038f;
        for(int i=0;i<=94;i++){
            vec3 p{sign*2.61f*(i/47.f-1),3.36f,s*(lip+.292f)};
            check(w.canStand(flat(p),p.y),"stage apron blocked");
            if(!i)probe.start(w,p,90*sign);
            probe.measure(p,90*sign,[&](vec3 v){
                float width=.047f;
                float post=std::abs(std::remainder(v.x+4.54f,9.08f/9.f));
                if(post<.079f)width=.079f;
                if(v.y>3.36f+(post<.079f?.95f:.803f))return 1.f;
                return v.z*s-lip-width;
            });
        }
    }
    probe.report("stage parapets");
}

void doorTracks(World& w,Probe& probe){
    for(auto& door:w.doors)for(float side:{-1.f,1.f}){
        vec2 front(-door.axis.y,door.axis.x);
        vec2 jamb=flat(door.sill)+side*.5f*door.width*door.axis;
        // A stall or display on one side of the new through shops can
        // occupy the jamb. Move along the same leaf towards the handle
        // until we find an accessible spot, still within arm's reach.
        vec2 target{};
        bool found=false;
        for(int i=0;i<=10&&!found;i++){
            vec2 along=jamb-side*(.05f*i)*door.axis;
            for(float d=.10f;d<.40f;d+=.003f){
                target=along+d*front;
                if(w.canStand(target,w.floorAt(target,lane))){found=true;break;}
            }
        }
        check(found,"door display blocked");
        vec3 p=line(target)+up(w.floorAt(target,lane));
        float yaw=facing(-side*door.axis);
        probe.start(w,p,yaw);
        for(int j=0;j<=36;j++){
            door.progress=1-std::abs(j-18)/18.f;
            check(w.canStand(flat(p),p.y),"leaf crossed standing area");
            float x=door.offset();
            probe.measure(p,yaw,[&](vec3 v){
                vec2 local=door.local(flat(v));
                float u=std::abs(local.x)-x;
                if(u<0||u>.5f*door.width)return 1.f;
                return local.y-(u<.064f?.076f:.0415f);
            });
        }
    }
    probe.report("door tracks");
}

void armFreedom(){
    World w;w.barrier({7,lane+1.f,8},{.2f,2,8});
    Traveler free(Traveler::Output::Palette),close(Traveler::Output::Palette);
    close.setWorld(&w);
    vec3 start{7.36f,lane,11};
    free.reset(start,0);close.reset(start,0);
    float correction=0;
    for(int j=0;j<=165;j++){
        vec3 p=start-dz(j*.04f)+dx(std::max(0,j-100)*.024f);
        free.update(p,0,1.f/60);close.update(p,0,1.f/60);
        auto a=free.palette(),b=close.palette();
        for(int i=9;i<=12;i++){
            auto relative=[&](const Traveler::Palette& pose){
                return glm::transpose(glm::mat3(pose.joints[i]))*glm::mat3(pose.joints[i+2]);
            };
            auto diff=relative(a)-relative(b);
            for(int k=0;k<3;k++)check(glm::length(diff[k])<.0001f,"twisted elbow or wrist");
        }
        float delta=glm::length(a.joints[9][1]-b.joints[9][1]);
        correction=std::max(correction,delta);
        if(j==165)check(delta<.0001f,"shoulder did not relax in open space");
    }
    check(correction>.02f,"missing contact response");
}

void approach(Probe& probe){
    World w;
    w.barrier({8,lane+1.f,7},{6,2,.24f});
    float d=0;
    while(d<.8f&&!w.canStand({8,7+d},lane))d+=.002f;
    check(d<.5f,"unreachable corner");
    for(float angle=-90;angle<=90;angle+=10){
        vec2 dir(glm::sin(glm::radians(angle)),-glm::cos(glm::radians(angle)));
        for(float speed:{2.23f,4.12f}){
            vec3 start{8,lane,7+d};
            for(int i=-22;i<=16;i++){
                vec3 p=start+line(dir)*(speed*std::min(0,i)/45.f);
                if(i==-22)probe.start(w,p,angle);
                probe.measure(p,angle,[&](vec3 v){return v.z-7.12f;});
            }
        }
    }
    probe.report("head-on");
    for(float side:{-1.f,1.f}){
        vec3 p{8,lane,7+d};
        probe.start(w,p,0);
        for(int i=0;i<=180;i++)
            probe.measure(p,side*(360.f*i/180),[&](vec3 v){return v.z-7.12f;});
    }
    probe.report("turning");
    w.barrier({6,lane+1.f,8.4f},{.24f,2,3});
    for(float angle=-150;angle<=210;angle+=20){
        vec3 p{6+d,lane,7+d};
        probe.start(w,p,angle);
        for(int i=0;i<25;i++)
            probe.measure(p,angle+i*8,[&](vec3 v){return std::min(v.z-7.12f,v.x-6.12f);});
    }
    probe.report("corner");
}

// Sweep the same eye-level offset as traveler.vert while the torso turns
// next to the northern stair rail. This extra offset is absent from the
// world-space palette and can otherwise put the fingers beyond the rail.
void eyeContact(World& w,Probe& probe){
    auto& actor=probe.actor;
    const auto skin=actor.skinVertices();
    vec3 p{-6.041f,w.floorAt({-6.041f,-44.35f},lane),-44.35f};
    probe.start(w,p,0);
    bool limited=false;
    float glove=1,arm=1;
    constexpr float face=-6.338f+.047f;
    for(int yaw=0;yaw<=135;yaw+=3){
        actor.update(p,float(yaw),1.f/45,true);
        vec2 k=actor.firstPersonLean(),fit=actor.firstPersonFit();
        check(k.x>=0&&k.y>=0&&k.x<=1&&k.y<=1,"invalid eye displacement");
        check(fit.x>.1f&&fit.x*travelerScale<.28f&&fit.y>=0&&fit.y<=.65f,"invalid near-view clearance");
        limited|=std::abs(k.x-k.y)>.25f;
        const auto& vertices=actor.mesh().v;
        float angle=glm::radians(float(yaw));
        vec2 back(-std::sin(angle),std::cos(angle));
        for(size_t i=0;i<skin.size();i++){
            const auto& v=vertices[i];
            auto sleeve=[](float j){return j>=9&&j<=14;};
            if(!sleeve(skin[i].weights.x)&&!sleeve(skin[i].weights.y))continue;
            check(v.hook.y<=0&&v.hook.y>=-1&&v.hook.x>=0&&v.hook.z>=0&&v.hook.x+v.hook.z<=1,
                  "invalid sleeve weights");
            float h=(v.p.y-p.y)/travelerScale;
            float lean=.31f*glm::smoothstep(.19f,1.37f,h)+.073f*glm::smoothstep(.13f,.65f,h);
            lean*=1-(1-k.x)*v.hook.x-(1-k.y)*v.hook.z;
            vec2 ray=flat(v.p-p)+back*(lean-v.hook.y*fit.y)*travelerScale;
            // Probe the wrist adjustment before applying the depth correction.
            if(skin[i].weights.y>=13&&skin[i].weights.y<=14&&skin[i].position.y<=.851f)
                glove=std::min(glove,p.x+ray.x-face);
            float pad=std::min(.44f*fit.x,1-fit.x);
            float depth=std::min(1.f,fit.x/(std::max(.001f,glm::length(ray)/travelerScale)+pad));
            float scale=glm::mix(1.f,depth,glm::smoothstep(.32f,.63f,h));
            check(scale>0&&scale<=1,"invalid near-view depth");
            arm=std::min(arm,p.x+ray.x*scale-face);
        }
    }
    check(limited&&glove>0&&glove<.5f,"first-person glove crossed stair rail");
    check(arm>0&&arm<.5f,"first-person sleeve crossed stair rail");
    std::cout<<"eye turns frames=46 glove="<<glove<<" arm="<<arm<<"\n";
    actor.setWorld(nullptr);
    actor.reset(p,0);
    check(actor.firstPersonLean()==vec2(1)&&actor.firstPersonFit().x==1,
          "view offset lingered after reset");
}
void walls(Probe& probe){
    for(int kind=0;kind<3;kind++)for(float yaw:{0.f,1.376f}){
        World w;
        Frame mount(w,{8,lane,7},yaw);
        if(kind==0)w.wall({0,1,0},6,.24f);
        if(kind==1)w.barrier({0,1,0},{6,2,.24f});
        if(kind==2)w.door(vec3(0),1.82f,2.32f,vec3(1),"door");
        for(float side:{-1.f,1.f}){
            float radius=0.f;
            while(radius<.8f&&!w.canStand(flat(w.pos({0,0,radius})),lane))radius+=.003f;
            check(radius<.5f,"unreachable wall");
            float heading=facing(flat(w.pos(dx(side))-w.pos(vec3(0))));
            for(int i=0;i<=60;i++){
                vec3 p=w.pos({side*(i/30.f-1)*1.83f,0,radius});
                if(!i)probe.start(w,p,heading);
                probe.measure(p,heading,[&](vec3 v){
                    vec3 local=glm::transpose(glm::mat3(w.frame))*(v-w.pos(vec3(0)));
                    if(kind==2&&std::abs(local.x)>.91f)return 1.f;
                    return local.z-(kind<2?.12f:std::abs(local.x)<.064f?.076f:.0415f);
                });
            }
        }
    }
    probe.report("walls and doors");
}
}
int main(){
    try{
        World w;w.build();
        Probe probe;
        for(int steps:{6,13,14}){
            stairPasses(w,probe,steps);
            probe.report(steps==6?"lower":steps==13?"upper":"stage");
        }
        for(int steps:{4,9,10,16})stairPasses(w,probe,steps);
        probe.report("towers and shop switchbacks");
        bridgesAndBalconies(w,probe);
        galleries(w,probe);
        walls(probe);
        approach(probe);
        turns(w,probe);
        doorTracks(w,probe);
        armFreedom();
        eyeContact(w,probe);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
