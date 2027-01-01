// Between the stone corner and the curved stem of a moored boat the
// narrowest clearance is about 16.4 cm per side. Keep the stance from
// the last dry tread and open it gradually as the gravel falls away.
constexpr float entryRadius=.158f;
float wadingRadius(const Canoe& boat,vec2 p,float depth){
    if(depth>=.225f||!atWaterStair(p,.44f)||canoeTop(boat,p,.27f)<0.f)return bodyRadius;
    return glm::mix(entryRadius,bodyRadius,glm::smoothstep(.068f,.225f,depth));
}
// Keep the tangent of an oblique approach and only as much inward
// motion as fits in the gap. A head-on push must still stop at the hull.
bool slideHull(const Canoe& boat,vec2 p,vec2 step,float radius,vec2& slide){
    vec2 gap{};
    if(canoeTop(boat,p+step,radius)<0.f||
       canoeTop(boat,p,radius+glm::length(step),&gap)<0.f)return false;
    float distance=glm::length(gap);
    if(distance<.00001f)return false;
    vec2 normal=gap/distance;
    float into=glm::dot(normal,step);
    vec2 tangent=step-normal*into;
    if(into>=0||glm::dot(tangent,tangent)<.013f*glm::dot(step,step))return false;
    slide=tangent-normal*std::min(-into,std::max(0.f,distance-radius-.00005f));
    return true;
}
// Entry, buoyancy, strokes and the climb back onto a quay. The height
// query includes the channel under each bridge. No spawn location, nearest
// path or camera cut is involved in a change of locomotion.
void waterContact(Camera& c,vec2 p,float level,float immersion){
    auto& t=c.traverse;
    t.spring=false;
    t.waterLevel=level;
    t.waterDepth=std::max(0.f,level-waterBed(p));
    t.immersion=glm::clamp(immersion,.002f,std::max(.002f,t.waterDepth));
    t.swimBlend=glm::smoothstep(.68f,1.26f,t.immersion);
    position(c,at(p,level-t.immersion));
}
// At the waterline the shoulders have finite width even when a boot
// has missed the curved lip of the canoe. Resolve this *local* contact
// along the shortest free normal. Never cross a pier or the hull.
void clearHull(Camera& c,const World& w,vec3& foot,float radius,float dt){
    vec2 p=flat(foot);
    vec2 gap;
    if(canoeTop(c.boat,p,radius,&gap)<-1.f)return;
    float best=radius*1.58f;
    vec2 normal{};
    float distance=glm::length(gap);
    if(distance>.0001f){
        vec2 dir=gap/distance;
        float push=radius+.0003f-distance;
        if(waterClear(w,c.boat,p+dir*push,radius)){
            best=push;
            normal=dir;
        }
    }
    // Only search for an alternative exit if stone blocks the normal
    // or the viewpoint was released right above the middle of the boat.
    if(normal==vec2{})for(int i=0;i<16;i++){
        vec2 dir=facing(22.5f*i);
        if(glm::dot(p-c.boat.center,dir)<0||canoeTop(c.boat,p+dir*best,radius)>-1.f)continue;
        float lo=0,hi=best;
        for(int j=0;j<10;j++){
            float d=(lo+hi)*.5f;
            if(canoeTop(c.boat,p+dir*d,radius)>-1.f)lo=d;
            else hi=d;
        }
        if(!waterClear(w,c.boat,p+dir*hi,radius))continue;
        best=hi;
        normal=dir;
    }
    if(normal==vec2{})return;
    // Only the soles are near the gunwale on the first wet frame.
    // Keep them clear immediately. Allow the shoulder margin to grow
    // continuously as the torso descends, even if the nearest free
    // direction changes at the corner of a stone landing.
    float step=std::min(best,dt*3.78f);
    if(step<best&&canoeTop(c.boat,p+normal*step,canoeSole)>-1.f){
        float hi=best;
        for(int i=0;i<9;i++){
            float mid=(step+hi)*.5f;
            if(canoeTop(c.boat,p+normal*mid,canoeSole)>-1.f)step=mid;
            else hi=mid;
        }
        step=hi;
    }
    foot+=at(normal*step);
    auto& v=c.traverse.velocity;
    v-=at(normal)*std::min(0.f,glm::dot(normal,flat(v)));
}
void splashDown(Camera& c,vec3 foot,float level,TravelEvent& report){
    auto& t=c.traverse;
    vec2 p=flat(foot);
    float speed=std::max(0.f,-t.velocity.y);
    float depth=level-waterBed(p);
    switchTo(t,depth>=swimStart?Traverse::Swim:Traverse::Walk);
    t.perched=false;
    t.surface=-1;
    t.autoView=t.manualView=false;
    t.wing=t.bank=t.turnRate=t.pitchTrim=t.altitude=t.glideMeters=0;
    t.cycle=t.stroke=t.burst=t.launch=0;
    t.impact=glm::smoothstep(1.4f,14.f,speed);
    t.splash=at(p,level);
    t.spray=speed>1.4f?1.f:0.f;
    t.rest=.13f;t.cooldown=.19f;t.delay=.084f;t.reroute=0;
    // Water absorbs vertical momentum. Continue from the actual crossing
    // point instead of dropping the eye by a whole body height in one frame.
    t.velocity=at(flat(t.velocity)*.59f,-std::min(6.1f,speed*.52f));
    waterContact(c,p,level,level-foot.y);
    if(speed>1.4f)report=TravelEvent::Water;
}
void swim(Camera& c,const World& w,TraverseInput in,float dt,TravelEvent& report){
    auto& t=c.traverse;
    vec2 p=flat(c.eye);
    bool pond=inPond(p);
    const float r=pond?bodyRadius:wadingRadius(c.boat,p,t.waterDepth);
    if(!pond&&canoeTop(c.boat,p,r)>-1.f){
        auto foot=c.feet();
        clearHull(c,w,foot,r,dt);
        p=flat(foot);
    }
    if(in.cruise)t.autoUp=!t.autoUp;
    if(glm::length(in.axis)>.035f)t.autoUp=false;
    if(t.autoUp)in.axis.y=1;
    vec2 aim=inputDir(c,in.axis);
    bool swimming=t.swimming();
    bool moving=glm::length(aim)>.027f;
    bool urge=swimming&&moving&&in.sprint&&!in.precise&&!t.exhausted;
    if(in.leap&&t.cooldown<=0){
        if(!swimming&&t.immersion<.9f){
            takeOff(c,in.axis,false);
            t.velocity*=.88f;
            return;
        }
        if(t.stamina>=.145f&&!t.exhausted){
            t.burst=.71f;
            t.cooldown=.82f;
            t.stamina-=.145f;
            t.rest=.46f;
            t.takeoff=moving?glm::normalize(aim):facing(c.yaw);
        }else report=TravelEvent::Tired;
    }
    t.burst=std::max(0.f,t.burst-dt);
    t.stroke=t.burst/.71f;
    t.impact=std::max(0.f,t.impact-dt*1.53f);
    float pace=in.precise?.85f:urge?2.42f:t.exhausted?1.02f:1.62f;
    float walk=glm::mix(in.sprint?2.30f:1.81f,1.30f,glm::smoothstep(.22f,1.08f,t.waterDepth));
    vec2 wanted=aim*glm::mix(in.precise?.69f:walk,pace,t.swimBlend);
    if(t.burst>0){
        float impulse=glm::smoothstep(.0f,.77f,t.stroke);
        vec2 thrust=moving?glm::mix(t.takeoff,aim,.46f):t.takeoff;
        wanted=glm::mix(wanted,thrust*3.72f,impulse);
    }
    if(!pond&&glm::dot(wanted,wanted)>.001f){
        // The swimmer shortens a stroke on a shelf before changing to a
        // planted gait. Cap the vertical rate, never the camera position.
        auto bed=[&](vec2 x){return std::max(-floatDepth,std::min(0.f,waterBed(x)));};
        vec2 direction=glm::normalize(wanted);
        float pitch=std::abs(bed(p+direction*.19f)-bed(p))/.19f;
        float rise=std::max(.01f,pitch*glm::length(wanted));
        wanted*=std::min(1.f,1.74f/rise);
    }
    vec2 v=flat(t.velocity);
    float response=glm::mix(moving?12.8f:19.4f,t.burst>0?9.2f:5.8f,t.swimBlend);
    v=glm::mix(v,wanted,1.f-std::exp(-dt*response));
    if(!moving&&t.stroke==0&&glm::length(v)<.016f)v={};
    // A disc for the head and chest. Test the shallowest point at bridge
    // arches too. A narrow passage allows movement parallel to the hull.
    const float feet=t.waterLevel-t.immersion;
    auto clear=[&](vec2 at,float radius){return waterClear(w,c.boat,at,radius,feet);};
    vec2 q=p+v*dt;
    if(!clear(q,r)){
        vec2 move=v*dt;
        bool moved=false;
        vec2 slide{};
        if(!pond&&slideHull(c.boat,p,move,r,slide)&&clear(p+slide,r)){
            q=p+slide;
            v=slide/dt;
            moved=true;
        }
        if(!moved)for(int i:{0,1}){
            int k=std::abs(move.x)>std::abs(move.y)?i:1-i;
            if(std::abs(move[k])<.000001f)continue;
            vec2 test=p;test[k]+=move[k];
            if(clear(test,r)){
                q=test;v[1-k]=0;moved=true;break;
            }
        }
        if(!moved){
            // At impact a toe can start a few millimetres closer to a
            // curved gunwale than the swimming radius. Permit a retreat,
            // never a step deeper into it, and never snap across a hull.
            bool retreat=false;
            if(glm::length(v)>.003f&&!clear(p,r)){
                float lo=0,hi=r;
                for(int i=0;i<11;i++){
                    float mid=(lo+hi)*.5f;
                    if(clear(p,mid))lo=mid;else hi=mid;
                }
                if(clear(q,std::max(.00001f,lo))){
                    vec2 direction=glm::normalize(v);
                    retreat=clear(q,hi)||
                            clear(p+direction*.16f,r);
                }
            }
            if(!retreat){q=p;v={};}
        }
    }
    float speed=glm::length(v);
    if(speed>.08f){
        float turn=limitAngle(heading(v)-c.bodyYaw);
        float rate=glm::mix(329.f,204.f,t.swimBlend);
        c.bodyYaw+=glm::clamp(turn*(1-std::exp(-dt*9.4f)),-rate*dt,rate*dt);
    }
    if(!pond&&dockFloor(q)>=0){
        float floor=dockFloor(q);
        position(c,at(q,floor));
        t.velocity=at(v);
        touchDown(c,w,c.feet(),{floor,true});
        t.perched=true;
        return;
    }
    float depth=t.waterLevel-waterBed(q);
    float target=std::min(depth,floatDepth);
    // A critically damped immersion after entry. Trim to the real bed at
    // every substep, with no wave- or stroke-driven motion of the camera.
    float y=t.immersion;
    float vy=-t.velocity.y;
    // A slow slip or releasing a grip can put the boots over the deep
    // channel without a visible splash. Integrate the entry independently
    // of droplets. A continuous tread still follows the real bed exactly.
    if(y<target-.001f&&(vy>.001f||target-y>.047f)){
        constexpr float rate=8.4f;
        float a=y-target,b=vy+rate*a;
        float decay=std::exp(-rate*dt);
        y=std::min(target,target+(a+b*dt)*decay);
        vy=(vy-rate*b*dt)*decay;
    }else{
        y=target;
        vy=0;
    }
    if(y>=target-.001f){y=target;vy=0;}
    t.velocity=at(v,-vy);
    waterContact(c,q,t.waterLevel,y);
    if(!swimming&&depth>=swimStart)t.phase=Traverse::Swim;
    if(swimming&&depth<swimStop)t.phase=Traverse::Walk;
    t.cycle+=dt*(.62f+.162f*std::min(speed,3.f));
    t.cycle-=std::floor(t.cycle);
    if(urge&&speed>.3f){
        t.stamina=std::max(0.f,t.stamina-dt*.116f);
        t.rest=.34f;
    }else{
        t.rest=std::max(0.f,t.rest-dt);
        if(t.rest<=0){
            float recovery=speed<.18f?.32f:swimming?.083f:.175f;
            t.stamina=std::min(1.f,t.stamina+dt*recovery);
            if(!in.sprint&&t.stamina>.21f)t.exhausted=false;
            if(t.stamina>.57f)t.exhausted=false;
        }
    }
    if(t.autoUp&&speed<.06f&&t.age>.57f)t.autoUp=false;
}
