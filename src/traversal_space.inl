// Collision and support queries for climbing, jumping and gliding. The
// ordinary walk controller still resolves the street, stair and boat paths.
constexpr float gripRadius=.30f,bodyRadius=.178f,noFloor=-1000.f;
vec2 flat(vec3 v){return {v.x,v.z};}
vec3 at(vec2 p,float h=0){return {p.x,h,p.y};}
vec2 facing(float yaw){float a=glm::radians(yaw);return {sinf(a),-cosf(a)};}
float heading(vec2 d){return glm::degrees(atan2f(d.x,-d.y));}
vec2 rightOf(vec2 d){return {-d.y,d.x};}
vec2 inputDir(const Camera& c,vec2 axis){
    vec2 f=facing(c.yaw);
    return (axis.x*rightOf(f)+axis.y*f)/std::max(1.f,glm::length(axis));
}
float ease(float x){return glm::smoothstep(0.f,1.f,x);}
float limitAngle(float degrees){return std::remainder(degrees,360.f);}
vec2 local(const Obstacle& a,vec2 p){
    vec2 d=p-a.center;
    return {a.c*d.x-a.s*d.y,a.s*d.x+a.c*d.y};
}
vec2 rotate(const Obstacle& a,vec2 v){return {a.c*v.x+a.s*v.y,a.c*v.y-a.s*v.x};}

// A Face id stays valid when copying a World. Walking walls predate 3D
// barriers and have a street-level base. Doors use their current positions.
struct Face {
    Obstacle area;
    float low=0,top=0;
    int id=-1;
    bool movable=false;
};
Face faceById(const World& w,int id){
    if(id<0)return {};
    size_t k=size_t(id);
    if(k<w.walls.size()){
        auto& a=w.walls[k];
        return {a,lane-.02f,lane+a.height,id};
    }
    k-=w.walls.size();
    if(k<w.barriers.size()){
        auto& b=w.barriers[k];
        return {b.area,b.bottom,b.top,id};
    }
    k-=w.barriers.size();
    if(k<w.faces.size()){
        auto& b=w.faces[k];
        return {b.area,b.bottom,b.top,id};
    }
    k-=w.faces.size();
    if(k/2<w.doors.size()){
        auto& d=w.doors[k/2];
        return {d.leaf(k%2?1:-1),d.sill.y,d.sill.y+d.height,id,true};
    }
    return {};
}
template<class F> bool eachFace(const World& w,vec2 p,F fn){
    for(const auto& a:w.nearWalls(p))
        if(fn(Face{a,lane-.02f,lane+a.height,int(&a-w.walls.data())}))return true;
    int n=int(w.walls.size());
    for(const auto& b:w.nearBarriers(p))
        if(fn(Face{b.area,b.bottom,b.top,n+int(&b-w.barriers.data())}))return true;
    n+=int(w.barriers.size());
    for(const auto& b:w.nearFaces(p))
        if(fn(Face{b.area,b.bottom,b.top,n+int(&b-w.faces.data())}))return true;
    n+=int(w.faces.size());
    for(const auto& d:w.doors){
        if(std::abs(p.x-d.sill.x)<d.width+1.4f&&std::abs(p.y-d.sill.z)<d.width+1.4f)
            for(int k=0;k<2;k++)
                if(fn(Face{d.leaf(k?1:-1),d.sill.y,d.sill.y+d.height,n+k,true}))return true;
        n+=2;
    }
    return false;
}
float surfaceTop(const Face& f,vec2 p){return barrierTop(f.area,f.top,p);}
struct Contact {vec2 normal;float distance,depth;};
Contact nearest(const Obstacle& a,vec2 p){
    vec2 q=local(a,p);
    vec2 d=q-glm::clamp(q,-a.half,a.half);
    float gap=glm::length(d);
    int i=0;
    if(gap>.00001f){
        i=std::abs(d.x)<std::abs(d.y);
        d/=gap;
    }else{
        vec2 edge=glm::abs(q)-a.half;
        i=edge.y>edge.x;
        gap=edge[i];d={};d[i]=std::copysign(1.f,q[i]);
    }
    return {rotate(a,d),gap,a.half[i]};
}
// Street and river are independent vertical layers. A point under a
// bridge has water at y=0 even though a walker can stand above it.
float naturalFloor(const World& w,vec2 p){
    if(inPond(p))return waterBed(p);
    if(inRiver(p)){
        for(float z:bridges)if(std::abs(p.y-z)<=bridgeWidth(z))
            return bridgeHeight(p.x,z);
        return dockFloor(p);
    }
    float earth=w.terrainAt(p);
    // Keep the classic lane in isolated test rooms and under shop floors.
    if(std::abs(p.x)<=18.6f&&std::abs(p.y)<50.5f)
        return std::max(earth,ground(p));
    return earth;
}
struct Support {
    float y=noFloor;
    bool perch=false;
};
// Find the highest surface crossed in a vertical sweep, including the
// underside route below a balcony, the load-bearing roof and thin rails.
Support below(const World& w,vec2 p,float limit){
    Support result;
    auto add=[&](float y,bool perch){
        if(y>result.y&&y<=limit)result={y,perch};
    };
    add(naturalFloor(w,p),false);
    for(const auto& d:w.nearDecks(p))
        if(d.height<=limit&&d.area.contains(p,.0004f))add(d.height,false);
    for(auto& run:w.nearSteps(p)){
        // The lower extension of a dock has a shorter run. Keep the
        // generic half-tread below step one from overriding its gradient.
        if(run.lower.y<.26f&&inRiver(p)&&std::abs(p.x)<2.44f)continue;
        vec2 q=run.local(p);
        if(std::abs(q.x)<=run.width*.5f&&q.y>=-.5f*run.run&&q.y<=run.run*run.count)
            add(run.height(q.y,true),false);
    }
    for(const auto& tile:w.nearTiles(p))add(tile.at(p),true);
    eachFace(w,p,[&](const Face& b){
        if(!b.movable&&b.area.contains(p,soleMargin))add(surfaceTop(b,p),true);
        return false;
    });
    return result;
}
float roofOver(const World& w,vec2 p,float lo,float hi){
    float y=hi;
    for(auto& tile:w.nearTiles(p)){
        float h=tile.at(p);
        if(h>=lo&&h<y)y=h;
    }
    return y;
}
float overhead(const World& w,vec2 p,float bottom,float limit,float radius=bodyRadius){
    float y=roofOver(w,p,bottom+.105f,limit);
    if(auto step=w.stairBlock(p,bottom,limit-bottom,radius))
        if(step->bottom>bottom+.15f)y=std::min(y,step->bottom);
    if(inRiver(p)){
        float ceiling=underpass({p.x+std::copysign(bodyRadius,p.x),p.y});
        if(ceiling>bottom+.07f)y=std::min(y,ceiling);
    }
    for(auto& d:w.nearDecks(p))
        if(d.height>bottom+.25f&&d.height-.14f<y&&d.area.contains(p,.045f))
            y=d.height-.14f;
    eachFace(w,p,[&](const Face& b){
        if(b.low>bottom+.18f&&b.low<y&&b.area.contains(p,radius))y=b.low;
        return false;
    });
    return y;
}
// An overhang that is harmless above the head still has an edge.
// Check thin slabs separately from the vertical collision prisms. A
// horizontal entry within boot clearance may land on the edge.
float slab(const World& w,vec2 p,float bottom,float limit){
    float low=bottom+.067f;
    float h=roofOver(w,p,low,limit);
    if(auto step=w.stairBlock(p,bottom,limit-bottom,0.f,.067f))
        h=std::min(h,std::max(low,step->bottom));
    for(auto& d:w.nearDecks(p))
        if(d.height>low&&d.height-.14f<h&&d.area.contains(p,.003f))
            h=d.height-.14f;
    float floor=naturalFloor(w,p);
    if(inRiver(p)&&bottom<3.3f){
        // An arch is solid all the way from its soffit to the deck. A
        // shallow-water jump can lift the boots above the lowest stone
        // while the entire torso is still below the top of the bridge.
        float cap=underpass({p.x+std::copysign(bodyRadius,p.x),p.y});
        if(cap<h){
            float deck=3.30f;
            for(float z:bridges)if(std::abs(p.y-z)<bridgeWidth(z)+.12f)deck=bridgeHeight(p.x,z);
            if(deck>low)h=std::min(h,std::max(cap,low));
        }
    }
    if(floor>low&&(floor<h||(!inRiver(p)&&w.terrainAt(p)>low)))h=std::min(h,low);
    return h;
}
bool collides(const World& w,vec3 foot,float height,float radius,int except=-1,float curb=.05f){
    vec2 p=flat(foot);
    if(w.stairBlock(p,foot.y,height,radius,curb))return true;
    return eachFace(w,p,[&](const Face& b){
        return b.id!=except&&b.low<foot.y+height&&surfaceTop(b,p)>foot.y+curb&&b.area.contains(p,radius);
    });
}
bool roomToStand(const World& w,vec3 foot,int except=-1,float radius=bodyRadius){
    return sceneInside(flat(foot))&&w.terrainAt(flat(foot))<=foot.y+.056f&&
           !collides(w,foot,walkHeight-.025f,radius,except,.213f)&&
           overhead(w,flat(foot),foot.y,foot.y+walkHeight,radius)>foot.y+walkHeight-.045f;
}

// At a low parapet beside a taller wall the slot can be narrower than
// the body. If the sole straddles its edge there is no direction to
// slide into the gap. Catch the top before the two sides can alternately
// push the walker through one another on the way down.
bool narrowLanding(const World& w,vec2& p,float from,float to,Support& floor,bool falling=false){
    vec2 landing=p;
    bool caught=false;
    eachFace(w,p,[&](const Face& cap){
        // The top of the enclosing box can be well above a sloped
        // handrail. Reject high faces using the local tread height.
        if(cap.movable||cap.top<to-.002f||cap.top<=floor.y+.07f||
           (cap.top>from+.10f&&surfaceTop(cap,p)>from+.10f))return false;
        Contact h=nearest(cap.area,p);
        if(h.distance<=.006f||h.distance>bodyRadius)return false;
        vec2 edge=p-h.normal*h.distance;
        float y=surfaceTop(cap,edge);
        if(y<to-.002f||y>from+.07f||y<=floor.y+.06f)return false;
        vec2 clear=edge+h.normal*bodyRadius;
        bool blocked=eachFace(w,clear,[&](const Face& wall){
            // Two nearly level vessels can also form a slot. At terminal
            // velocity the sole crosses both rims in a single substep.
            if(wall.id==cap.id||wall.low>=y+walkHeight||surfaceTop(wall,clear)<y-.204f)return false;
            auto other=nearest(wall.area,clear);
            float alignment=glm::dot(other.normal,h.normal);
            return (other.distance<bodyRadius&&alignment<-.67f)||
                   (other.distance<bodyRadius*.61f&&alignment<-.24f);
        });
        // On a vertical descent, catch a thin lip crossed by the centre
        // of either sole, especially at the rounded end of a gunwale.
        // Do not magnetise an ordinary stride leaving that same lip.
        // A toe over the end of a beam has the same support as one on
        // its long side. Measure the thinner axis, not the approach axis.
        float halfWidth=std::min(cap.area.half.x,cap.area.half.y);
        if(!blocked&&!(falling&&h.distance<.083f&&halfWidth<.162f))return false;
        for(float inset:{.009f,.037f,.071f,.147f,.191f}){
            // On a vertical drop put the centre of the sole on the cap.
            // A moving boot can catch the near edge before taking a stride.
            if(falling&&inset<.07f)continue;
            vec2 target=edge-h.normal*std::min(inset,h.depth);
            float top=surfaceTop(cap,target);
            // A projecting stone can overlap the slope of a higher tile.
            // Check the landing under the shifted sole, including that tile.
            top=std::max(top,below(w,target,top+.145f).y);
            if(!roomToStand(w,at(target,top)))continue;
            landing=target;
            floor={top,true};
            caught=true;
            break;
        }
        return false;
    });
    if(caught)p=landing;
    return caught;
}

// Resolve on the free side of the swept capsule. At a rail top the arms
// and legs are allowed to pass over the cap, never through the upright.
bool pushBack(const World& w,vec3& foot,vec3& velocity,float height,float step=.066f,
              float radius=bodyRadius,vec2 approach={}){
    bool impact=false;
    vec2 previous{};
    for(int pass=0;pass<3;pass++){
        vec2 p=flat(foot),normal{};
        float push=0;
        // The side of a flight can be a solid plinth or an open run
        // of boards. Use the actual member at body height, never the
        // axis of the entire stairway as a repelling plane.
        if(auto stair=w.stairBlock(p,foot.y,height,radius,std::max(step,.213f))){
            auto h=nearest(stair->area,p);
            if(h.distance>-.001f){
                push=std::max(0.f,radius-h.distance);
                normal=h.normal;
            }
        }
        eachFace(w,p,[&](const Face& b){
            float depth=surfaceTop(b,p)-foot.y;
            if(b.low>=foot.y+height||depth<=step)return false;
            // During a fall the toe leaves the coping first. Widen
            // continuously from the boot to the shins instead of making
            // a departing ridge repel the whole body at ankle height.
            float width=step>.2f?radius:glm::mix(.024f,radius,glm::smoothstep(step,.231f,depth));
            Contact h=nearest(b.area,p);
            // At gliding speed a boot can move past the midline of a
            // slim rail in one slice. Keep the entry normal instead of
            // accelerating through its opposite side.
            if(pass==0&&h.distance<0&&glm::dot(approach,h.normal)>0){
                auto entry=nearest(b.area,p-approach);
                if(entry.distance>=0){
                    h.normal=entry.normal;
                    h.distance=entry.distance+glm::dot(approach,entry.normal);
                }
            }
            if(width-h.distance>push){normal=h.normal;push=width-h.distance;}
            return false;
        });
        // roomToStand tests the exact radius after a walking step. Even a
        // sub-millimetre overlap left here could reject the entire stride.
        if(push<=0.f||(step<.2f&&push<.00001f))break;
        // Two angled sides can leave less than a shoulder width at
        // ankle height, for example a crate beside a tapering gunwale.
        // Share that shortage on descent instead of bouncing between
        // the two normals. Keep the full sweep for a planted stride.
        bool squeezed=glm::dot(normal,previous)<(step>.2f?-.996f:-.90f);
        foot+=at(normal)*(squeezed?.5f*push:std::min(push,.17f)+.0001f);
        float along=glm::dot(flat(velocity),normal);
        if(along<0)velocity-=at(normal)*along;
        impact=true;
        if(squeezed)break;
        previous=normal;
    }
    return impact;
}

// Intersect a horizontal ray with a rotated rail or a landing. A real
// balcony can be made from several short, overlapping arcs. Working in
// its local axes avoids picking a flower box behind the parapet.
bool interval(const Obstacle& a,vec2 p,vec2 n,float margin,float& enter,float& leave){
    vec2 v=local(a,p),d=local(a,a.center+n);
    enter=-100.f;leave=100.f;
    for(int k=0;k<2;++k){
        float h=a.half[k]+margin;
        if(std::abs(d[k])<1.e-5f){
            if(std::abs(v[k])>h)return false;
        }else{
            float u=(-h-v[k])/d[k],s=(h-v[k])/d[k];
            enter=std::max(enter,std::min(u,s));
            leave=std::min(leave,std::max(u,s));
        }
    }
    return enter<=leave;
}

struct Grip {
    Face face{};
    vec2 edge{},n{};
    float depth=0,score=1.e5f;
};
Grip findGrip(const World& w,const Camera& c,vec2 wanted){
    Grip result;
    vec3 foot=c.feet();
    vec2 p=flat(foot);
    bool air=c.traverse.flying();
    if(glm::length(wanted)<.22f)wanted=facing(c.yaw);
    else wanted=glm::normalize(wanted);
    eachFace(w,p,[&](const Face& b){
        if(b.movable||b.top<foot.y+.255f||b.low>foot.y+1.35f)return false;
        auto h=nearest(b.area,p);
        float range=air?.51f:.79f;
        // Outside the inner town the path edge can precede the garden
        // wall. Only bridge the gap when the character is facing it.
        if(!air&&p.x>18.19f)range=1.08f;
        if(h.distance<-.044f||h.distance>range)return false;
        float aim=-glm::dot(wanted,h.normal);
        if(aim<(air?-.18f:.18f))return false;
        // A post beside the trail can be closer than the wall straight
        // ahead. Only offer it when the reaching hand can meet it. Keep
        // the broader rescue grip available while falling or gliding.
        float start,end;
        bool post=std::max(b.area.half.x,b.area.half.y)<bodyRadius;
        if(post&&!air&&(!interval(b.area,p,wanted,.232f,start,end)||
                       end<-.002f||start>range+.02f))return false;
        vec2 edge=p-h.normal*h.distance;
        float score=h.distance+.42f*(1-aim);
        if(b.top<foot.y+.56f)score+=.12f;
        if(score>=result.score)return false;
        vec3 catchAt=at(edge+h.normal*gripRadius,foot.y);
        if(collides(w,catchAt,1.38f,.142f,b.id,.115f))return false;
        // A bank directly under an arch has no exposed lip to pull
        // onto. Keep swimming instead of gripping behind the stone.
        if(c.traverse.inWater()&&inRiver(flat(catchAt))){
            vec2 crown{catchAt.x+std::copysign(bodyRadius,catchAt.x),catchAt.z};
            if(underpass(crown)<std::min(b.top+walkHeight,foot.y+2.55f))return false;
        }
        // A more distant wall cannot be selected through a closer rail.
        if(h.distance>.49f&&collides(w,.5f*(foot+catchAt),1.38f,.132f,b.id))return false;
        result={b,edge,h.normal,h.depth,score};
        return false;
    });
    return result;
}
