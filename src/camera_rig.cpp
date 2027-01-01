#include "camera_rig.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>

namespace zh {
namespace {
// A short camera boom can cross geometry that is irrelevant to walking,
// including roof overhangs, lamps, the far parapet and the sides of stalls.
// Keep separate 3D colliders, with a 2 m grid for broad-phase queries.
struct Collider {
    vec3 center,half;
    glm::mat3 axes;
    // For a triangle, local +X is the base and +Y points to the
    // third vertex. Clip against the two sloping edges as well as the
    // enclosing prism, so an empty corner never blocks a view.
    vec3 left{},right{};
    mutable unsigned tested=0;
    float limit(vec3 start,vec3 direction,float radius,float length)const{
        vec3 o=axes*(start-center),d=axes*direction;
        vec3 h=half+vec3(radius);
        constexpr float skin=.025f;
        // Test an overlapping shoulder against a fixed exit distance.
        // Truncating 'last' to the short lift probe used to turn solid walls
        // into empty space whenever that probe fell below 22.5 cm.
        float first=0,last=std::max(.25f,length+skin);
        for(int i=0;i<3;i++){
            if(std::abs(d[i])<1.e-6f){
                if(std::abs(o[i])>h[i])return length;
            }else{
                float a=(-h[i]-o[i])/d[i],b=(h[i]-o[i])/d[i];
                first=std::max(first,std::min(a,b));
                last=std::min(last,std::max(a,b));
                if(last<first)return length;
            }
        }
        if(left.x!=0){
            for(auto edge:{left,right}){
                float den=edge.x*d.x+edge.y*d.y;
                float gap=edge.z+radius-edge.x*o.x-edge.y*o.y;
                if(std::abs(den)<1.e-6f){if(gap<0)return length;}
                else if(den>0)last=std::min(last,gap/den);
                else first=std::max(first,gap/den);
                if(first>last)return length;
            }
        }
        // A small intersecting edge at the pivot must not pin the camera
        // to the player's face when the camera is travelling away from it.
        if(first<.001f&&last<.25f){
            vec3 outward=o-glm::clamp(o,-half,half);
            if(glm::dot(outward,d)>=-.000001f)return length;
        }
        return glm::clamp(first-skin,0.f,length);
    }
};
bool nonSolid(Surface s){
    return s==Leaves||s==Blossom||s==Willow||s==Foliage||s==Petal||s==Grass||
           s==Sign||s==WaterPlant||s==Hill||s==Hillside||s==Pine||s==Glow||s==SilkFringe;
}
}

struct CameraRig::Impl {
    static constexpr int sizeX=68,sizeZ=76;
    struct Span {int index;float bottom,top;};
    std::array<std::vector<Span>,sizeX*sizeZ> grid;
    std::vector<Collider> objects;
    const World& world;
    unsigned serial=0,relocation=0;
    vec3 previous{},previousDir{},rawDir{},lastTurn{};
    float lastPivotY=0,stepOffset=0,appliedLift=0;
    bool walking=false;
    float time=-1,arm=0,settle=0,ink=0,photo=0,shoulder=0;
    vec2 offset{};
    float fade=0,lastGap=0,revealTime=0,travelWeight=0;
    float shoulderReach=0;
    float slide=0,slideHold=0,spread=0;
    float inkGoal=0,photoGoal=0,widen=0,terrainFrame=0;
    vec3 lastPivot{},lastEye{},lastMotion{},displayed{},lastOpening{};
    float minimumHeight=.29f;
    std::array<Collider,3> skiff{};
    bool nearSkiff=false;
    bool third=false,inspecting=false;
    float orbitYaw=0,inputYaw=0,orbitPitch=0,orbitRange=portraitDefault;
    static int col(float x){return std::clamp(int(floorf(x*.5f))+sizeX/2,0,sizeX-1);}
    static int row(float z){return std::clamp(int(floorf(z*.5f))+sizeZ/2,0,sizeZ-1);}
    void add(vec3 c,vec3 h,glm::mat3 basis,vec3 left={},vec3 right={}){
        vec3 r=glm::abs(basis[0])*h.x+glm::abs(basis[1])*h.y+glm::abs(basis[2])*h.z;
        if(std::abs(c.x)-r.x>sizeX-1||std::abs(c.z)-r.z>sizeZ-1||c.y-r.y>64||c.y+r.y<.08f)return;
        int i=int(objects.size());
        objects.push_back({c,h,glm::transpose(basis),left,right});
        for(int z=row(c.z-r.z);z<=row(c.z+r.z);z++)
            for(int x=col(c.x-r.x);x<=col(c.x+r.x);x++)grid[z*sizeX+x].push_back({i,c.y-r.y,c.y+r.y});
    }
    void triangle(vec3 a,vec3 b,vec3 c,Surface surface){
        vec3 n=glm::cross(b-a,c-a);
        if(glm::dot(n,n)<(surface==Hill||surface==Spring?1.e-12f:.018f*.018f))return;
        // Only pools displace the lens. A falling sheet fades along
        // the line of sight so it need not push against the boom.
        if(surface==Spring&&std::abs(n.y)<.55f*glm::length(n))return;
        vec3 u=glm::normalize(b-a);n=glm::normalize(n);
        glm::mat3 basis(u,glm::cross(n,u),n);
        float width=glm::length(b-a);
        vec2 tip{glm::dot(u,c-a),glm::dot(basis[1],c-a)};
        if(tip.y<.000001f)return;
        vec2 lo{std::min(0.f,tip.x),0},hi{std::max(width,tip.x),tip.y};
        // Small shoots move with the leaves. Retain their parent stems.
        if(surface==Bark&&std::min(hi.x-lo.x,hi.y)<.106f)return;
        vec2 mid=(lo+hi)*.5f;
        vec2 left=glm::normalize(vec2(-tip.y,tip.x));
        vec2 right=glm::normalize(vec2(tip.y,width-tip.x));
        // The camera can look upstream from a lower pool. Give the
        // shallow water volume down to its bed so that a nearly level
        // boom cannot enter the next pool from beneath the waterfall.
        float thickness=0;
        if(surface==Spring){
            vec3 p=(a+b+c)/3.f;
            vec2 q{p.x,p.z};
            float bed=world.terrainAt(q);
            for(const auto& d:world.nearDecks(q))
                if(d.height<=p.y&&d.area.contains(q,.0004f))bed=std::max(bed,d.height);
            thickness=.5f*glm::clamp(p.y-bed,0.f,swimStop)*std::abs(n.y);
        }
        add(a+basis*vec3(mid,-std::copysign(thickness,n.y)),vec3((hi-lo)*.5f,thickness),basis,
            vec3(left,-glm::dot(left,mid)),vec3(right,right.x*width-glm::dot(right,mid)));
    }
    Impl(const World& world):world(world){
        // The foot solver and the lens consume the exact same terrain
        // triangles. Thin triangles remain solid on the steep cut banks.
        for(const RoofFacet& f:world.terrain){
            vec3 a{f.a.x,f.y.x,f.a.y};
            triangle(a,a+vec3(f.u.x,f.y.y,f.u.y),a+vec3(f.v.x,f.y.z,f.v.y),Hill);
        }
        // Only the pools have a bed. Free-falling curtains and spray
        // can cross the lens without shortening the camera arm.
        for(const auto& f:world.springs){
            vec3 a{f.a.x,f.y.x,f.a.y};
            triangle(a,a+vec3(f.u.x,f.y.y,f.u.y),a+vec3(f.v.x,f.y.z,f.v.y),Spring);
        }
        for(auto& entry:world.blocks){
            auto& block=entry.second;
            for(int kind=Box;kind<=Crown;kind++)for(auto& instance:block.items[kind]){
                if(nonSolid(Surface(int(instance.tint.w+.5f)%100)))continue;
                glm::mat3 basis(instance.model);
                vec3 h;
                for(int i=0;i<3;i++){
                    h[i]=glm::length(basis[i]);
                    basis[i]/=std::max(.00001f,h[i]);
                }
                if(kind==Box)h*=.5f;
                if(kind==Rod)h.y*=.5f;
                if(glm::length(h)<.116f)continue;
                if(kind==Rod&&h.x<.022f)continue;
                if(kind==Shade)h.x=h.z=h.x+.06f;
                add(vec3(instance.model[3]),h,basis);
            }
            // A tight, oriented prism per face also covers curved tiled roofs,
            // tree trunks, moon gates and the non-planar stone arch.
            const auto& mesh=block.mesh;
            for(size_t i=0;i+2<mesh.idx.size();i+=3){
                auto& v=mesh.v[mesh.idx[i]];
                auto surface=Surface(int(v.tint.w+.5f)%100);
                if(nonSolid(surface)||surface==Spring)continue;
                vec3 a=v.p,b=mesh.v[mesh.idx[i+1]].p,c=mesh.v[mesh.idx[i+2]].p;
                triangle(a,b,c,surface);
            }
        }
    }
    void waterline(const Camera& player){
        const auto& boat=player.boat;
        // A bank or a boat may be behind a swimmer looking out onto
        // open water. Test the floating hull at its current mooring.
        vec2 p{player.eye.x,player.eye.z};
        float level=player.traverse.inWater()&&!player.traverse.spring?player.traverse.waterLevel:0.f;
        minimumHeight=level+.29f;
        nearSkiff=!boat.active()&&player.eye.y<4.f&&glm::distance(p,boat.center)<8.f;
        if(!nearSkiff)return;
        vec2 d=boat.forward();
        glm::mat3 axes=glm::transpose(glm::mat3(vec3(-d.y,0,d.x),up(1),vec3(d.x,0,d.y)));
        for(int side:{-1,0,1}){
            vec2 pos=boat.center+d*(.976f*side);
            vec3 half=side?vec3(.335f,.252f,.335f):vec3(.427f,.174f,.652f);
            skiff[side+1]={{pos.x,half.y-.054f,pos.y},half,axes};
        }
    }
    float available(vec3 pivot,vec3 dir,float distance,float radius){
        if(++serial==0){for(auto& obj:objects)obj.tested=0;++serial;}
        vec3 end=pivot+dir*distance;
        vec3 lo=glm::min(pivot,end)-(radius+.025f),hi=glm::max(pivot,end)+(radius+.025f);
        for(int z=row(lo.z);z<=row(hi.z);z++)for(int x=col(lo.x);x<=col(hi.x);x++){
            for(auto span:grid[z*sizeX+x]){
                if(span.bottom>hi.y||span.top<lo.y)continue;
                auto& obj=objects[span.index];
                if(obj.tested==serial)continue;
                obj.tested=serial;
                distance=obj.limit(pivot,dir,radius,distance);
                if(distance<=0)return 0;
            }
        }
        // Resolve the boom against the current opening on both sides.
        for(const auto& door:world.doors){
            if(glm::distance(door.sill,pivot)>distance+door.width+door.height)continue;
            for(int side:{-1,1}){
                auto a=door.leaf(side);
                glm::mat3 axes(vec3(a.c,0,-a.s),up(1),vec3(a.s,0,a.c));
                Collider leaf{{a.center.x,door.sill.y+.5f*door.height,a.center.y},
                              {a.half.x,.5f*door.height,a.half.y},glm::transpose(axes)};
                distance=leaf.limit(pivot,dir,radius,distance);
            }
        }
        if(nearSkiff&&lo.y<.46f)for(const auto& part:skiff)
            distance=part.limit(pivot,dir,radius,distance);
        if(dir.y<-.001f)distance=std::min(distance,std::max(0.f,pivot.y-minimumHeight)/-dir.y);
        return distance;
    }
    // Begin levelling off while either end of the boom approaches a
    // bridge. Use the requested length, independent of the shortened arm.
    // The projected waterline stays steady through swimming and treading.
    float riverPitch(vec3 pivot,vec3 aft,float requested,float range)const{
        vec3 tail=pivot+aft*range;
        float pitch=std::min(0.f,requested);
        float low=pitch;
        for(float z:bridges){
            float gap=std::max({0.f,std::min(pivot.z,tail.z)-z,z-std::max(pivot.z,tail.z)})-bridgeWidth(z);
            float blend=1.f-glm::smoothstep(.52f,3.57f,gap);
            if(blend<=0.f)continue;
            float x=std::min(bank,std::max(std::abs(pivot.x),std::abs(tail.x))+.16f);
            float ceiling=underpass({x,z});
            float rise=glm::clamp(ceiling-pivot.y-.208f,0.f,range);
            float stop=-glm::degrees(asinf(rise/range));
            low=std::max(low,glm::mix(pitch,std::max(pitch,stop),blend));
        }
        float drop=glm::clamp(pivot.y-minimumHeight-.036f,0.f,range);
        return glm::clamp(requested,low,glm::degrees(asinf(drop/range)));
    }
    // When reaching out from a ledge the target can touch a parapet.
    // The sightline at the shoulder needs much less space than the near
    // plane at the lens. Widen it once clear of the climbing pose.
    float sightline(vec3 pivot,vec3 dir,float distance,float radius,bool outward){
        float room=available(pivot,dir,distance,radius);
        constexpr float shoulderSpan=.48f;
        if(!outward||room>=shoulderSpan||distance<=shoulderSpan)return room;
        float near=available(pivot,dir,shoulderSpan,.025f);
        if(near<shoulderSpan)return near;
        return near+available(pivot+dir*near,dir,distance-near,radius);
    }
    bool clear(vec3 a,vec3 b,float radius){
        float span=glm::length(b-a);
        return span<.0001f||available(a,(b-a)/span,span,radius)>=span-.00001f;
    }
    // When the player has rounded a post, the direct route to the new
    // shoulder may still lead through it. Only search for a bend after
    // the usual short sweeps have all failed. No per-frame allocations.
    void aroundCorner(Lens& lens,vec3& pivot,vec3& eye,float budget){
        vec3 to=eye-lastEye;
        float length=glm::length(to);
        if(length<=budget+.0001f)return;
        // Finish sliding along the old side of a post even when doing so
        // briefly takes the lens sideways relative to the new destination.
        float oldArm=glm::distance(lastEye,lastPivot);
        if(oldArm>.125f&&clear(lastEye,lastPivot,.063f)&&
           clear(lastPivot,pivot,.026f)&&!clear(lastEye,eye,.055f)){
            eye=glm::mix(lastEye,lastPivot,std::min(1.f,budget/oldArm));
            pivot=lastPivot;
            lens.arm=glm::distance(eye,pivot);
            return;
        }
        float t=budget/length;
        vec3 step=lastEye+to*t,bend{};
        constexpr float none=1.e6f;
        float best=none;
        auto test=[&](vec3 corner){
            vec3 delta=corner-lastEye;
            float dist=glm::length(delta);
            if(dist<.001f||corner.y<minimumHeight)return;
            // Each regular step must reduce the remaining distance. A
            // stationary view cannot bounce between opposite detours.
            if(glm::dot(delta,to)<.6f*dist*std::min(dist,budget))return;
            float cost=dist+glm::distance(corner,eye);
            if(cost>=best||!clear(lastEye,corner,.064f))return;
            if(!clear(corner,eye,.054f)&&!clear(corner,pivot,.038f)&&
               !clear(corner,previous,.038f)&&!clear(corner,previous-up(.70f),.022f))return;
            bend=corner;
            best=cost;
        };
        // Try the old and new shoulders, then follow an edge of the
        // opening. For sloping braces, also test across the plane normal
        // to the blocked ray, preferring the shortest clear detour.
        for(vec3 p:{eye,pivot,previous,step,lastPivot,lastPivot-up(.17f),lastPivot+up(.17f),
                    previous-up(.72f),previous-up(1.f)})test(p);
        for(float y:{lastEye.y,pivot.y,eye.y}){
            test({lastEye.x,y,pivot.z});
            test({pivot.x,y,lastEye.z});
        }
        test({previous.x,lastEye.y,previous.z});
        test({eye.x,lastEye.y,eye.z});
        test({lastEye.x,eye.y,lastEye.z});
        if(best>length+.05f){
            vec3 mid=(lastEye+eye)*.5f;
            vec3 side=glm::cross(to,up(1));
            side=glm::length(side)<.001f?dx(1):glm::normalize(side);
            vec3 lift=glm::normalize(glm::cross(to,side));
            for(float radius:{.28f,.57f,.86f}){
                test(mid+side*radius);test(mid-side*radius);
                test(mid+lift*radius);test(mid-lift*radius);
            }
        }
        // With the lens at the shoulder, a narrow cleft between rocks
        // may still leave the actual path and optical centre clear.
        if(best<none){
            pivot=glm::mix(lastPivot,pivot,t);
            eye=lastEye+(bend-lastEye)*std::min(1.f,budget/glm::distance(lastEye,bend));
        }else if(lens.arm<.22f&&clear(lastEye,eye,.018f)&&
                 clear(step,step+lens.view.forward()*.075f,.018f)){
            pivot=glm::mix(lastPivot,pivot,t);
            eye=step;
        }else if(glm::distance(lastPivot,pivot)<.67f&&
                 clear(lastEye,step,.064f)&&clear(lastPivot,step,.024f)){
            eye=step;
            pivot=lastPivot;
        }else return;
        lens.arm=glm::distance(eye,pivot);
    }
    float opacity(const Lens& lens,const Camera& player,vec3 right,float room,float dt,float advance){
        // Measure from the displayed eye. Raising the pivot onto a sill
        // changes the arm length even when the head stays out of the way.
        const Camera& view=lens.view;
        vec3 head=player.eye+up(stepOffset-.097f*travelerScale);
        vec3 toHead=head-view.eye;
        float depth=glm::dot(toHead,view.forward());
        float side=std::abs(glm::dot(toHead,right));
        float distance=glm::length(toHead);
        float gap=std::min(distance,depth+std::min(.151f,.66f*side));
        float reach=lens.arm;
        if(walking&&!player.traverse.perched){
            // A pivot still in the doorway can lag behind the actual
            // head. Compress the boom without fading a distant actor.
            gap=glm::mix(gap,std::max(gap,distance-.42f),travelWeight);
            reach=glm::mix(reach,std::max(reach,depth-.022f),travelWeight);
            gap=std::min(gap,reach+.08f*glm::smoothstep(.215f,.405f,reach));
        }else{
            // The head does not follow the standing eye while aboard,
            // swimming or climbing. Also allow for the folded wing frame.
            float high=glm::smoothstep(1.48f,1.775f,(view.eye.y-player.feet().y)/travelerScale);
            gap=lens.arm+.23f*shoulder*high-.44f*spread;
        }
        // Spread the near-plane guard over a wider distance while
        // running; the head can move several centimetres per frame.
        float w=travelWeight;
        float safety=std::min(glm::smoothstep(.216f,.354f+.036f*w,gap),
                              glm::smoothstep(.20f-.018f*w,.43f+.024f*w,reach));
        float maxFall=(8.4f+3.3f*w)*dt;
        if(walking&&!lens.cut&&fade-maxFall>safety){
            // At a low frame rate a trailing boom can pass its pivot in
            // one update. Respect the fade rate while the lens is still
            // safely outside the head and upper-body capsule.
            vec3 nearest=toHead;
            nearest.y=std::min(0.f,nearest.y);
            float clearBody=glm::smoothstep(shoulderRadius+.007f,shoulderRadius+.142f,
                                            glm::length(nearest));
            safety=std::max(safety,std::min(clearBody,fade-maxFall));
        }
        auto visibility=[](float d){return glm::smoothstep(.216f,.466f,d);};
        constexpr float revealDuration=.14f;
        if(lens.cut){
            fade=visibility(gap);
            revealTime=revealDuration;
        }else if(dt>0){
            // Anticipate a retreat into the lens using actual travel
            // after collision resolution, not the requested stick speed.
            float speed=std::max(0.f,(lastGap-gap)/dt);
            float backing=(walking?.098f:.06f)*std::max(0.f,advance)/dt;
            float lead=std::min(speed*(.06f+.011f*w),.12f+backing+.22f*w);
            // A low railing can shorten the distant arm quickly and
            // still leave a clear view of the whole actor. Only lead a
            // fast turn when the obstruction reaches the shoulder.
            float stop=std::min(room,arm)+shoulderReach;
            float closing=std::max(0.f,gap-stop-.048f);
            float tight=1.f-glm::smoothstep(.70f,.83f,std::min(gap,stop)-backing);
            float target=visibility(gap-std::min(lead,closing+backing+.30f*tight*w));
            // A post can uncover a shoulder for just one frame. Ease
            // into a reveal, but never delay hiding an obstructed view.
            if(walking){
                if(std::min(safety,target)<fade-.004f)revealTime=0;
                else revealTime=std::min(revealDuration,revealTime+dt);
                if(target>fade&&revealTime<revealDuration){
                    float mid=std::max(0.f,revealTime-.5f*dt);
                    target=glm::mix(fade,target,glm::smoothstep(0.f,revealDuration,mid));
                }
            }
            float rate=target<fade?37.f+20.f*w:27.f-17.f*w;
            float delta=(target-fade)*(1.f-expf(-rate*dt));
            fade+=glm::clamp(delta,-maxFall,7.9f*dt);
            if(std::abs(target-fade)<.001f)fade=target;
        }
        lastGap=gap;
        fade=std::min(safety,fade);
        // Avoid a second full shading pass for a sub-code-value change.
        if(fade<.5f/255.f)return 0;
        if(fade>1.f-.5f/255.f)return 1;
        return fade;
    }
    // A grazing contact can change the unobstructed ray from several
    // metres to a few centimetres in a single frame. Ease the actual lens
    // along the last clear path while the new boom retracts. Screen aim
    // follows user input directly. Only the viewpoint can lag and only if
    // its swept volume and the sight line to the player are both clear.
    void easeCorner(Lens& lens,vec3 pivot,vec3 dir,vec3 right,vec3 movement,
                    float turn,float radius,float dt){
        vec3 eye=pivot+dir*lens.arm;
        // A fully compressed arm has no radius test of its own. Trim
        // the lateral offset against the jamb from the walking eye as
        // well, or two equally short detours can alternate indefinitely.
        if(walking&&lens.arm<.16f){
            vec3 head=previous+up(stepOffset);
            float weight=1.f-glm::smoothstep(.05f,.16f,lens.arm);
            // Once the shoulder no longer fits, look from the head.
            // Keep the walking direction fixed as the post passes by.
            float side=glm::dot(eye-head,right)*weight;
            if(std::abs(side)>.0001f){
                vec3 in=side>0?-right:right;
                pivot+=in*available(eye,in,std::abs(side),.047f);
                eye=pivot+dir*lens.arm;
            }
            vec3 offset=eye-head;
            float span=glm::length(offset);
            if(span>.001f){
                float room=available(head,offset/span,span,.072f);
                pivot-=offset*(weight*(span-room)/span);
                eye=pivot+dir*lens.arm;
            }
        }
        const vec3 target=eye,goalPivot=pivot;
        vec3 to=eye-lastEye;
        float length=glm::length(to);
        const float motion=glm::length(movement);
        auto closingSpeed=[](float d){return glm::mix(1.34f,6.72f,glm::smoothstep(.38f,.90f,d));};
        float stride=motion+turn*lens.arm;
        const float fullBudget=std::max(dt*6.72f,stride+dt*2.5f);
        float budget=fullBudget;
        // Leave enough frames to pass the shoulder in a tight orbit.
        if(walking&&lens.arm<.72f){
            float past=glm::distance(lastPivot,lastEye);
            float nearSpeed=closingSpeed(past);
            // Backing up already closes part of the distance. Let the
            // player catch up to the camera, then clear the doorway.
            float advance=std::max(0.f,glm::dot(movement,dir));
            float lag=glm::smoothstep(.10f,.28f,glm::distance(lastPivot,pivot));
            float allowance=motion+(nearSpeed+.68f*lag*travelWeight)*dt-1.2f*advance;
            budget=std::min(budget,std::max(dt*1.16f,allowance));
        }
        // A fast descent, orbit and boom retraction can all happen
        // together. Share a travel budget instead of adding their speeds.
        // On a long free fall the lens still has to keep up vertically.
        if(movement.y< -7.5f*dt&&turn<.12f&&lens.view.traverse.phase!=Traverse::Glide)
            budget=std::min(budget,std::max(11.3f*dt,-1.04f*movement.y));
        if(!lens.cut&&turn<.3f&&length>budget+.00001f){
            float t=budget/length;
            float clearance=radius-.026f;
            auto tryEye=[&](vec3 proposed){
                // Every intermediate position must retain a way out
                // along its own boom. Testing just the next movement
                // can leave the lens on the wrong side of a thin post.
                if(!clear(lastEye,proposed,clearance))return false;
                auto center=glm::mix(lastPivot,pivot,t);
                if(!clear(center,proposed,clearance)){
                    if(!clear(lastPivot,proposed,clearance))return false;
                    center=lastPivot;
                }
                // A doorway may briefly hide the shoulder. Keep the
                // last visible opening until the lens has crossed it.
                if(!clear(pivot,proposed,.024f)&&!clear(previous,proposed,.024f)&&
                   !clear(previous-up(.37f),proposed,.024f)){
                    if(glm::distance(lastPivot,pivot)>1.45f||!clear(lastPivot,proposed,clearance))return false;
                    center=lastPivot;
                }
                lens.arm=glm::length(proposed-center);
                eye=proposed;
                pivot=center;
                return true;
            };
            // Slide back along the clear side of a corner before
            // crossing it. Require progress towards the destination even
            // if the near plane touches the trim, so a resting camera
            // cannot oscillate between an extension and a retraction.
            auto retreat=[&](vec3 center){
                vec3 in=center-lastEye;
                float d=glm::length(in);
                if(d<.001f)return false;
                float step=std::min({budget,d,glm::dot(in,to)/d});
                return step>.001f&&tryEye(lastEye+in*(step/d));
            };
            if(!tryEye(lastEye+to*t)&&!retreat(pivot)&&!retreat(lastPivot)){
                // A doorway's trim may touch only the extra margin.
                // Try the same short sweep without the comfort padding,
                // accounting for the 25 mm stop in Collider::limit.
                clearance=radius-.06f;
                if(!tryEye(lastEye+to*t)){
                    // The player can already be through a doorway as
                    // the diagonal still crosses its jamb. Slide along
                    // the frame, accepting only a shorter route to eye.
                    vec3 toward=previous-lastEye;
                    for(int axis:{0,2}){
                        vec3 edgeStep{};
                        edgeStep[axis]=glm::clamp(toward[axis],-budget,budget);
                        if(glm::dot(edgeStep,to)>.5f*glm::dot(edgeStep,edgeStep)&&
                           tryEye(lastEye+edgeStep))break;
                    }
                }
                aroundCorner(lens,pivot,eye,budget);
            }
        }
        // A thin post can cut off both the desired eye and the walking
        // pivot in a single step. Back out through the last clear opening
        // at normal speed. Recheck the entire segment in case a door moved.
        if(lens.cut||!walking||turn>=.3f)lastOpening=previous;
        else if(dt>0.f){
            constexpr float margin=.055f;
            vec3 chest=previous-up(.42f);
            float d=glm::distance(eye,lastEye);
            if(d>fullBudget+.001f||(length>budget&&d>.001f&&
               !clear(eye,previous,margin)&&!clear(eye,chest,margin)&&
               !clear(lastEye,target,margin))){
                auto retreat=[&](vec3 anchor){
                    vec3 in=anchor-lastEye;
                    float span=glm::length(in);
                    if(span<.014f||!clear(lastEye,anchor,margin))return false;
                    float step=std::min(fullBudget,motion+closingSpeed(span)*dt);
                    eye=lastEye+in*(std::min(span,step)/span);
                    pivot=anchor;
                    lens.arm=glm::distance(eye,pivot);
                    return true;
                };
                // Once the direct exit is open, prefer it to retreating
                // again around the same post as the arm extends.
                if(d>fullBudget+.001f&&clear(lastEye,target,margin)){
                    eye=lastEye+to*(budget/length);
                    pivot=glm::mix(lastPivot,goalPivot,budget/length);
                    lens.arm=glm::distance(eye,pivot);
                }else if(!retreat(previous)&&!retreat(chest)&&!retreat(previous-up(.76f))&&
                         !retreat(lastPivot))retreat(lastOpening);
            }
            if(clear(eye,previous,margin))lastOpening=previous;
            else if(clear(eye,chest,margin))lastOpening=chest;
        }
        // On a grazing contact the two sides of a door frame can request
        // opposite lateral steps on adjacent frames. Attenuate a reversal
        // only when both its sweep and the resulting sightline are free.
        // Keep this small correction out of collision prediction.
        vec3 step=eye-lastEye;
        vec3 shown=eye;
        if(!lens.cut&&dt>0&&turn<.035f){
            float distance=glm::length(step);
            if(glm::dot(lastMotion,step)<-.25f*glm::length(lastMotion)*distance-.000045f){
                // A slow frame must not leave a large correction to undo.
                float cushion=std::min(.03f,1.72f*dt);
                shown-=step*std::min(.46f,cushion/distance);
            }
            if(shown!=eye&&(!clear(displayed,shown,.061f)||
               (!clear(shown,pivot,.021f)&&!clear(shown,previous,.021f))))shown=eye;
        }
        if(!lens.cut&&dt==0&&eye==lastEye)shown=displayed;
        if(lens.cut||dt>0)lastMotion=lens.cut?vec3(0):step;
        lastPivot=pivot;
        lastEye=eye;
        displayed=lens.view.eye=shown;
    }
    // A shoulder shift can leave the lens in a doorway while the
    // player is already turning past the jamb. Check the diagonal from
    // the future shoulder to the lens, independently of the shifted ray.
    float aroundPost(vec3 body,vec3 toEye,vec3 motion,float dt,float goal,float floor){
        float speed=glm::length(motion)/dt;
        float span=glm::length(toEye);
        if(speed<.04f||span<.9f)return goal;
        vec3 heading=motion/(speed*dt),ray=toEye/span;
        float limit=available(body,heading,std::min(1.52f,.54f*speed),.052f);
        for(float ahead:{.096f,.19f,.30f,.425f,.54f}){
            float step=std::min(limit,ahead*speed);
            float braking=std::max(0.f,step/speed-.098f)*5.48f;
            if(braking>=goal)break;
            vec3 from=body+heading*step;
            float clearance=available(from,ray,1.04f,.052f);
            if(clearance<1.04f){
                // The lens radius is smaller than a walking shoulder. A
                // slim probe may reach through a bookcase that stops the
                // player, briefly yanking a perfectly clear camera forward.
                vec2 point{from.x,from.z};
                if(!world.canStand(point,world.floorAt(point,floor)))break;
                goal=std::min(goal,clearance+braking);
            }
            if(step>=limit)break;
        }
        return goal;
    }
    // On foot a small parallel shift can clear the rim of a lamp without
    // pulling the lens in to the character's face. Keep yaw and the world
    // position of the actor unchanged. Try the same side over a short arc
    // of the walk, so steps near adjoining posts don't alternate shoulders.
    float frameStreet(vec3 pivot,vec3 right,vec3 dir,vec3 movement,
                      float distance,float radius,float dt,float room){
        if(dt<=0.f)return distance;
        float speed=glm::length(movement)/dt;
        if(slide==0&&(speed<.03f||arm<1.5f))return distance;
        vec3 mid=movement*(std::min(.145f,.4f/std::max(speed,.001f))/dt);
        auto span=[&](vec3 start,float clearance){
            clearance=available(start+mid,dir,clearance,radius);
            return available(start+2.f*mid,dir,clearance,radius);
        };
        float target=0;
        float center=span(pivot,std::min(room,distance));
        float brake=distance;
        if(center<distance-.36f&&arm>=1.5f){
            float best=center+.21f;
            for(float side:{-.12f,.12f,-.28f,.28f,-.40f,.40f}){
                float penalty=.57f*std::abs(side-slide);
                if(distance<=best+penalty)continue;
                vec3 shifted=pivot+right*side;
                float clear=available(shifted,dir,distance,radius);
                if(clear<1.75f||clear<=best+penalty)continue;
                clear=span(shifted,clear);
                if(clear>1.75f&&clear>best+penalty){
                    best=clear-penalty;
                    target=side;
                    brake=clear;
                }
            }
        }
        // Finish passing the obstacle before crossing to the other side.
        if(slide*target<0&&available(pivot+right*slide,dir,distance,radius)>=distance){
            target=slide;
            brake=distance;
        }
        if(target!=0)slideHold=.14f;
        else if(slideHold>0){
            slideHold-=dt*std::max(1.f,speed/1.8f);
            if(span(pivot+right*slide,distance)>.8f*center)target=slide;
        }
        // Slow the lateral change while easing in under a low overhang.
        float rate=target==0?1.06f:1.46f;
        if(brake>distance-.35f&&arm>brake+.025f)rate=.5f;
        float step=dt*rate;
        slide+=glm::clamp(target-slide,-step,step);
        if(std::abs(slide)<.0001f)slide=0;
        return brake;
    }
    // Keep both the lateral sweep and the diagonal view to the actor
    // clear. When returning past a parapet the parallel ray can graze
    // the parapet at the shoulder even though the lens clears it.
    float shiftBoom(vec3& pivot,vec3 right,vec3 dir,float radius,float distance,float center){
        vec3 side=slide<0?-right:right;
        float lateral=available(pivot,side,std::abs(slide),.04f);
        vec3 shift=side*lateral;
        float room=available(pivot+shift,dir,distance,radius);
        float base=std::min(center,distance);
        if(room<base){
            float tip=std::min(arm,base);
            if(available(pivot+dir*tip,side,lateral,radius)>=lateral&&
               available(pivot+shift+dir*tip,dir,base-tip,radius)>=base-tip)room=base;
        }
        vec3 sight=dir*room+shift;
        float reach=glm::length(sight);
        if(room<base-.34f||reach<.001f||available(pivot,sight/reach,reach,.035f)<reach){
            slide=slideHold=0;
            return center;
        }
        slide=std::copysign(lateral,slide);
        pivot+=shift;
        return room;
    }
};

mat4 Lens::projection(float aspect,float nearZ,float farZ)const{
    auto m=glm::perspective(glm::radians(view.fov),aspect,nearZ,farZ);
    m[2][1]=shift;
    return m;
}
CameraRig::CameraRig(const World& w):impl(std::make_unique<Impl>(w)){}
CameraRig::~CameraRig()=default;
Lens CameraRig::evaluate(const Camera& player,const Options& opt,float seconds,float aspect){
    auto& state=*impl;
    Lens lens;
    auto& cam=lens.view;
    cam=player;
    state.waterline(player);
    float dt=seconds-state.time;
    lens.relocated=state.time<0||dt<0||dt>.34f||state.relocation!=player.relocation||
                   glm::distance(state.previous,player.eye)>
                       (player.traverse.flying()?std::max(.99f,dt*27.f):.99f);
    lens.cut=lens.relocated||state.third!=player.following()||state.inspecting!=player.inspecting;
    state.inspecting=player.inspecting;
    state.relocation=player.relocation;
    dt=glm::clamp(dt,0.f,.1f);
    vec3 movement=player.eye-state.previous;
    state.time=seconds;state.previous=player.eye;state.third=player.following();
    // A change of tread is instantaneous for the soles, while the head
    // takes a short time to reach its new height. Leave ramps and other
    // continuous motion alone and never transfer the delay to a take-off.
    bool walking=!player.fly&&!player.tour&&!player.inspecting&&!player.boat.active()&&
                 !player.traverse.controlling()&&opt.detailDistance<=0;
    float heightLag=state.stepOffset;
    if(lens.cut||!state.walking||!walking||std::abs(movement.y)>.265f)heightLag=0;
    else if(dt>0){
        if(std::abs(movement.y)>.054f)heightLag-=movement.y;
        heightLag=glm::clamp(heightLag,-.244f,.244f)*expf(-17.f*dt);
        if(std::abs(heightLag)<.0001f)heightLag=0;
        movement.y+=heightLag-state.stepOffset;
    }
    state.walking=walking;
    // A short release keeps the retreat response continuous when a
    // collision cancels a held step or the walking key is released.
    if(lens.cut||!walking)state.travelWeight=0;
    else if(dt>0){
        float weight=glm::smoothstep(.01f,.38f,glm::length(movement)/dt);
        state.travelWeight=std::max(weight,state.travelWeight-3.f*dt);
    }
    state.stepOffset=heightLag;
    if(heightLag!=0&&!player.following()){
        vec3 direction=up(std::copysign(1.f,heightLag));
        cam.eye+=direction*state.available(cam.eye,direction,std::abs(heightLag),.085f);
    }
    if(player.inspecting&&player.following()){
        // Keep the walking eye and heading intact. Blend from a portrait
        // centred on the face down to a waist-high view of the full outfit.
        float blend=1.f-expf(-14.f*dt);
        float wanted=lens.cut?player.inspectDistance:glm::mix(state.orbitRange,player.inspectDistance,blend);
        float requested=lens.cut?player.inspectYaw:state.orbitYaw+(player.inspectYaw-state.inputYaw);
        state.inputYaw=player.inspectYaw;
        vec3 pivot;
        auto room=[&](float yaw,float pitch,float range){
            // The orbit also clears the original windowsills and stonework.
            float height=std::max(.896f,1.813f-.236f*range);
            pivot=player.feet()+up(height);
            cam.yaw=yaw;
            cam.pitch=std::min(pitch,glm::degrees(asinf(std::min(1.f,(height-.25f)/range))));
            return state.available(pivot,-cam.forward(),range,.13f);
        };
        float aim=requested,pitch=player.inspectPitch;
        float distance=room(aim,pitch,wanted);
        float clearance=std::max(.81f,state.arm-5.12f*dt);
        if(lens.cut){
            // Find a clear initial angle once. Never jump around a wall
            // while the user is rotating the camera.
            for(int i=1;i<=60&&distance<.94f*wanted;i++){
                float angle=requested+(i&1?1.f:-1.f)*6.f*((i+1)/2);
                float allowed=room(angle,pitch,wanted);
                if(allowed>distance+.001f){aim=angle;distance=allowed;}
            }
        }else if(distance<clearance){
            // A lower pivot at full length may enter a balustrade. Shorten
            // the requested motion to the last clear pose instead of placing
            // the lens inside the figure or searching across to the far side.
            float lo=0,hi=1;
            for(int i=0;i<8;i++){
                float k=(lo+hi)*.5f;
                if(room(glm::mix(state.orbitYaw,aim,k),glm::mix(state.orbitPitch,pitch,k),
                        glm::mix(state.orbitRange,wanted,k))>=clearance)lo=k;
                else hi=k;
            }
            aim=glm::mix(state.orbitYaw,aim,lo);
            pitch=glm::mix(state.orbitPitch,pitch,lo);
            wanted=glm::mix(state.orbitRange,wanted,lo);
        }
        state.orbitYaw=aim;
        state.orbitPitch=pitch;
        state.orbitRange=wanted;
        float goal=room(aim,pitch,wanted);
        // Widen the lens in a confined space to retain the framing.
        if(!lens.cut&&goal>state.arm)goal=glm::mix(state.arm,goal,blend);
        lens.arm=state.arm=goal;
        cam.fov=std::min(72.f,2.f*glm::degrees(atanf(tanf(glm::radians(15.f))*wanted/std::max(.1f,goal))));
        cam.eye=pivot-cam.forward()*lens.arm;
        // Aim at the new face height without lowering the physical lens into
        // rail caps, benches or a sill when the model is closely inspected.
        vec3 subject=pivot-up((pivot.y-player.feet().y)*(1.f-travelerScale));
        vec3 look=subject-cam.eye;
        cam.pitch=glm::degrees(atan2f(look.y,glm::length(vec2(look.x,look.z))));
        lens.actorOpacity=1;
        return lens;
    }
    if(player.following()&&opt.detailDistance>0){
        // The inspection lens can frame a single boot or the full figure.
        // This is never used by the user's first- or third-person controls.
        cam.fov=30.f;
        vec3 pivot=player.feet()+up(opt.detailHeight),dir=-cam.forward();
        lens.arm=state.available(pivot,dir,opt.detailDistance,.098f);
        cam.eye=pivot+dir*lens.arm;
        lens.actorOpacity=1;
        return lens;
    }
    if(player.following()){
        // Look and travel are independent. Orbit with the mouse while the
        // character keeps the heading of the last successful footstep.
        cam.pitch=glm::clamp(player.pitch-9.f,-73.f,34.f);
        // Let the lens finish the same motion when silk collapses on
        // contact. A hard field-of-view cut at landing looks like a jolt.
        float target=glm::smoothstep(0.f,1.f,player.traverse.wing);
        float response=target>state.spread?9.5f:6.2f;
        state.spread=glm::mix(state.spread,target,lens.cut?1.f:1.f-expf(-dt*response));
        float spread=state.spread<.0002f?0.f:state.spread;
        cam.fov=glm::clamp(player.fov-11.f+5.5f*spread,48.f,75.f);
        vec3 right=glm::normalize(glm::cross(cam.forward(),up(1)));
        const auto& boat=player.boat;
        if(boat.seated()){
            // The bridge may be between the stern and the camera. Ease the
            // whole boom below its soffit before either end crosses the lip.
            // Use the flat range, never the current (possibly shortened)
            // arm, so clearing a post cannot retrigger the same collision.
            float z=boat.center.y;
            float tail=z+cosf(glm::radians(cam.yaw))*player.followDistance;
            float requested=cam.pitch;
            float lowerBound=std::min(requested,0.f);
            for(float bridge:bridges){
                float distance=std::max({0.f,std::min(z,tail)-bridge,bridge-std::max(z,tail)})
                               -bridgeWidth(bridge);
                float reach=1.f-glm::smoothstep(.62f,4.86f,distance);
                float headroom=bridge<0?.33f:bridge>0?.57f:1.014f;
                float angle=-glm::degrees(asinf(headroom/player.followDistance));
                lowerBound=std::max(lowerBound,glm::mix(std::min(requested,0.f),std::max(std::min(requested,0.f),angle),reach));
            }
            float high=glm::degrees(asinf(.204f/player.followDistance));
            cam.pitch=glm::mix(requested,glm::clamp(requested,lowerBound,high),boat.weight);
        }
        // A swimmer's soles are well below the water. Follow a point
        // above the head instead of the moving stroke or the river bed.
        // Use the actual height on both sides of a grab or a dock step.
        constexpr float followHeight=1.24f;
        vec3 pivot=player.feet()+up(followHeight+.16f*spread+state.stepOffset);
        float range=player.followDistance+spread*1.94f;
        float water=0;
        float shoulderSide=.073f*(1.f-boat.weight);
        if(!boat.active()&&player.feet().y<0.f){
            water=glm::smoothstep(.03f,.75f,-player.feet().y);
            float knee=std::max(0.f,1.f-std::abs(pivot.y-.59f)/.18f);
            pivot.y=std::max(pivot.y,.59f)+.045f*knee*knee;
            // Keep the shoulder off protruding coping stones. Ease the
            // correction away as the climber steps up onto the quay.
            constexpr float bankLine=bank-.375f;
            float weight=1.f-glm::smoothstep(1.015f,followHeight,pivot.y);
            pivot.x=glm::mix(pivot.x,glm::clamp(pivot.x,-bankLine,bankLine),weight);
            // Pass moored hulls on the open-water side. Keep the
            // direction of view entirely under the player's control.
            float bankSide=glm::clamp(player.eye.x/1.45f,-1.f,1.f);
            shoulderSide=glm::mix(shoulderSide,-.155f*right.x*bankSide,water);
            vec3 aft=glm::normalize(glm::cross(right,up(1))+right*shoulderSide);
            cam.pitch=glm::mix(cam.pitch,state.riverPitch(pivot,aft,cam.pitch,range),water);
        }
        // Predict from the actual aim point. The swimmer's feet can
        // continue sinking after the camera has reached its waterline.
        if(!lens.cut&&water>0.f)movement.y=pivot.y-state.lastPivotY;
        state.lastPivotY=pivot.y;
        vec3 dir=glm::normalize(-cam.forward()+right*shoulderSide);
        // Keep aiming with the current input, but do not swing the boom
        // back and forth when a stick straddles one quantisation boundary.
        vec3 change=dir-state.rawDir;
        if(!lens.cut&&dt==0&&dir==state.rawDir)dir=state.previousDir;
        else{
            state.rawDir=dir;
            if(!lens.cut&&glm::dot(change,change)<.000025f&&glm::dot(change,state.lastTurn)<0.f)
                dir=glm::normalize(dir-.5f*change);
            state.lastTurn=lens.cut?vec3{}:change;
        }
        float radius=glm::clamp(.075f*tanf(glm::radians(cam.fov)*.5f)*std::sqrt(1+aspect*aspect)+.04f,.13f,.19f);
        bool outward=player.traverse.climbing()&&glm::dot(player.traverse.normal,dir)>.2f;
        float room=state.sightline(pivot,dir,std::max(range,followMax),radius,outward);
        bool confined=boat.seated()||water>.04f||player.traverse.climbing()||state.world.place(player.feet())!=nullptr;
        float brake=range;
        vec3 body=pivot;
        if(lens.cut||confined||player.traverse.active()||player.traverse.perched||spread>.002f)
            state.slide=state.slideHold=0;
        else{
            brake=state.frameStreet(pivot,right,dir,movement,player.followDistance,radius,dt,room);
            if(state.slide!=0)
                room=state.shiftBoom(pivot,right,dir,radius,player.followDistance,room);
        }
        float goal=std::min(room,brake);
        bool approaching=brake<range;
        if(!lens.cut&&dt>0){
            // On an elevated turn, a diagonal line of sight can run into
            // a post before the pivot does. Probe the arc of the boom and
            // begin braking at a bounded speed before reaching the obstruction.
            vec3 delta=dir-state.previousDir;
            // Avoid casting a long forecast from a nearly stationary ray.
            if(glm::dot(delta,delta)<.000001f)delta={};
            float moveRate=glm::length(movement)/dt,turnRate=glm::length(delta)/dt;
            if(!boat.active()&&!player.traverse.active()&&water<=0&&moveRate>.04f&&state.arm>.9f){
                float edge=state.aroundPost(body,pivot-body+dir*goal,movement,dt,goal,player.feet().y);
                if(edge<goal){approaching|=edge+.065f<goal;goal=edge;}
            }
            // The sidestep already sampled the straight part of the route.
            if((moveRate+turnRate)>.03f&&(state.slide==0||turnRate>.02f)){
                // The lens overtakes the player when banking or falling
                // past a lower bridge. Sample the swept path far enough
                // ahead to decelerate before the wing reaches a post.
                bool aerial=player.traverse.flying();
                int probes=confined?7:aerial?5:1;
                for(int i=0;i<probes;i++){
                    float ahead=confined?.077f*(i+1):aerial?.058f*(i+1):.091f;
                    vec3 travel=movement*(std::min(confined||aerial?ahead:.125f,
                        (boat.seated()?2.26f:confined?.96f:aerial?2.6f:.48f)/std::max(moveRate,.001f))/dt);
                    if(aerial&&player.traverse.phase==Traverse::Air)
                        travel.y-=std::min(.48f,6.8f*ahead*ahead);
                    vec3 turn=delta*(std::min(ahead,
                        (confined?.84f:aerial?.54f:.225f)/std::max(turnRate,.001f))/dt);
                    // A prediction on the other side of a wall would make a
                    // clear rear view collapse just as the hands reach it.
                    float span=glm::length(travel);
                    // While climbing vertically, check above a projecting
                    // tread before the shoulder reaches it. The real boom
                    // is still tested at the current position.
                    bool climbing=player.traverse.climbing();
                    bool rising=climbing&&glm::length(vec2(travel.x,travel.z))<=.05f;
                    if(span>.003f&&!boat.seated()&&!rising){
                        float probe=confined&&!player.traverse.active()&&water<=0?.039f:radius+.018f;
                        if(climbing)probe=.015f;
                        travel*=state.available(pivot,travel/span,span,probe)/span;
                    }
                    if(water>0.f)travel.y=std::max(travel.y,.59f-pivot.y);
                    float roomAhead=state.sightline(pivot+travel,glm::normalize(dir+turn),goal,radius,outward);
                    float braking=confined?std::max(0.f,ahead-.138f)*3.41f:
                                  aerial?std::max(0.f,ahead-.08f)*4.8f:0.f;
                    float next=roomAhead+braking;
                    if(next<goal){
                        approaching|=next+.065f<goal;
                        goal=confined||aerial?next:glm::mix(goal,next,.81f);
                    }
                }
            }
        }
        float turn=glm::length(dir-state.previousDir);
        state.previousDir=dir;
        // Retract immediately at a real wall, ease manual zoom in both
        // directions, and wait briefly before easing away from a post.
        if(lens.cut){state.arm=goal;state.settle=0;}
        // Multiple temporal samples can share one simulation timestamp.
        // Do not complete an in-flight zoom on a zero-duration frame.
        else if(dt==0)state.arm=std::min(state.arm,room);
        else if(goal<state.arm){
            if(room<state.arm-.045f||approaching)state.settle=.062f;
            float rate=approaching?19.f:12.f;
            float amount=(state.arm-goal)*(1.f-expf(-dt*rate));
            if(confined||state.slide!=0||spread>0||player.traverse.flying())
                amount=std::min(amount,(player.traverse.climbing()?6.25f:5.45f)*dt);
            state.arm=std::min(room,state.arm-amount);
        }else if(state.settle>0){
            if(room<=state.arm+.008f&&turn<.006f)state.settle=.062f;
            else state.settle=std::max(0.f,state.settle-dt);
        }
        else{
            float amount=(goal-state.arm)*(1.f-expf(-dt*7.8f));
            float extension=confined?3.72f:6.4f;
            state.arm+=std::min(amount,extension*dt);
        }
        float confinedWeight=confined?1.f-water:0.f;
        state.shoulder=glm::mix(state.shoulder,confinedWeight,lens.cut?1.f:1.f-expf(-dt*9.f));
        lens.arm=state.arm;
        float tight=1.f-glm::smoothstep(.3f,1.42f+.24f*state.shoulder,state.arm);
        float extraReach=0;
        if(tight>0.f){
            // In a stair turn look past the shoulder from just above the
            // head. Sweep the shoulder and the whole arm together.
            float close=walking&&!player.traverse.perched?1.f-glm::smoothstep(.41f,.89f,state.arm):0.f;
            float lead=glm::mix(.71f*close,1.f,state.shoulder)*tight;
            float lift=tight*(eyeHeight-followHeight)*(1.f-water)+lead*.053f;
            vec2 wanted(.216f*lead,lift);
            if(!lens.cut){
                // Ease back to the shoulder after a low beam has passed.
                vec2 delta=wanted-state.offset;
                float len=glm::length(delta);
                if(len>dt*1.62f)wanted=state.offset+delta*(1.62f*dt/len);
            }
            // Integrate the requested offset. A clipped result depends on
            // both the local beam shape and the length of this frame's probe.
            // Feeding it back creates a limit cycle even with no input.
            state.offset=wanted;
            vec3 offset=up(wanted.y)+right*wanted.x;
            float length=glm::length(offset);
            if(length>.0001f){
                // Only the line from the shoulder to its aim point needs to
                // clear the sill. The lens itself keeps the full clearance.
                // At zero arm length the eye is already protected by
                // the walker's clearance. Allow a narrow path to it
                // instead of dropping to chest height at a door frame.
                float neck=glm::mix(.016f,.045f,glm::smoothstep(0.f,.22f,lens.arm));
                float maxK=state.available(pivot,offset/length,length,neck)/length;
                // Keep the arm length already cleared by the base pivot.
                // A lintel trims the shoulder offset instead of shortening
                // the arm, which would lift the camera further next frame.
                auto limit=[&](float k){
                    return state.available(pivot+k*offset,dir,lens.arm,radius);
                };
                float span=limit(maxK);
                if(span<lens.arm){
                    // On a shallow diagonal a few cm of clearance at the
                    // tip can cost the whole shoulder lift. Trade the two
                    // continuously, without feeding the result back into
                    // next frame's arm length.
                    float lo=0,best=lens.arm;
                    for(int i=0;i<7;i++){
                        float k=.5f*(lo+maxK);
                        float d=limit(k);
                        if(lens.arm-d<=length*(1.f-k)){lo=k;best=d;}
                        else maxK=k;
                    }
                    maxK=lo;
                    lens.arm=best;
                }
                // The top of a stair can uncover the whole shoulder in
                // one frame. Limit the release independently of the boom.
                if(!lens.cut&&maxK*length>state.appliedLift+dt*2.25f){
                    maxK=(state.appliedLift+dt*2.25f)/length;
                    lens.arm=std::min(lens.arm,limit(maxK));
                }
                state.appliedLift=maxK*length;
                pivot+=offset*maxK;
                // Re-test the lifted shoulder. A post that clipped the
                // original arm may now lie entirely below the boom.
                if(close>0&&state.appliedLift>.064f){
                    float reach=state.available(pivot,dir,1.08f,radius);
                    if(reach>lens.arm+.01f&&state.clear(body,pivot+dir*reach,.037f)){
                        extraReach=close*glm::smoothstep(.064f,.278f,state.appliedLift)*(reach-lens.arm);
                    }
                }
            }
        }else{
            state.offset=vec2(0);
            state.appliedLift=0;
        }
        state.shoulderReach=lens.cut?extraReach:std::min(extraReach,state.shoulderReach+dt*2.7f);
        lens.arm+=state.shoulderReach;
        state.easeCorner(lens,pivot,dir,right,movement,turn,radius,dt);
        float aim=state.shoulder*(1.f-glm::smoothstep(.3f,1.42f+.24f*state.shoulder,lens.arm));
        // A raised walk can pin the camera against the foot of a hill.
        // Keep the physical boom and the player's direction intact. Only
        // frame downwards when the player is already looking at the ground.
        float relief=0,full=std::min(2.33f,range);
        if(walking&&!confined&&!player.traverse.perched&&cam.pitch<-9.f&&lens.arm<full){
            auto foot=player.feet();
            if(std::abs(state.world.terrainAt({foot.x,foot.z})-foot.y)<.046f){
                relief=glm::smoothstep(9.f,21.f,-cam.pitch)*
                       (1.f-glm::smoothstep(1.05f,full,lens.arm))*glm::smoothstep(.31f,.71f,lens.arm);
            }
        }
        state.terrainFrame=lens.cut?relief:state.terrainFrame+glm::clamp(relief-state.terrainFrame,-2.65f*dt,3.10f*dt);
        state.widen=lens.cut?aim:state.widen+glm::clamp(aim-state.widen,-5.f*dt,5.f*dt);
        float extra=glm::clamp(70.f-cam.fov,7.12f,20.f);
        cam.fov+=std::max(7.12f*state.widen,extra*state.terrainFrame);
        cam.pitch-=14.5f*state.terrainFrame*glm::smoothstep(-1.f,12.f,-cam.pitch)*(1.f-glm::smoothstep(21.f,55.f,-cam.pitch));
        lens.actorOpacity=state.opacity(lens,player,right,room,dt,glm::dot(movement,dir));
        // The height constraint applies to the boom, not the player's
        // ability to look at a bridge name or a rooftop while afloat.
        if(boat.seated()||water>0){
            float requested=glm::clamp(player.pitch-9.f,-73.f,34.f);
            cam.pitch+=glm::clamp(requested-cam.pitch,-10.f,26.f)*std::max(boat.weight,water);
        }
    }
    // A mild long lens and vertical shift organize the ink layers, retaining
    // a real projective frustum for walking, depth tests and planar reflections.
    float ink=opt.style==2?opt.art[2].depth:0.f,photo=opt.style==0?1.f:0.f;
    bool changed=ink!=state.inkGoal||photo!=state.photoGoal;
    state.inkGoal=ink;state.photoGoal=photo;
    float transition=lens.cut||(dt==0&&changed)?1.f:1.f-expf(-dt*10.f);
    state.ink=glm::mix(state.ink,ink,transition);
    state.photo=glm::mix(state.photo,photo,transition);
    cam.fov=std::max(45.f,cam.fov-7.f*state.ink);
    float pitch=cam.pitch;
    float correction=(.57f*state.ink+.18f*state.photo)*
                     (1-glm::smoothstep(16.f,42.f,std::abs(pitch)));
    cam.pitch*=1-correction;
    lens.shift=tanf(glm::radians(pitch-cam.pitch))/tanf(glm::radians(cam.fov)*.5f);
    return lens;
}
}
