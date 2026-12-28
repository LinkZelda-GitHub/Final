#include "traversal.hpp"
#include "peak.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
#include "traversal_space.inl"

void switchTo(Traverse& t,Traverse::Phase mode){
    t.phase=mode;
    t.age=0;
    if(mode!=Traverse::Mantle)t.timer=0;
    t.progress=0;
    t.autoUp=false;
}
void autoFollow(Camera& c){
    if(!c.traverse.manualView&&!c.thirdPerson)c.traverse.autoView=true;
}
void position(Camera& c,vec3 foot){c.eye=foot+up(eyeHeight);}
void leaveWater(Traverse& t){
    t.spring=false;
    t.immersion=t.swimBlend=t.stroke=t.waterDepth=t.waterLevel=0;
    t.burst=0;
}
// Rock and gravel remain the support in the shallow mountain pools.
// Missing the pool entirely means stepping on dry rock or falling past
// the lip. A waterfall is never a horizontal landing surface.
void springContact(Camera& c,const World& w,float travel,float impact=0.f){
    auto& t=c.traverse;
    vec3 foot=c.feet();
    float level=w.springAt(flat(foot));
    float depth=level-foot.y;
    if(depth<.003f||depth>=swimStop){
        if(t.spring)leaveWater(t);
        return;
    }
    if(!t.spring)t.cycle=0.f;
    t.spring=true;
    t.waterLevel=level;
    t.waterDepth=t.immersion=depth;
    t.cycle+=travel/1.36f;
    t.cycle-=std::floor(t.cycle);
    if(impact>1.4f){
        t.splash=at(flat(foot),level);
        t.spray=1.f;
    }
}
void touchDown(Camera& c,const World& w,vec3 foot,Support support){
    auto& t=c.traverse;
    float speed=std::max(0.f,-t.velocity.y);
    switchTo(t,Traverse::Walk);
    t.perched=!ordinaryFoot(w,flat(foot),support.y);
    t.surface=-1;
    t.autoView=t.manualView=false;
    t.impact=glm::smoothstep(2.f,12.f,speed);
    t.cooldown=.1f;
    t.rest=.32f;
    t.reroute=0;
    t.wing=t.bank=t.altitude=t.turnRate=0;
    t.velocity={};
    position(c,foot);
    leaveWater(t);
    springContact(c,w,0.f,speed);
}
void startFall(Camera& c,vec3 velocity){
    auto& t=c.traverse;
    // Closing and reopening over the same flight keeps the piloted
    // distance. A new takeoff (including a wall kick) starts at zero.
    if(!t.flying())t.glideMeters=0;
    leaveWater(t);
    switchTo(t,Traverse::Air);
    t.velocity=velocity;
    t.perched=false;
    t.surface=-1;
    t.cooldown=.11f;
    t.delay=.21f;
    t.turnRate=0;
    t.impact=t.launch=0;
    t.takeoff={};
}
void releaseWall(Camera& c,bool kick,vec2 axis){
    auto& t=c.traverse;
    vec2 outward=flat(t.normal);
    vec2 side=rightOf(-outward);
    vec2 v=outward*(kick?3.35f:.91f)+side*axis.x*(kick?2.75f:1.1f);
    if(kick){
        t.stamina=std::max(0.f,t.stamina-.064f);
        c.bodyYaw=heading(v);
    }
    startFall(c,at(v,kick?4.58f:-.28f));
    t.takeoff=outward;
    t.launch=kick?.23f:.085f;
    if(!kick)t.delay=.14f;
}
void takeOff(Camera& c,vec2 axis,bool sprint){
    auto& t=c.traverse;
    vec2 intent=inputDir(c,axis);
    vec2 v=flat(t.velocity);
    if(glm::length(intent)>.05f){
        float speed=glm::clamp(glm::length(v),sprint?4.8f:3.1f,5.8f);
        v=intent*speed;
    }else if(glm::length(v)<.08f)v={};
    if(glm::length(v)>.05f)c.bodyYaw=heading(v);
    startFall(c,at(v,sprint?5.86f:5.42f));
    t.cooldown=.038f;
    t.delay=0;
}
#include "wading.inl"

void attach(Camera& c,const Grip& g){
    auto& t=c.traverse;
    bool ashore=t.inWater()&&!t.spring&&g.face.top<=t.waterLevel+1.16f;
    leaveWater(t);
    switchTo(t,Traverse::Climb);
    // A single grip is enough on a low quay. Back/down cancels the
    // pull-up, and the normal climbing controls resume on tall walls.
    t.autoUp=ashore;
    t.glideMeters=0;
    t.start=c.feet();
    t.grip=at(g.edge,surfaceTop(g.face,g.edge));
    t.ledge=t.grip.y;
    t.normal=at(g.n);
    t.reach=t.ledge-t.start.y;
    t.surface=g.face.id;
    t.reroute=0;
    t.cycle=t.wing=t.bank=t.impact=t.turnRate=0;
    t.perched=false;
    t.velocity={};
    c.bodyYaw=heading(-g.n);
    autoFollow(c);
}
// Climbing a continuous wall can cross a plinth, fascia and upper
// storey. Only join faces which actually meet along the current reach.
bool joinAbove(Traverse& t,const World& w,vec2 edge,const Face& current){
    float best=.265f;
    Grip next;
    vec2 n=flat(t.normal),p=edge+n*gripRadius;
    eachFace(w,p,[&](const Face& f){
        if(f.movable||f.id==current.id||f.low>current.top+.25f||f.top<=current.top+.195f)return false;
        Contact h=nearest(f.area,p);
        if(glm::dot(h.normal,n)<.84f||h.distance<.035f)return false;
        float gap=std::abs(h.distance-gripRadius);
        if(gap<best){
            best=gap;
            next={f,p-h.distance*h.normal,h.normal,h.depth,gap};
        }
        return false;
    });
    if(next.face.id<0)return false;
    t.surface=next.face.id;
    t.normal=at(next.n);
    t.grip=at(next.edge,next.face.top);
    return true;
}

// Catch the outer edge of a projecting roof from the wall underneath.
// Sample the actual tile facets. Separate floors overhead remain untouched.
bool eave(const World& w,vec2 edge,vec2 n,float low,float high,vec3& lip){
    if(w.tiles.empty())return false;
    float y=roofOver(w,edge+n*.055f,low,high);
    if(y==high)return false;
    float depth=0;
    for(int i=1;i<=26;i++){
        float d=.055f*i;
        float h=roofOver(w,edge+n*d,y-.19f,y+.19f);
        if(h>=y+.19f)break;
        depth=d;y=h;
    }
    // The probe may have reached its travel limit while still beneath
    // the roof. A hip under the middle of the span has no edge to grab.
    if(depth<.05f||roofOver(w,edge+n*(depth+.125f),y-.29f,y+.33f)<y+.33f)return false;
    lip=at(edge+depth*n,y);
    return true;
}
bool balcony(const World& w,vec2 edge,vec2 n,float foot,float top,vec3& lip,float& depth,float& shelf){
    vec2 probe=edge+n*gripRadius;
    float high=std::min(foot+2.58f,top+.55f);
    shelf=high;
    for(auto& d:w.nearDecks(probe)){
        if(d.height<foot+.20f||d.height>=shelf)continue;
        if(d.area.contains(probe,.09f))shelf=d.height;
    }
    if(shelf==high)return false;
    float reach=gripRadius,enter,leave;
    for(int pass=0;pass<4;++pass){
        float last=reach;
        for(auto& d:w.nearDecks(edge+last*n)){
            if(std::abs(d.height-shelf)>.035f)continue;
            if(interval(d.area,edge,n,.022f,enter,leave)&&enter<=reach+.06f)reach=std::max(reach,leave);
        }
        if(reach==last)break;
    }
    // A wide slab is an interior ceiling. There is no handhold over it
    // without first traversing to an open edge.
    if(reach>1.73f)return false;
    lip=at(edge+(reach-.022f)*n,shelf);
    depth=.315f;
    float best=reach-.40f;
    eachFace(w,flat(lip),[&](const Face& b){
        if(b.movable||b.low>shelf+.22f||b.top<shelf+.31f||b.top>shelf+1.42f)return false;
        if(!interval(b.area,edge,n,.144f,enter,leave)||leave>reach+.62f||leave<best-.055f)return false;
        if(leave<best+.055f&&b.top<lip.y-.018f)return false;
        vec2 hand=edge+leave*n;
        auto hit=nearest(b.area,hand);
        if(glm::dot(hit.normal,n)<.18f)return false;
        lip=at(hand-hit.normal*hit.distance,b.top);
        depth=std::min(.29f,hit.depth);
        best=leave;
        return false;
    });
    return true;
}
vec3 mantlePoint(vec3 from,vec3 to,float u){
    float lift=glm::smoothstep(0.f,.706f,u),over=glm::smoothstep(.34f,.993f,u);
    vec2 xz=sceneClamp(glm::mix(flat(from),flat(to),over));
    return at(xz,glm::mix(from.y,to.y,lift)+.128f*sinf(PI*u));
}
bool freeArc(const World& w,vec3 from,vec3 to,vec3 lip,int surface){
    // The destination can be clear beyond a projecting lintel while
    // the rising torso passes straight through it. Use the actual arc
    // and keep the lower leg free to fold over the cap being mounted.
    float sill=std::max(to.y,lip.y);
    for(int i=1;i<16;i++){
        auto foot=mantlePoint(from,to,i/16.f);
        vec2 p=flat(foot);
        float low=std::max(sill+.074f,foot.y+.085f);
        float high=foot.y+1.52f;
        if(high<=low)continue;
        if(w.stairBlock(p,low,high-low,.085f))return false;
        if(roofOver(w,p,low,high)<high)return false;
        for(auto& d:w.nearDecks(p))
            if(d.height>low&&d.height-.14f<high&&d.area.contains(p,.065f))return false;
        if(eachFace(w,p,[&](const Face& b){
            return b.id!=surface&&b.low<high&&surfaceTop(b,p)>low&&
                   nearest(b.area,p).distance<.115f;
        }))return false;
    }
    return true;
}
bool mantle(Camera& c,const World& w,vec3 lip,float depth){
    auto& t=c.traverse;
    if(lip.y-c.feet().y>1.38f)return false;
    vec2 n=flat(t.normal);
    float inset=std::min(.39f,depth);
    // On a wall or rail, stop on its centreline. On a broad ledge place
    // the feet beyond the chamfer so there is room for the next stride.
    // A stair rail is stepped into short bays. A small adjustment along
    // the cap can give the other boot room beside the next riser.
    for(float offset:{0.f,-.108f,.108f})for(float f:{1.f,.64f,.33f,.08f}){
        vec2 point=flat(lip)-n*(inset*f)+rightOf(n)*offset;
        auto ground=below(w,point,lip.y+.28f);
        if(std::abs(ground.y-lip.y)>.265f)continue;
        vec3 target=at(point,ground.y);
        if(!roomToStand(w,target,t.surface)||ground.y-c.feet().y>1.385f)continue;
        if(!freeArc(w,c.feet(),target,lip,t.surface))continue;
        t.start=c.feet();
        t.end=target;
        t.grip=lip;
        t.ledge=lip.y;t.reach=lip.y-t.start.y;
        t.timer=.39f+.19f*glm::clamp(t.reach,0.f,1.38f)+
                .17f*glm::length(flat(t.start-target));
        switchTo(t,Traverse::Mantle);
        t.velocity={};
        return true;
    }
    return false;
}
void overLip(Camera& c,const World& w,float dt){
    auto& t=c.traverse;
    float u=t.progress=glm::clamp(t.age/t.timer,0.f,1.f);
    vec3 p=mantlePoint(t.start,t.end,u);
    t.velocity=(p-c.feet())/dt;
    position(c,p);
    if(u>=1){
        auto support=below(w,flat(p),p.y+.025f);
        if(support.y<p.y-.14f){startFall(c,{});return;}
        p.y=support.y;
        touchDown(c,w,p,support);
    }
}
void transferWeight(Camera&,const World&,vec2 from,vec2 landing,float height,float dt);
void climb(Camera& c,const World& w,TraverseInput in,float dt,TravelEvent& report){
    auto& t=c.traverse;
    auto f=faceById(w,t.surface);
    if(f.id<0||f.movable){releaseWall(c,false,{});return;}
    if(in.cruise)t.autoUp=!t.autoUp;
    if(std::abs(in.axis.y)>.04f)t.autoUp=false;
    if(t.autoUp)in.axis.y=1;
    vec2 drive=in.axis/std::max(1.f,glm::length(in.axis));
    float speed=in.precise?.72f:in.sprint?2.22f:1.52f;
    vec2 motion=drive*speed*dt;
    motion.x*=.77f;
    vec3 before=c.feet();
    vec2 n=flat(t.normal);
    vec2 edge=flat(t.grip);
    const vec3 oldGrip=t.grip,oldNormal=t.normal;
    const int oldSurface=t.surface;
    const float oldLedge=t.ledge;
    float y=before.y;
    float catchTime=.139f+.218f*glm::clamp(glm::length(flat(t.start)-edge)-gripRadius,0.f,.72f);
    float settle=ease(t.age/catchTime);
    motion*=settle;
    if(motion.y>0&&std::abs(motion.x)<.02f*dt){
        // A post can line up a few centimetres to one side of a balcony
        // return. Guide the shoulders past its corner while the higher
        // hand is still free. Deliberate lateral input always wins.
        vec2 center=edge+n*gripRadius;
        float across=0;
        eachFace(w,center,[&](const Face& b){
            if(b.movable||b.low<y+1.36f||b.low>y+2.01f||b.id==f.id)return false;
            auto h=nearest(b.area,center);
            float side=glm::dot(h.normal,rightOf(-n));
            if(std::abs(side)>.74f&&h.distance<.238f&&h.distance>.018f)
                across+=side*(.24f-h.distance);
            return false;
        });
        motion.x=glm::clamp(across*8.f,-.73f,.73f)*dt;
    }
    if(motion.x!=0){
        // Project a sidestep onto the rounded corner of this prism. The
        // new normal follows the turn. Adjacent flush bays can take over.
        vec2 target=edge+rightOf(-n)*motion.x;
        vec2 proposed=target+gripRadius*n;
        auto contact=nearest(f.area,proposed);
        float error=std::abs(contact.distance-gripRadius);
        Face next=f;
        eachFace(w,proposed,[&](const Face& b){
            if(b.movable||b.low>y+1.1f||b.top<y+.24f||b.id==f.id)return false;
            Contact test=nearest(b.area,proposed);
            float delta=std::abs(test.distance-gripRadius);
            if(delta<error&&glm::dot(test.normal,n)>.76f){
                contact=test;next=b;error=delta;
            }
            return false;
        });
        vec2 anchor=proposed-contact.normal*contact.distance;
        vec3 point=at(anchor+contact.normal*gripRadius,y);
        if(error<.089f&&!collides(w,point,1.41f,bodyRadius,next.id)){
            edge=anchor;n=contact.normal;f=next;
            t.surface=f.id;t.normal=at(n);t.reroute=0;
        }
    }
    float top=surfaceTop(f,edge);
    vec3 lip=at(edge,top);
    bool roof=false;
    float capDepth=.38f;
    float shelf=top;
    if(top-y<2.62f){
        // Sliding doors are never attachment points. A lintel or fixed
        // second-storey wall may extend a first-floor grip, however.
        roof=balcony(w,edge,n,y,top,lip,capDepth,shelf);
        if(!roof){
            roof=eave(w,edge,n,y+.39f,top+1.32f,lip);
            // Gable ends meet the sloped tiles flush, with no projecting
            // eave. Look just inside a full-height upper wall so a ridge
            // can continue it, without climbing through an interior ceiling.
            if(!roof&&f.low>lane+1.4f&&top-f.low>2.3f){
                float ridge=roofOver(w,edge-n*.066f,top-.065f,top+2.12f);
                if(ridge<top+2.12f&&overhead(w,edge+n*gripRadius,y+.14f,ridge)>=ridge-.15f){
                    lip=at(edge,ridge);
                    roof=true;
                }
            }
            shelf=lip.y;
        }
        if(!roof&&top-y<1.78f&&joinAbove(t,w,edge,f)){
            f=faceById(w,t.surface);
            edge=flat(t.grip);n=flat(t.normal);
            top=surfaceTop(f,edge);
            lip=at(edge,top);
        }
    }
    t.grip=at(edge,top);t.ledge=lip.y;
    float h=y+motion.y;
    vec2 stand=edge+gripRadius*n;
    if(y<f.low+.18f){
        // A quay may project beyond the post above it. Make space for
        // both shins on the way down, before they contact the plinth.
        eachFace(w,stand,[&](const Face& low){
            if(low.movable||low.low>=f.low||low.top<f.low-.25f||low.top>f.low+.25f)return false;
            auto contact=nearest(low.area,stand);
            if(contact.distance<.15f&&contact.distance>-.055f&&glm::dot(contact.normal,n)>.85f)
                stand+=contact.normal*(.15f-contact.distance);
            return false;
        });
    }
    if(roof){
        // Bring the forehead clear of a return before the hands
        // reach the underside of its projecting stone fascia.
        float lean=1.f-(lip.y>shelf+.1f?glm::smoothstep(1.72f,2.58f,shelf-y):
                                           glm::smoothstep(1.94f,2.61f,shelf-y));
        stand+=lean*(flat(lip)-edge);
    }
    // The contact can change at a corner, a second roof or the end of a
    // balcony. The next hold is a destination, never an instant body
    // position. Complete the reach before pulling over the lip.
    vec2 reach=glm::mix(flat(t.start),stand,settle);
    vec2 pull=reach-flat(before);
    // Adjacent lengths of fascia can differ by just a few centimetres.
    // While traversing sideways, track the new grip along the wall, but
    // ease the body in and out. Do not amplify every seam into a lurch.
    if(settle>.995f&&std::abs(drive.x)>.04f){
        float across=glm::dot(pull,n);
        pull-=n*(across*std::exp(-dt*14.f));
        reach=flat(before)+pull;
    }
    float span=glm::length(pull);
    float limit=dt*(in.sprint?4.12f:3.6f);
    bool shifting=span>limit||glm::distance(reach,stand)>limit+.015f;
    if(span>limit)reach=flat(before)+(limit/span)*pull;
    if(motion.y<0){
        float level=waterSurface(reach);
        if(level>noFloor&&h<level-.057f&&waterClear(w,c.boat,reach,.134f)){
            splashDown(c,at(reach,h),level,report);
            return;
        }
        auto support=below(w,reach,y+.06f);
        if(support.y>=h-.012f){
            // A neighbouring gable can project above the boot at the end
            // of a downward reach. Don't stand up through it. If the old
            // foothold is still under the soles, set down there instead.
            auto clear=[&](vec2 p,float ground){
                float head=ground+walkHeight-.035f;
                return slab(w,p,ground,head)>=head;
            };
            if(clear(reach,support.y)){
                touchDown(c,w,at(reach,support.y),support);
                return;
            }
            vec2 p=flat(before);
            auto old=below(w,p,y+.06f);
            if(old.y>=h-.012f&&clear(p,old.y)){
                touchDown(c,w,at(p,old.y),old);
                return;
            }
        }
        // A descending boot can overlap a narrow rim before the body
        // centre reaches it. Plant the sole, then bring the hips over
        // that same rim, just as for a vertical landing.
        if(!shifting&&support.y<h-.012f){
            vec2 landing=reach;
            if(narrowLanding(w,landing,y,h,support,true)&&support.y<=y+.06f&&
               support.y>=waterSurface(landing)){
                transferWeight(c,w,flat(before),landing,support.y,dt);
                return;
            }
        }
        if(h+1.06f<f.low){releaseWall(c,false,{});return;}
    }
    // Do not hang through an enclosed ceiling or over an interior beam.
    float ceiling=overhead(w,reach,y+.14f,y+2.f);
    if(inRiver(reach)){
        float cap=underpass({reach.x+std::copysign(bodyRadius,reach.x),reach.y});
        if(cap>y+.07f&&h>y)h=std::min(h,std::max(y,cap-walkHeight));
    }
    if(h>y&&ceiling<h+1.63f&&!roof){
        h=y;
    }
    h=std::min(h,std::max(y,lip.y-1.18f));
    auto foot=at(reach,h);
    if(motion.y>0&&collides(w,foot,1.48f,.128f,f.id,.08f)){
        // On a leaning trunk the hands can be several sections ahead of
        // the feet. Straighten the legs at the existing foothold until
        // the knees clear, then ease in towards the upper handhold.
        vec3 braced=at(flat(before),h);
        if(glm::distance(stand,flat(before))<.42f&&
           !collides(w,braced,eyeHeight+.023f,.094f,f.id,.084f)){
            foot=braced;
            reach=flat(foot);
            shifting=glm::distance(flat(lip),flat(before))>.625f||std::abs(drive.x)>.1f;
        }else foot.y=y;
    }
    if(motion.y>0&&foot.y<=y&&settle>.99f&&lip.y-y>1.265f){
        if(t.reroute<=0){report=TravelEvent::NoRoom;t.reroute=2.75f;}
        t.autoUp=false;
    }else if(foot.y!=y)t.reroute=0;
    if(!sceneInside(flat(foot))){releaseWall(c,false,{});return;}
    // A pull towards a trunk or parapet can cross a steep patch of
    // ground. Step up as the grip settles, rather than embedding the feet.
    auto base=[&](vec2 q){
        float ground=inRiver(q)?waterBed(q):w.terrainAt(q);
        // A hand can reach the next ridge while the boots are still
        // ascending its pitched tiles. Keep the actual tile underfoot
        // throughout the reach without pulling up to an overhead roof.
        for(const auto& tile:w.nearTiles(q)){
            float tileY=tile.at(q);
            if(tileY<=y+.105f)ground=std::max(ground,tileY);
        }
        return ground;
    };
    float support=base(reach);
    if(support>y+limit){
        vec2 a=flat(before),b=reach;
        for(int i=0;i<6;i++){
            vec2 m=.5f*(a+b);
            if(base(m)>y+limit)b=m;else a=m;
        }
        foot=at(a,y+limit);
        shifting=true;
    }else foot.y=std::max(foot.y,support);

    // A side step can change the handhold while the character is still
    // below a neighbouring gallery. Include the whole crouched torso in
    // the sweep. If the handhold fails, keep the previous anchor as well
    // as the foot position, so releasing the grip remains safe.
    auto obstructed=[&](vec3 p,int except){
        constexpr float height=eyeHeight+.081f;
        float head=p.y+height;
        return slab(w,flat(p),p.y,head)<head||collides(w,p,eyeHeight+.023f,.127f,except,.084f);
    };
    // During a catch the shoulders may already brush an angled trunk.
    // That is not permission to pull the hips through its lower segment
    // as the hands reach for the next hold.
    auto core=[&](vec3 p,int except){
        return collides(w,p,eyeHeight+.023f,.065f,except,.084f);
    };
    if(obstructed(foot,f.id)&&(!obstructed(before,oldSurface)||
                               (core(foot,f.id)&&!core(before,oldSurface)))){
        auto levelFoot=at(flat(foot),y);
        if(h>y&&support<=y&&!obstructed(levelFoot,f.id)){
            foot=levelFoot;
        }else{
            t.surface=oldSurface;t.grip=oldGrip;t.normal=oldNormal;t.ledge=oldLedge;
            t.velocity={};
            if(t.reroute<=0&&glm::length(drive)>.02f){
                t.reroute=2.15f;
                report=TravelEvent::NoRoom;
            }
            t.autoUp=false;
            return;
        }
    }
    position(c,foot);
    c.bodyYaw=heading(-n);
    t.reach=lip.y-foot.y;
    vec3 step=foot-before;
    t.velocity=step/dt;
    float distance=std::sqrt(sq(step.y)+sq(glm::dot(flat(step),rightOf(-n))));
    t.cycle+=distance/.776f;
    t.stamina=std::max(0.f,t.stamina-dt*.004f-distance*(in.sprint?.085f:.068f));
    if(!shifting&&t.reach<=1.265f&&settle>.995f&&drive.y>=0&&
       (drive.y>.02f||t.reach<1.22f||top-t.start.y<=1.31f)){
        float depth=roof?capDepth:nearest(f.area,edge+n*gripRadius).depth;
        if(!mantle(c,w,lip,depth)&&t.reroute<=0){
            t.reroute=1.9f;report=TravelEvent::NoRoom;t.autoUp=false;
        }
    }
}

bool hasWingRoom(const World& w,vec3 feet,float yaw,float bank){
    // Sweep the spars across the shoulders. The middle of the wing is
    // higher than the curled tips and rolls with the harness in a turn.
    vec2 right=rightOf(facing(yaw));
    for(float x:{0.f,.86f,-.86f,1.68f,-1.68f}){
        vec2 p=flat(feet)+x*right;
        float y=feet.y+2.33f-.09f*sq(x)-.29f*bank*x;
        if(collides(w,at(p,y-.43f),.71f,.45f)||
           slab(w,p,y-.51f,y+.29f)<y+.29f)return false;
    }
    return true;
}
bool canOpen(const World& w,const Camera& c){
    vec3 feet=c.feet();
    float yaw=glm::length(flat(c.traverse.velocity))<.52f?c.yaw:c.bodyYaw;
    return overhead(w,flat(feet),feet.y,feet.y+2.74f)>feet.y+2.57f&&
           !collides(w,feet,2.55f,.245f)&&hasWingRoom(w,feet,yaw,0.f);
}
void openWing(Camera& c){
    auto& t=c.traverse;
    switchTo(t,Traverse::Glide);
    autoFollow(c);
    if(glm::length(flat(t.velocity))<.52f){
        // Lean into a standing launch. The leading edge needs enough
        // airspeed to clear the summit marker even without a run-up.
        c.bodyYaw=c.yaw;
        t.velocity=at(facing(c.bodyYaw)*2.61f,t.velocity.y);
    }
    t.turnRate=t.bank=0;
    t.cooldown=.14f;
}
void steerWing(Camera& c,const Weather& air,TraverseInput in,float dt){
    auto& t=c.traverse;
    float push=std::max(0.f,in.axis.y),pull=std::max(0.f,-in.axis.y);
    float yawRate=in.axis.x*(in.precise?50.f:91.f);
    if(in.steerToView&&std::abs(in.axis.x)<.05f)
        yawRate=glm::clamp(4.6f*limitAngle(c.yaw-c.bodyYaw),-120.f,120.f);
    t.turnRate=glm::mix(t.turnRate,yawRate,1.f-expf(-dt*6.8f));
    float turn=t.turnRate*dt;
    c.bodyYaw+=turn;
    if(!in.steerToView)c.yaw+=turn;
    t.bank=glm::mix(t.bank,glm::clamp(t.turnRate/91.f,-1.f,1.f),1.f-expf(-dt*6.2f));
    // Lift builds while the canopy fills. Pitching down trades altitude
    // for speed. Tight turns, rain and a headwind affect the glide path.
    t.wing=std::min(1.f,t.wing+dt*3.85f);
    float lift=ease(t.wing);
    float speed=5.04f+4.07f*push-2.61f*pull+(in.sprint?1.24f:0.f);
    float sink=4.05f+2.71f*push-1.68f*pull+.42f*std::abs(t.bank)+.23f*air.rain;
    vec2 wind=air.direction()*air.speed()*.41f;
    vec2 airspeed=facing(c.bodyYaw)*speed;
    vec2 v=glm::mix(flat(t.velocity),airspeed+wind,1.f-expf(-dt*(2.55f+lift*1.86f)));
    // The enclosing ridges create a headwind. Taper only the outward
    // component near the bounds so the pilot can still fly along them,
    // turn back or descend. Never rotate the player's camera for a gust.
    auto shelter=[](float x,float velocity,float lo,float hi){
        float gap=velocity<0?x-lo:hi-x;
        return velocity*(1.f-glm::smoothstep(1.1f,9.5f,gap));
    };
    v.x-=shelter(c.eye.x,v.x,sceneMin.x,sceneMax.x)*(1.f-expf(-dt*13.f));
    v.y-=shelter(c.eye.z,v.y,sceneMin.y,sceneMax.y)*(1.f-expf(-dt*13.f));
    float vy=t.velocity.y-(1-lift)*13.6f*dt;
    vy=glm::mix(vy,-sink,1.f-expf(-dt*lift*(vy<-5.f?12.f:6.6f)));
    t.velocity=at(v,vy);
    t.stamina=std::max(0.f,t.stamina-dt*(.036f+.012f*push+.009f*std::abs(t.bank)));
}
// A foot can catch the rim of a narrow slot before the hips pass
// over it. Keep the knee bent and transfer the weight over several
// substeps. At no point should the centre jump to the far side.
void finishCatch(Camera& c,const World& w,float dt){
    auto& t=c.traverse;
    t.progress=std::min(1.f,t.progress+dt/t.timer);
    t.wing=std::max(0.f,t.wing-dt*5.35f);
    vec3 q=glm::mix(t.start,t.end,ease(t.progress));
    position(c,at(sceneClamp(flat(q)),t.end.y));
    if(t.progress>=1)touchDown(c,w,t.end,{t.end.y,true});
}
void transferWeight(Camera& c,const World& w,vec2 from,vec2 landing,float height,float dt){
    auto& t=c.traverse;
    if(t.phase!=Traverse::Air)startFall(c,t.velocity);
    t.start=at(from,height);
    t.end=at(landing,height);
    t.timer=std::max(.042f,glm::distance(from,landing)*.355f);
    t.progress=t.altitude=0;
    t.cooldown=t.delay=t.timer+.012f;
    t.velocity=up(t.velocity.y);
    finishCatch(c,w,dt);
}
void flyStep(Camera& c,const World& w,const Weather& air,TraverseInput in,float dt,TravelEvent& report){
    auto& t=c.traverse;
    if(t.phase==Traverse::Air&&t.timer>0){
        finishCatch(c,w,dt);
        return;
    }
    vec3 old=c.feet(),last=t.velocity;
    if(t.phase==Traverse::Glide)steerWing(c,air,in,dt);
    else{
        t.wing=std::max(0.f,t.wing-dt*5.35f);
        t.bank*=expf(-dt*7.f);
        vec2 steer=inputDir(c,in.axis);
        // Holding uphill through a wall jump must not brake the kick
        // before the boots have left the masonry. Retain sideways input.
        if(t.launch>0){
            t.launch=std::max(0.f,t.launch-dt);
            steer-=t.takeoff*std::min(0.f,glm::dot(steer,t.takeoff));
        }
        if(glm::length(steer)>.04f){
            vec2 v=flat(t.velocity);
            vec2 change=(in.sprint?4.86f:3.63f)*steer-v;
            float length=glm::length(change);
            if(length>.0001f)v+=change*std::min(1.f,dt*10.4f/length);
            t.velocity=at(v,t.velocity.y);
            if(glm::length(v)>.34f)
                c.bodyYaw+=glm::clamp(limitAngle(heading(v)-c.bodyYaw),-dt*310.f,dt*310.f);
        }else{
            t.velocity.x*=expf(-dt*.33f);
            t.velocity.z*=expf(-dt*.33f);
        }
        t.velocity.y=std::max(-22.f,t.velocity.y-dt*13.6f);
    }
    vec3 tentative=old+.5f*dt*(last+t.velocity);
    vec3 foot=at(sceneClamp(flat(tentative)),old.y);
    // An invisible boundary clips just the outward velocity. Keep
    // falling and preserve motion along it, even at an outside corner.
    if(foot.x!=tentative.x)t.velocity.x=0;
    if(foot.z!=tentative.z)t.velocity.z=0;
    // Resolve a wall horizontally at the greater of the two heights
    // while rising, so a shoe can clear the final centimetres of a rail.
    foot.y=std::max(tentative.y,old.y);
    // A crouched climber can push away beneath a beam. Resolve an
    // existing overhead contact vertically first. Treating the beam as
    // a new side wall would eject the body sideways in a single frame.
    float capBefore=overhead(w,flat(old),old.y,old.y+walkHeight+.16f);
    if(tentative.y>old.y&&capBefore>=old.y+1.36f&&capBefore<tentative.y+walkHeight){
        tentative.y=foot.y=std::max(old.y,capBefore-walkHeight);
        t.velocity.y=0;
    }
    float height=std::min(walkHeight-.14f,std::max(1.36f,capBefore-foot.y-.0001f));
    const vec2 intended=flat(foot);
    bool hit=pushBack(w,foot,t.velocity,height,.066f,bodyRadius,intended-flat(old));
    vec2 p=sceneClamp(flat(foot));
    if(hit){
        // On descending past closely spaced branches, use only as much
        // shoulder correction as this substep can absorb. The centre and
        // legs must already be clear, even at the reduced displacement.
        float move=glm::distance(p,intended);
        float rate=dt*3.78f;
        if(move>rate){
            auto limited=intended+(p-intended)*(rate/move);
            auto clear=[&](vec2 q){return !collides(w,at(q,foot.y),height,.051f,-1,.066f);};
            if(clear(limited))p=limited;
            else if(clear(p)){
                // A toe grazing a corner can miss the minimum clearance
                // by a few millimetres. Clear just the core now, then the
                // shoulders over the following ticks, even at high speed.
                for(int i=0;i<7;i++){
                    vec2 q=.5f*(limited+p);
                    if(clear(q))p=q;else limited=q;
                }
            }
        }
    }
    float clearance=old.y+walkHeight-.035f;
    // Never deepen an existing contact with a pitched ceiling. A kick
    // towards free space or a downward movement remains possible.
    if(capBefore>old.y+1.36f)clearance=std::min(clearance,capBefore);
    auto blocked=[&](vec2 q){
        return slab(w,q,old.y,clearance)<clearance||
               (capBefore>=clearance&&overhead(w,q,old.y,clearance)<clearance);
    };
    bool occluded=blocked(p);
    if(hit&&occluded){
        // A rail and an eave can meet at an angle. Keep the sideways
        // correction on the tangent of the eave when retracting the
        // whole step would pin the legs to the upright during the fall.
        vec2 slide=p;
        eachFace(w,p,[&](const Face& b){
            if(b.low>old.y+.18f&&b.low<clearance){
                Contact h=nearest(b.area,slide);
                if(h.distance<bodyRadius)slide+=h.normal*(bodyRadius+.0002f-h.distance);
            }
            return false;
        });
        if(glm::distance(slide,flat(old))<=glm::distance(p,flat(old))+.01f&&sceneInside(slide)&&
           !blocked(slide)&&!collides(w,at(slide,foot.y),height,.022f,-1,.066f)){
            p=slide;
            occluded=false;
        }
    }
    if(occluded){
        // A sloping roof, balcony edge or open gallery floor entered
        // from the side must not pass through the torso. Retract to the
        // last clear point on this short arc, preserving fall speed.
        vec2 a=flat(old),b=p;
        if(!blocked(a)){
            for(int i=0;i<5;++i){
                vec2 m=.5f*(a+b);
                if(blocked(m))b=m;
                else a=m;
            }
            p=a;
            t.velocity=up(t.velocity.y);
            hit=true;
        }
    }
    if(t.phase==Traverse::Glide)t.glideMeters+=glm::distance(flat(old),p);
    float cap=overhead(w,p,old.y,old.y+walkHeight+1.3f);
    if(t.phase==Traverse::Glide&&((hit&&t.age>.09f)||cap<foot.y+2.39f||
       !hasWingRoom(w,at(p,foot.y),c.bodyYaw,t.bank))){
        startFall(c,t.velocity);
        t.delay=0;
        report=TravelEvent::NoRoom;
    }
    if(tentative.y>old.y&&cap<tentative.y+walkHeight){
        tentative.y=std::max(old.y,cap-walkHeight);
        t.velocity.y=std::min(0.f,t.velocity.y);
    }
    foot=at(p,tentative.y);
    // On a shallow takeoff the whole jump may stay below a gunwale.
    // Sweep the hull on the way up as well as down. Grow clearance
    // from the toes to the shoulder as the feet approach the water.
    if(foot.y<.46f&&inRiver(p)){
        const float rim=canoeTop(c.boat,p,bodyRadius);
        const float atToe=canoeTop(c.boat,p,soleMargin);
        if(rim>foot.y&&(atToe<0||atToe>old.y+.073f)){
            float width=bodyRadius*glm::smoothstep(0.f,.83f*rim,rim-foot.y);
            clearHull(c,w,foot,width,dt);
            p=flat(foot);
        }
    }
    auto floor=below(w,p,old.y+.067f);
    // A ramp can rise faster than a single vertical substep, especially
    // just after jumping from a steep hillside. Dirt is a volume, never
    // a one-sided polygon which the rising part of a jump can tunnel under.
    float earth=w.terrainAt(p);
    if(inRiver(p)&&foot.y<lane){
        // A low jump into a steep submerged shelf can run out of water
        // before the apex. Put the boot back on gravel at contact, or
        // continue onto the first dry step if it is already underfoot.
        float bed=waterBed(p);
        if(foot.y<bed-.001f&&t.velocity.y>0&&inRiver(flat(old))){
            // Preserve takeoff speed vertically. While rising, shorten
            // only the part of this substep that would enter the slope.
            vec2 a=flat(old),d=p-a;
            float lo=0,hi=1;
            for(int i=0;i<8;++i){
                float k=.5f*(lo+hi);
                if(waterBed(a+k*d)<=foot.y)lo=k;else hi=k;
            }
            p=a+lo*d;
            foot=at(p,foot.y);
            t.velocity=at(flat(t.velocity)*lo,t.velocity.y);
            floor=below(w,p,old.y+.067f);
            earth=w.terrainAt(p);
        }else if(foot.y<bed-.001f&&dockFloor(p)<0.f&&waterClear(w,c.boat,p,.018f,bed)){
            splashDown(c,at(p,bed),0.f,report);
            return;
        }
        float ramp=dockFloor(p);
        if(ramp>=0.f&&ramp<=old.y+.067f)earth=std::max(earth,ramp);
    }
    if(earth>floor.y)floor={earth,false};
    float boat=canoeTop(c.boat,p,soleMargin);
    if(boat>floor.y&&boat<=old.y+.073f)floor={boat,true};
    bool descending=t.velocity.y< -1.46f&&glm::length(flat(t.velocity))<.85f;
    if(t.velocity.y<=0&&narrowLanding(w,p,old.y,foot.y,floor,descending)){
        float shift=glm::distance(flat(foot),p);
        if(shift>.046f&&floor.y>=waterSurface(p)){
            transferWeight(c,w,flat(foot),p,floor.y,dt);
            return;
        }
        foot=at(p,floor.y);
    }
    float level=waterSurface(p);
    t.altitude=std::max(0.f,foot.y-std::max(level,floor.y));
    if(level>noFloor&&floor.y<level-.001f&&foot.y<=level&&t.velocity.y<=0){
        splashDown(c,foot,level,report);
        return;
    }
    if((t.velocity.y<=0||foot.y<earth-.001f)&&foot.y<=floor.y+.001f){
        foot.y=floor.y;
        // Falling between a gunwale and its deck can use all the time
        // left in the air before the shoulders are clear. Finish shifting
        // the weight on that same surface, without crossing another rim.
        if(hit&&floor.perch){
            vec3 next=foot,vel{};
            if(pushBack(w,next,vel,walkHeight-.035f,.213f)){
                vec2 q=flat(next);
                auto support=below(w,q,floor.y+.04f);
                float shift=glm::distance(p,q);
                if(shift>.012f&&shift<.21f&&std::abs(support.y-floor.y)<.025f&&
                   roomToStand(w,at(q,support.y))&&
                   !collides(w,at(.5f*(p+q),floor.y),walkHeight-.035f,.032f,-1,.185f)){
                    transferWeight(c,w,p,q,support.y,dt);
                    return;
                }
            }
        }
        touchDown(c,w,foot,floor);
        return;
    }
    position(c,foot);
}
void status(Camera& c,const World& w){
    auto& t=c.traverse;
    t.nearby=!t.climbing()&&t.delay<=0&&!t.exhausted&&t.stamina>=.078f&&
             findGrip(w,c,{}).face.id>=0;
    if(t.climbing()){
        auto s=below(w,flat(c.eye),c.feet().y+.035f);
        t.altitude=std::max(0.f,c.feet().y-std::max(0.f,s.y));
    }
}
} // namespace

bool ordinaryFoot(const World& w,vec2 p,float height){
    return std::abs(w.floorAt(p,height)-height)<.044f&&w.canStand(p,height);
}
float perchHeight(const World& w,vec2 p,float foot,float other){
    auto s=below(w,p,foot+.34f);
    return s.perch&&std::abs(s.y-foot)<.34f?s.y:other;
}
// Returning from a free camera or a tour restores gravity at this XZ.
// The camera can have passed into a solid volume. In that case lift the
// capsule just clear of the local geometry, never to a distant street.
void resumeFromFlight(Camera& c,const World& w){
    vec2 p=sceneClamp(flat(c.eye));
    float y=c.feet().y;
    float level=waterSurface(p);
    float surface=naturalFloor(w,p);
    float hull=canoeTop(c.boat,p,soleMargin);
    if(level>noFloor){
        y=std::max(y,std::max(level-floatDepth,waterBed(p)));
        if(inRiver(p))y=std::max(y,std::max(dockFloor(p),hull));
        if(y<=level+.002f&&hull<level&&dockFloor(p)<level&&waterClear(w,c.boat,p,bodyRadius)){
            TravelEvent event{};
            splashDown(c,at(p,y),level,event);
            return;
        }
        if(inRiver(p)&&underpass({p.x+std::copysign(bodyRadius,p.x),p.y})<y+walkHeight)
            y=std::max(y,surface);
    }else y=std::max(y,surface);
    // Step upward through overlapping intervals (e.g. a post, lintel and
    // roof). Leave room for a full standing pose under a clear ceiling.
    for(int i=0;i<24;i++){
        float high=y;
        if(auto hit=w.stairBlock(p,y,walkHeight,bodyRadius))
            high=std::max(y,hit->level);
        for(const auto& d:w.nearDecks(p))
            if(d.height-.14f<y+walkHeight&&d.area.contains(p,.02f))high=std::max(high,d.height);
        for(const auto& tile:w.nearTiles(p)){
            float h=tile.at(p);
            if(h<y+walkHeight)high=std::max(high,h);
        }
        eachFace(w,p,[&](const Face& b){
            if(b.low<y+walkHeight-.03f&&b.area.contains(p,bodyRadius)){
                float h=surfaceTop(b,p);
                if(h>y+.055f)high=std::max(high,h);
            }
            return false;
        });
        if(high<=y)break;
        y=high;
    }
    auto floor=below(w,p,y+.068f);
    if(hull>floor.y&&hull<=y+.068f)floor={hull,true};
    if(floor.y>noFloor&&std::abs(y-floor.y)<.069f){
        touchDown(c,w,at(p,floor.y),floor);
        c.traverse.cooldown=c.traverse.rest=0;
    }else{
        position(c,at(p,y));
        startFall(c,{});
    }
}
void riverTrip(Camera& c){
    c.boat.leave();
    c.traverse={};
    c.fly=c.tour=c.inspecting=false;
    c.thirdPerson=true;
    c.followDistance=followDefault;
    c.fov=defaultFov;
    c.yaw=c.bodyYaw=90.f;c.pitch=-12.f;
    position(c,{-4.71f,lane,9.8f});
    ++c.relocation;
}

void peakTrip(Camera& c,bool summit){
    c.boat.leave();
    c.traverse={};
    c.fly=c.tour=c.inspecting=false;
    c.thirdPerson=true;
    c.followDistance=followDefault;
    c.fov=defaultFov;
    c.yaw=c.bodyYaw=summit?peak::summitYaw:peak::approachYaw;
    c.pitch=summit?-29.f:9.f;
    position(c,summit?peak::summit:peak::approach);
    ++c.relocation;
}

bool balanceOnRail(const World& w,vec3 feet,vec2& direction){
    // Bias only an intended walk along a narrow beam. Crossing, stepping
    // off and jumping remain unconstrained, as does the player's view.
    vec2 p=flat(feet),adjusted=direction;
    float best=.935f; // ~21 degrees
    eachFace(w,p,[&](const Face& f){
        const auto& a=f.area;
        float width=std::min(a.half.x,a.half.y);
        if(f.movable||width>.154f||std::max(a.half.x,a.half.y)<1.65f*width||
           !a.contains(p,.009f))return false;
        float above=feet.y-surfaceTop(f,p);
        if(std::abs(above)>.047f){
            // The coping over a gable follows a continuous slope above
            // each short brick bay. Centre a stride on the actual cap,
            // even when the boots are at the high end of that slope.
            if(above<0||above>.175f)return false;
            bool coping=false;
            for(auto& tile:w.nearTiles(p))
                if(std::abs(tile.at(p)-feet.y)<.012f){coping=true;break;}
            if(!coping)return false;
        }
        vec2 across=rotate(a,a.half.x<a.half.y?vec2(1,0):vec2(0,1));
        vec2 along=rightOf(across);
        float align=glm::dot(along,direction);
        if(std::abs(align)<=best)return false;
        best=std::abs(align);
        float offset=glm::dot(p-a.center,across);
        // Recover the middle over the next stride, avoiding lateral snaps.
        float steer=glm::clamp(3.85f*offset,-.19f,.19f);
        vec2 target=along*std::copysign(1.f,align)-across*steer;
        adjusted=glm::normalize(glm::mix(direction,target,glm::smoothstep(.935f,.963f,best)));
        return false;
    });
    direction=adjusted;
    return best>.935f;
}
// A sprint covers several ground probes in a low-rate frame. Don't
// accept a vertical step at each probe on a cliff. Use the actual grade
// along the stride, so walking across a slope remains possible.
bool steepDrop(const World& w,vec2 from,float height,vec2 to,float floor){
    if(floor>=height||height-floor<.001f||
       (std::abs(to.x)<=18.f&&std::abs(to.y)<=46.f))return false;
    vec2 delta=to-from;
    float span=glm::length(delta);
    if(span<.0001f||height-floor<1.55f*span)return false;
    vec2 slope{};
    float y=w.terrainAt(to,&slope);
    if(std::abs(floor-y)>.006f||glm::dot(slope,delta)>-1.55f*span||w.onSteps(to,floor))return false;
    // Small seams in the path are normal footfalls. Check for a sustained
    // drop before committing to a ballistic step into open air.
    vec2 ahead=to+delta*(.15f/span);
    float beyond=w.terrainAt(ahead);
    if(beyond<=noFloor||height-beyond<=.226f)return false;
    // A narrow recess next to a stair can have steep earth beneath it
    // but no run-out. Keep the supporting foot there instead of repeatedly
    // entering the air and being pushed back by the same post.
    return !collides(w,at(ahead,std::max(beyond,height-.25f)),walkHeight-.1f,bodyRadius,-1,.21f);
}
void walkPerch(Camera& c,const World& w,vec3 delta){
    auto& t=c.traverse;
    vec2 d=flat(delta);
    float length=glm::length(d);
    if(length<1.e-6f)return;
    int steps=std::max(1,int(std::ceil(length/.053f)));
    vec3 origin=c.feet();
    vec2 step=d/float(steps);
    for(int i=0;i<steps;i++){
        vec3 here=c.feet();
        vec2 p=sceneClamp(flat(here)+step);
        // At the waterline the landing continues alongside a floating
        // canoe. A rim too high to step onto is a curved side wall, not
        // an opening over the submerged tread. Follow its tangent.
        if(here.y<.23f&&inRiver(p)){
            vec2 gap{};
            constexpr float margin=.112f;
            if(canoeTop(c.boat,p,margin,&gap)>here.y+.224f){
                float dist=glm::length(gap);
                if(dist<.00001f)break;
                vec2 before{};
                float room=canoeTop(c.boat,flat(here),margin,&before)<0.f?
                           margin:glm::length(before);
                if(dist<room)p+=gap*((room-dist)/dist);
                if(glm::dot(p-flat(here),step)<=.012f*glm::dot(step,step))break;
            }
        }
        auto support=below(w,p,here.y+.224f);
        auto skiff=[&](){
            float top=canoeTop(c.boat,p,canoeSole);
            if(top>support.y&&top<=here.y+.224f)support={top,true};
        };
        skiff();
        if(w.terrainAt(p)>here.y+.224f)break;
        // Sweep at the current height before starting a drop. Lowering
        // the capsule first would make its own rail repel it and trap the
        // walker on the very lip they were trying to step off.
        auto dropping=[&]{
            return support.y<here.y-.213f||steepDrop(w,flat(here),here.y,p,support.y);
        };
        bool leaving=dropping();
        vec3 next=at(p,leaving?here.y:support.y);
        vec3 drive=at(step);
        // If a fall has already wedged the shoulders into a close gap,
        // allow a slight sideways tuck until clear. This cannot open a
        // shortcut through a new gap encountered at normal walking width.
        const bool tight=collides(w,here,walkHeight-.025f,bodyRadius-.0001f,-1,.213f);
        float radius=bodyRadius;
        if(tight){
            // Measure the clearance already available where the feet
            // touched down. An inward step on a gunwale can gradually
            // restore full width without bouncing back into the rim.
            radius=.151f;
            eachFace(w,flat(here),[&](const Face& b){
                if(b.low<here.y+walkHeight-.025f&&surfaceTop(b,flat(here))>here.y+.213f){
                    auto hit=nearest(b.area,flat(here));
                    radius=std::min(radius,std::max(.067f,hit.distance-.0001f));
                }
                return false;
            });
        }
        if(pushBack(w,next,drive,walkHeight-.036f,.213f,radius)){
            if(glm::distance(flat(here),flat(next))>glm::length(step)+.007f)break;
            p=sceneClamp(flat(next));
            // At a wedge a second wall may push a corrected stride back
            // across the seam. Never begin a fall on a step that made no
            // progress in the requested direction.
            if(glm::dot(p-flat(here),step)<=.012f*glm::dot(step,step))break;
            if(w.terrainAt(p)>here.y+.224f)break;
            support=below(w,p,here.y+.224f);
            skiff();
            leaving=dropping();
        }
        if(here.y<.23f&&canoeTop(c.boat,p,canoeSole)>here.y+.224f)break;
        float level=waterSurface(p);
        if(level>noFloor&&support.y<level-.001f&&here.y<=level+.135f){
            if(!waterClear(w,c.boat,p,.158f))break;
            TravelEvent event{};
            t.velocity=at(glm::normalize(d)*1.38f);
            splashDown(c,at(p,level),level,event);
            return;
        }
        if(leaving){
            // If the next surface was excluded because its lip is above
            // step height, do not interpret the lower storey as open air.
            float head=here.y+walkHeight-.036f;
            if(slab(w,p,here.y,head)<head)break;
            if(narrowLanding(w,p,here.y,here.y-.035f,support))break;
            float speed=glm::length(flat(t.velocity));
            vec2 v=d*((speed>.3f?speed:1.75f)/length);
            position(c,at(p,here.y));
            startFall(c,at(v,-.15f));
            t.delay=.11f;
            break;
        }
        next=at(p,support.y);
        // Several ridges may fit inside one long sprint update. Spend one
        // step on the first lip rather than climbing two full risers in a
        // single leg extension. The next tick starts on a real surface.
        if(i&&std::abs(next.y-origin.y)>std::max(.224f,1.24f*length))break;
        if(!roomToStand(w,next,-1,radius))break;
        position(c,next);
        t.perched=support.perch||!ordinaryFoot(w,p,support.y);
    }
    vec2 moved=flat(c.feet()-origin);
    if(glm::length(moved)>.06f*length)c.bodyYaw=heading(moved);
}
void trackFoot(Camera& c,const World& w,vec3 oldEye,float dt){
    if(c.fly||c.tour||c.inspecting||c.boat.active()||c.traverse.controlling()||dt<=0)return;
    auto& t=c.traverse;
    t.velocity=(c.eye-oldEye)/dt;
    t.velocity.y=0;
    springContact(c,w,glm::length(flat(c.eye-oldEye)));
    status(c,w);
}
bool traverse(Camera& c,const World& w,const Weather& air,TraverseInput in,float dt,TravelEvent& report){
    report=TravelEvent::None;
    auto& t=c.traverse;
    if(c.fly||c.tour||c.inspecting||c.boat.active())return false;
    if(!(dt>0.f))return t.controlling();
    dt=std::min(.05f,dt);
    t.spray=std::max(0.f,t.spray-dt);
    if(!t.controlling()){
        if(t.glideMeters>0)t.age=std::min(4.f,t.age+dt);
        t.rest=std::max(0.f,t.rest-dt);
        t.impact=std::max(0.f,t.impact-dt*3.2f);
        if(t.rest<=0){
            float regen=glm::length(t.velocity)>.2f?.226f:.41f;
            t.stamina=std::min(1.f,t.stamina+dt*regen);
            if(t.stamina>.21f)t.exhausted=false;
        }
    }
    t.cooldown=std::max(0.f,t.cooldown-dt);
    t.delay=std::max(0.f,t.delay-dt);
    t.reroute=std::max(0.f,t.reroute-dt);
    if(in.grip&&t.phase==Traverse::Climb)releaseWall(c,false,in.axis);
    else if(in.grip&&!t.climbing()){
        if(t.exhausted||t.stamina<.078f)report=TravelEvent::Tired;
        else if(t.delay<=0){
            auto g=findGrip(w,c,inputDir(c,in.axis));
            if(g.face.id<0)g=findGrip(w,c,{});
            if(g.face.id>=0)attach(c,g);
            else report=TravelEvent::Miss;
        }
    }else if(t.inWater()&&!t.spring){
        // A short power stroke or a shallow hop is decided by swim().
    }else if(in.leap&&t.phase==Traverse::Climb)releaseWall(c,true,in.axis);
    else if(in.leap&&t.phase==Traverse::Walk&&t.cooldown<=0)takeOff(c,in.axis,in.sprint);
    else if(in.leap&&t.phase==Traverse::Glide&&t.cooldown<=0)startFall(c,t.velocity);
    else if(in.leap&&t.phase==Traverse::Air&&t.cooldown<=0){
        if(t.stamina<.055f||t.exhausted)report=TravelEvent::Tired;
        else if(canOpen(w,c))openWing(c);
        else report=TravelEvent::NoRoom;
    }
    if(!t.controlling())return false;
    // Short steps at the same cadence across frame rates prevent a fast
    // glide or a long fall tunnelling through thin bars and landings.
    int count=std::max(1,int(std::ceil(dt*120.f-.0001f)));
    float slice=dt/count;
    for(int i=0;i<count&&t.controlling();++i){
        t.age+=slice;
        if(t.phase==Traverse::Climb)climb(c,w,in,slice,report);
        else if(t.phase==Traverse::Mantle)overLip(c,w,slice);
        else if(t.inWater())swim(c,w,in,slice,report);
        else flyStep(c,w,air,in,slice,report);
        in.cruise=in.leap=false;
        if(t.stamina<=0&&!t.exhausted){
            t.exhausted=true;
            if(t.climbing())releaseWall(c,false,{});
            else if(t.phase==Traverse::Glide)startFall(c,t.velocity);
            report=TravelEvent::Tired;
        }
    }
    status(c,w);
    return true;
}
} // namespace zh
