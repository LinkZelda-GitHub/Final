#include "camera_rig.hpp"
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
    mutable unsigned tested=0;
    float limit(vec3 start,vec3 direction,float radius,float length)const{
        vec3 o=axes*(start-center),d=axes*direction;
        vec3 h=half+vec3(radius);
        constexpr float skin=.025f;
        float first=0,last=length+skin;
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
        // A small intersecting edge at the pivot must not pin the camera
        // to the player's face when the camera is travelling away from it.
        if(first<.001f&&last<.25f)return length;
        return glm::clamp(first-skin,0.f,length);
    }
};
bool nonSolid(Surface s){
    return s==Leaves||s==Blossom||s==Willow||s==Foliage||s==Petal||s==Grass||
           s==Sign||s==WaterPlant||s==Hill||s==Hillside||s==Pine||s==Glow||s==SilkFringe;
}
}

struct CameraRig::Impl {
    static constexpr int sizeX=38,sizeZ=70;
    std::array<std::vector<int>,sizeX*sizeZ> grid;
    std::vector<Collider> objects;
    const World& world;
    unsigned serial=0,relocation=0;
    vec3 previous{},previousDir{};
    float time=-1,arm=0,settle=0,ink=0,photo=0,shoulder=0;
    vec2 offset{};
    float slide=0,slideHold=0;
    bool third=false,inspecting=false;
    float orbitYaw=0,inputYaw=0,orbitPitch=0,orbitRange=portraitDefault;
    static int col(float x){return std::clamp(int(floorf(x*.5f))+sizeX/2,0,sizeX-1);}
    static int row(float z){return std::clamp(int(floorf(z*.5f))+sizeZ/2,0,sizeZ-1);}
    void add(vec3 c,vec3 h,glm::mat3 basis){
        vec3 r=glm::abs(basis[0])*h.x+glm::abs(basis[1])*h.y+glm::abs(basis[2])*h.z;
        if(std::abs(c.x)-r.x>37||std::abs(c.z)-r.z>69||c.y-r.y>32||c.y+r.y<.08f)return;
        int i=int(objects.size());
        objects.push_back({c,h,glm::transpose(basis)});
        for(int z=row(c.z-r.z);z<=row(c.z+r.z);z++)
            for(int x=col(c.x-r.x);x<=col(c.x+r.x);x++)grid[z*sizeX+x].push_back(i);
    }
    Impl(const World& world):world(world){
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
                if(nonSolid(Surface(int(v.tint.w+.5f)%100)))continue;
                vec3 a=v.p,b=mesh.v[mesh.idx[i+1]].p,c=mesh.v[mesh.idx[i+2]].p;
                vec3 n=glm::cross(b-a,c-a);
                if(glm::length(n)<.018f)continue;
                vec3 u=glm::normalize(b-a);n=glm::normalize(n);
                glm::mat3 basis(u,glm::cross(n,u),n);
                vec3 l=glm::transpose(basis)*(b-a),r=glm::transpose(basis)*(c-a);
                vec3 lo=glm::min(vec3(0),glm::min(l,r)),hi=glm::max(vec3(0),glm::max(l,r));
                add(a+basis*((lo+hi)*.5f),(hi-lo)*.5f,basis);
            }
        }
    }
    float available(vec3 pivot,vec3 dir,float distance,float radius){
        if(++serial==0){for(auto& obj:objects)obj.tested=0;++serial;}
        vec3 end=pivot+dir*distance;
        vec3 lo=glm::min(pivot,end)-(radius+.025f),hi=glm::max(pivot,end)+(radius+.025f);
        for(int z=row(lo.z);z<=row(hi.z);z++)for(int x=col(lo.x);x<=col(hi.x);x++){
            for(int index:grid[z*sizeX+x]){
                auto& obj=objects[index];
                if(obj.tested==serial)continue;
                obj.tested=serial;
                distance=obj.limit(pivot,dir,radius,distance);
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
        if(dir.y<-.001f)distance=std::min(distance,(pivot.y-.29f)/-dir.y);
        return distance;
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
    float dt=seconds-state.time;
    lens.relocated=state.time<0||dt<0||dt>.34f||state.relocation!=player.relocation||
                   glm::distance(state.previous,player.eye)>.99f;
    lens.cut=lens.relocated||state.third!=player.following()||state.inspecting!=player.inspecting;
    state.inspecting=player.inspecting;
    state.relocation=player.relocation;
    dt=glm::clamp(dt,0.f,.1f);
    vec3 movement=player.eye-state.previous;
    state.time=seconds;state.previous=player.eye;state.third=player.following();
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
        cam.fov=glm::clamp(player.fov-11.f,48.f,75.f);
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
        vec3 dir=glm::normalize(-cam.forward()+right*(.073f*(1.f-boat.weight)));
        // Aim above the new shoulder line. Preserving a little height lets the
        // lens see past balusters and merchants' baskets in a narrow street.
        constexpr float followHeight=1.24f;
        vec3 pivot=player.feet()+up(followHeight);
        float radius=glm::clamp(.075f*tanf(glm::radians(cam.fov)*.5f)*std::sqrt(1+aspect*aspect)+.04f,.13f,.19f);
        float room=state.available(pivot,dir,followMax,radius);
        bool confined=boat.seated()||state.world.place(player.feet())!=nullptr;
        float brake=player.followDistance;
        if(lens.cut||confined)state.slide=state.slideHold=0;
        else{
            brake=state.frameStreet(pivot,right,dir,movement,player.followDistance,radius,dt,room);
            if(state.slide!=0)
                room=state.shiftBoom(pivot,right,dir,radius,player.followDistance,room);
        }
        float goal=std::min(room,brake);
        bool approaching=brake<player.followDistance;
        if(!lens.cut&&dt>0){
            // On an elevated turn, a diagonal line of sight can run into
            // a post before the pivot does. Probe the arc of the boom and
            // begin braking at a bounded speed before reaching the obstruction.
            vec3 delta=dir-state.previousDir;
            float moveRate=glm::length(movement)/dt,turnRate=glm::length(delta)/dt;
            // The sidestep already sampled the straight part of the route.
            if((moveRate+turnRate)>.03f&&(state.slide==0||turnRate>.02f)){
                int probes=confined?7:1;
                for(int i=0;i<probes;i++){
                    float ahead=confined?.077f*(i+1):.091f;
                    vec3 travel=movement*(std::min(confined?ahead:.125f,
                        (boat.seated()?2.26f:confined?.96f:.48f)/std::max(moveRate,.001f))/dt);
                    vec3 turn=delta*(std::min(ahead,
                        (confined?.84f:.225f)/std::max(turnRate,.001f))/dt);
                    float roomAhead=state.available(pivot+travel,glm::normalize(dir+turn),goal,radius);
                    float braking=confined?std::max(0.f,ahead-.138f)*3.41f:0.f;
                    float next=roomAhead+braking;
                    if(next<goal){
                        approaching|=next+.065f<goal;
                        goal=confined?next:glm::mix(goal,next,.81f);
                    }
                }
            }
        }
        state.previousDir=dir;
        // Retract immediately at a real wall, ease manual zoom in both
        // directions, and wait briefly before easing away from a post.
        if(lens.cut||dt==0){state.arm=goal;state.settle=0;}
        else if(goal<state.arm){
            if(room<state.arm-.045f||approaching)state.settle=.062f;
            float rate=approaching?19.f:12.f;
            float amount=(state.arm-goal)*(1.f-expf(-dt*rate));
            if(confined||state.slide!=0)amount=std::min(amount,5.45f*dt);
            state.arm=std::min(room,state.arm-amount);
        }else if(state.settle>0)state.settle-=dt;
        else{
            float amount=(goal-state.arm)*(1.f-expf(-dt*7.8f));
            state.arm+=confined?std::min(amount,3.72f*dt):amount;
        }
        float confinedWeight=confined?1.f:0.f;
        state.shoulder=glm::mix(state.shoulder,confinedWeight,lens.cut?1.f:1.f-expf(-dt*9.f));
        lens.arm=state.arm;
        float tight=1.f-glm::smoothstep(.3f,1.42f+.24f*state.shoulder,state.arm);
        if(tight>0.f){
            // In a stair turn look past the shoulder from just above the
            // head. Sweep the shoulder and the whole arm together.
            float lead=state.shoulder*tight;
            float lift=tight*(eyeHeight-followHeight)+lead*.053f;
            vec2 wanted(.198f*travelerScale*lead,lift);
            if(!lens.cut&&dt>0){
                // Ease back to the shoulder after a low beam has passed.
                vec2 delta=wanted-state.offset;
                float len=glm::length(delta);
                if(len>dt*1.62f)wanted=state.offset+delta*(1.62f*dt/len);
            }
            vec3 offset=up(wanted.y)+right*wanted.x;
            float length=glm::length(offset);
            if(length>.0001f){
                float maxK=state.available(pivot,offset/length,length,radius)/length;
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
                wanted*=maxK;
                pivot+=offset*maxK;
            }
            state.offset=wanted;
            cam.fov+=7.12f*lead;
        }else state.offset=vec2(0);
        float overhead=state.shoulder*glm::smoothstep(1.48f*travelerScale,1.775f*travelerScale,pivot.y+dir.y*lens.arm-player.feet().y);
        lens.actorOpacity=glm::smoothstep(.66f-.483f*overhead,1.08f-.767f*overhead,lens.arm/travelerScale);
        cam.eye=pivot+dir*lens.arm;
        // The height constraint applies to the boom, not the player's
        // ability to look at a bridge name or a rooftop while afloat.
        if(boat.seated()){
            float requested=glm::clamp(player.pitch-9.f,-73.f,34.f);
            cam.pitch+=glm::clamp(requested-cam.pitch,-10.f,26.f)*boat.weight;
        }
    }
    // A mild long lens and vertical shift organize the ink layers, retaining
    // a real projective frustum for walking, depth tests and planar reflections.
    float transition=lens.cut||dt==0?1.f:1.f-expf(-dt*10.f);
    state.ink=glm::mix(state.ink,opt.style==2?opt.art[2].depth:0.f,transition);
    state.photo=glm::mix(state.photo,opt.style==0?1.f:0.f,transition);
    cam.fov=std::max(45.f,cam.fov-7.f*state.ink);
    float pitch=cam.pitch;
    float correction=(.57f*state.ink+.18f*state.photo)*
                     (1-glm::smoothstep(16.f,42.f,std::abs(pitch)));
    cam.pitch*=1-correction;
    lens.shift=tanf(glm::radians(pitch-cam.pitch))/tanf(glm::radians(cam.fov)*.5f);
    return lens;
}
}
