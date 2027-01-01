    // Free traversal has a different support graph from walking. Keep a
    // copy of the outgoing pose only across a transfer of weight. Wrist
    // and ankle targets, never joint matrices, are interpolated before IK.
    struct Transfer {
        Traverse::Phase stage=Traverse::Walk;
        std::array<Transform,JointCount> source{};
        vec3 origin{};
        Follower<vec3> drive{up(1)};
        float phaseAge=1,hand=.13f,curl=.13f,drop=0,opening=0;
        float landingAge=1,impact=0,initialHeading=0,turn=0;
        int lead=0;
        float peel=0,flare=0;
        float trim=0,drift=0;
        bool standUp=false;
        struct Sole {vec3 ankle{}; M3 basis{1};} goal[2];
        float absorption() const {
            return impact*ease(0,.077f,landingAge)*ease(.344f,.077f,landingAge);
        }
    } change;
    static M3 interpolate(M3 a,M3 b,float t){
        return t>=1?b:t<=0?a:glm::mat3_cast(glm::slerp(glm::quat_cast(a),glm::quat_cast(b),t));
    }
    // Continue the same bend through changes of contact. The cached
    // pole is projected onto the new circle, so limb lengths and
    // locked hands and feet keep their targets during the turn.
    static vec3 followBend(vec3 axis,vec3 prior,vec3 goal,float step){
        vec3 from=unit(prior);
        if(glm::dot(goal,from)>=cosf(step))return goal;
        vec3 tangent=glm::cross(axis,from);
        return from*cosf(step)+tangent*copysignf(sinf(step),glm::dot(tangent,goal));
    }
    // Joints rotate on the circle shared by two fixed-length segments. At
    // a wall, intersect that circle with the free half-space of the rock
    // to keep the loaded knee out of the face without moving the ankle.
    static vec3 bendJoint(vec3 base,vec3 end,vec3 pole,float a,float b,
                          vec3 wall={},vec3 lip={},float clearance=0,vec3 previous={},float dt=0){
        vec3 axis=unit(end-base);
        float d=std::max(.0001f,glm::distance(end,base));
        float along=glm::clamp((sq(a)-sq(b)+sq(d))/(2*d),-a,a);
        vec3 middle=base+axis*along;
        float r=std::sqrt(std::max(0.f,sq(a)-sq(along)));
        vec3 away=unit(pole-axis*glm::dot(pole,axis));
        vec3 prior=previous-axis*glm::dot(previous,axis);
        bool carry=dt>0&&glm::dot(prior,prior)>.008f;
        float step=dt*17.8f;

        if(clearance>0&&r>.001f){
            vec3 q=wall-axis*glm::dot(axis,wall);
            float l=glm::length(q);
            float need=clearance-glm::dot(middle-lip,wall);
            if(l>.001f&&need> -r*l){
                vec3 n=q/l,tangent=glm::cross(axis,n);
                // A pole pointing into the wall has two valid solutions.
                // Follow the feasible arc of the knee circle until the
                // ankle has cleared the lip and the full circle is free.
                auto angle=[&](vec3 v){return atan2f(glm::dot(v,tangent),glm::dot(v,n));};
                float arc=acosf(glm::clamp(need/(r*l),-1.f,1.f));
                float goal=glm::clamp(angle(away),-arc,arc);
                if(carry){
                    float start=glm::clamp(angle(prior),-arc,arc);
                    goal=glm::clamp(goal,start-step,start+step);
                }
                vec3 out=n*cosf(goal)+tangent*sinf(goal);
                float press=ease(lip.y+.344f,lip.y-.043f,middle.y);
                away=unit(glm::mix(away,out,press));
            }
        }
        if(carry)away=followBend(axis,prior,away,step);
        return middle+away*r;
    }
    static vec3 reachable(vec3 from,vec3 to,float length,float margin=.024f){
        vec3 span=to-from;
        float d=glm::length(span);
        if(d<.064f)return from+unit(span)*.064f;
        if(d<length-.002f-margin)return to;
        return from+span*(softMin(d,length-.002f,margin)/d);
    }
    struct ContactPose {
        vec3 ankle{},palm{};
        M3 boot{1},hand{1};
    };
    struct Suspended {
        vec3 center{},lip{},wall{};
        M3 pelvis{1},torso{1},gaze{1};
        ContactPose target[2];
        float grip=0,climb=0,press=0;
    };
    static vec3 armGrip(int i){return {side(i)*(armX-.032f),.751f,-.005f};}
    // Fingers point up the wall. Roll the wrist over the lip when
    // pushing down, keeping the thumb towards the centre on both sides.
    static M3 openHand(float s){return M3(dz(s),-up(1),dx(s));}
    struct Hold {
        float reach,release,swing;
    };
    // One point on the wall per planted palm or toe. At the start of a
    // reach, remember which end we left. Reversing in mid-air retraces
    // that arc without borrowing the other end's anchor.
    struct WallGrip {
        vec3 point{};
        float direction=1,last=-1;
        vec3 offset(vec3 target,vec3 stride,float progress,float rate){
            if(last<0)direction=rate<0?-1.f:1.f;
            else if(last==0)direction=progress>.5f?-1.f:1.f;
            float swing=progress<0?0.f:(direction>0?progress:1-progress);
            vec3 start=target-stride*(swing*direction);
            if(last<0||(swing==0&&last>.5f))point=start;
            last=swing;
            return (point-start)*(1-swing);
        }
    };
    struct Climb {
        WallGrip palm[2],toe[2];
        float phase=0,sample=-1,direction=1,rate=1,moving=0;
        vec3 normal{};
        float reach=0,progress=0;
    } climb;
    static Hold hold(float cycle){
        // One complete pair of holds per 776 mm of measured progress.
        // Opposite limbs overlap in support. The linear portion cancels
        // the root velocity exactly before the free limb changes holds.
        float t=frac(cycle),duty=.576f;
        float u=glm::clamp((t-duty)/(1.f-duty),0.f,1.f);
        float height=(.5f*duty-t+ease(0,1,u))*(.776f/travelerScale);
        float swing=t<=duty?-1.f:ease(0,1,u);
        return {height,sq(sinf(PI*u)),swing};
    }
    // Sample the final footholds once, with the same narrow-rail and
    // roof constraints used on the first grounded frame. The moving hip
    // must not change a landing point midway across the lip.
    void planVault(vec3 feet,float yaw){
        RailContact ledge;
        ledge.scan(world,feet);
        vec3 front=-Y(-yaw)[2];
        ledge.approachWall(front,{});
        Treads run;
        if(!ledge.cap&&!ledge.tiled)run.find(world,feet,front);
        for(int i=0;i<2;i++){
            Foot f;
            stanceFoot(f,i,feet,yaw,ledge,run);
            f.lockGround(feet,world,run,ledge,0,0);
            change.goal[i]={f.ankle,f.basis};
        }
    }
    Suspended wallPose(const Traverse& t,M3 body,float dt){
        Suspended p;
        p.wall=body[2];
        bool over=t.phase==Traverse::Mantle;
        float u=over?t.progress:0.f;
        float settle=ease(.531f,.996f,u);
        float tucking=ease(.051f,.379f,u)*(1-settle);
        float push=ease(.14f,.48f,u);
        float h=t.reach/travelerScale;
        float low=ease(1.36f,.44f,h);
        float stepUp=ease(.91f,.35f,h);
        float edge=over?1.f:ease(2.02f,1.48f,h);
        vec3 lip=t.grip/travelerScale;
        if(!over){
            // Near a projecting eave the approach arc travels from the
            // masonry to the rim. Follow the local reach of that arc.
            lip=root-body[2]*(.30f/travelerScale)+up(h);
        }
        p.lip=lip;
        p.climb=1-settle;
        p.press=edge*ease(.733f,.48f,u);
        // Progress is measured in metres along the wall. When backing
        // down, unwind the current reach instead of swapping hands and
        // feet in one frame. Let the free limb brake before it reverses.
        vec3 drive=glm::transpose(body)*t.velocity;
        drive.z=0;
        bool moving=!over&&glm::length(drive)>.04f;
        if(moving&&climb.sample>=0&&dt>0&&
           glm::dot(change.drive.value,drive)*climb.direction<-.36f*glm::length(drive))
            climb.direction=-climb.direction;
        float prior=climb.rate;
        climb.rate=approach(prior,climb.direction,41.f,dt);
        if(climb.sample<0)climb.phase=t.cycle;
        else climb.phase+=(t.cycle-climb.sample)*.5f*(prior+climb.rate);
        climb.sample=t.cycle;
        climb.normal=t.normal;
        climb.reach=t.reach;
        climb.progress=t.progress;
        // A pause between holds should bring all four limbs to rest.
        float goal=moving||over?1.f:0.f;
        climb.moving=dt>0?approach(climb.moving,goal,moving?24.f:14.f,dt):goal;
        float a=climb.phase*tau;
        float sway=sinf(a-.31f)*(1.f-.78f*edge);
        float breathe=sinf(time*3.14f);
        float fatigue=ease(.41f,0.f,t.stamina);
        float bob=.028f*cosf(2*a+.32f)+(.006f+.008f*fatigue)*breathe;
        if(moving){
            if(dt>0)change.drive.follow(unit(drive)*climb.direction,29.f,dt);
            else change.drive={unit(drive)*climb.direction};
        }
        vec3 motion=change.drive.value;
        vec3 stride=body*motion*(.776f/travelerScale);
        float shift=glm::mix(.049f*sway,-side(change.lead)*.035f,push);
        float height=.879f-.102f*low-.047f*fatigue+bob-(.298f-.243f*low)*tucking;
        height=glm::mix(height,.949f,settle);
        float back=.106f+.039f*low+.058f*tucking;
        p.center=root+body*vec3(shift*(1-settle),height,glm::mix(back,.011f,settle));
        float pitch=.185f+1.16f*low+(.708f-.66f*low)*tucking;
        p.pelvis=body*Y((.161f*sway-.112f*motion.x)*p.climb)*Z(.077f*cosf(a)*p.climb);
        p.torso=body*Z(-.065f*sway*p.climb)*Y(-.206f*sway*p.climb)*X(-pitch*ease(.432f,.922f,u)-.154f*(1-edge));
        p.gaze=body*Y((.107f*sway-.332f*motion.x*climb.rate)*p.climb)*
               X(glm::mix(.224f*motion.y*climb.rate-.079f*fatigue-.628f*low,-.422f,push)*p.climb);
        p.grip=glm::mix(.105f,.183f,edge);
        for(int i=0;i<2;i++){
            auto& q=p.target[i];
            float s=side(i);
            bool lead=i==change.lead;
            auto hand=hold(climb.phase+.5f*i+.009f);
            auto boot=hold(climb.phase+.5f*(1-i)-.009f);
            // A sideways reach uses the same distance clock as the
            // vertical one. Widen the tracks to pass the planted limb.
            float across=std::abs(motion.x);
            // Reach overhead with close-set hands. Widen the support
            // before a low vault to leave room for the knees.
            float width=.242f+.162f*edge*ease(1.62f,1.09f,h)+(.078f-.10f*edge)*across;
            width+=.046f*stepUp+.046f*ease(.57f,.29f,h);
            float x=s*(width+.055f*hand.release*(1-edge))+motion.x*hand.reach;
            float y=1.454f+motion.y*hand.reach;
            float roll=4*edge*(1-edge);
            float contact=glm::mix(root.y+y,lip.y+.021f,edge)+.117f*roll;
            float distance=.025f+.116f*hand.release*climb.moving*(1-edge);
            q.palm=lip+body*vec3(x,contact-lip.y,glm::mix(distance,-.012f,edge)+.103f*roll);
            q.hand=body*X(-.138f-1.426f*edge)*openHand(s);
            float footX=s*(.165f+.112f*across+.057f*boot.release)+motion.x*boot.reach;
            float footY=glm::mix(.341f+motion.y*boot.reach,lead?.168f:.144f,ease(1.58f,1.02f,h))-.04f*stepUp;
            float pitch=-.317f-.32f*boot.release*climb.moving+.217f*stepUp;
            q.boot=body*Y(-s*.144f)*X(pitch);
            q.ankle=root+body*vec3(footX,footY,.182f+.091f*boot.release*climb.moving+.068f*stepUp-.30f/travelerScale);
            // Lock only in the tangent plane. Depth must still follow a
            // projecting eave. Ease the lock off at the edge or when the
            // next move could fold a knee above the hip or cross the feet.
            auto plant=[&](vec3& target,WallGrip& grip,Hold limb,float spread,float level){
                if(edge>=1.f){grip={};return;}
                vec3 outward=body[0]*s;
                vec3 free=target-outward*(spread*limb.release);
                vec3 delta=grip.offset(free,stride,limb.swing,climb.rate);
                vec3 point=target+delta-body[2]*glm::dot(delta,body[2]);
                float width=glm::dot(point-root,outward);
                point-=outward*softMin(width-.022f,0.f,.033f);
                float rise=point.y-root.y-level;
                point.y=root.y+level+copysignf(softMin(std::abs(rise),.316f,.065f),rise);
                target=glm::mix(point,target,edge);
                if(limb.swing<0)grip.point=target;
            };
            plant(q.palm,climb.palm[i],hand,.055f,1.454f);
            plant(q.ankle,climb.toe[i],boot,.057f,.341f);
            if(over){
                // Press on the lip, put one knee over it and unload the
                // other foot only once the first boot starts to settle.
                float advance=lead?ease(.484f-.081f*low,.802f,u):ease(.603f,.963f,u);
                float lift=lead?ease(.163f,.488f,u):ease(.154f,.593f,u);
                float stride=sinf(PI*advance);
                vec3 rest=change.goal[i].ankle;
                // Keep each ankle below the hip while tucking the thigh.
                // Take the toe clear of the edge before crossing the lip.
                float high=std::max(lip.y+ankleY+.164f,rest.y+.128f);
                float rise=p.center.y-(lead?.519f-.281f*ease(.384f,.545f,u):.57f-.27f*ease(.435f,.68f,u));
                float start=std::max(t.start.y/travelerScale+footY,p.center.y-.758f);
                float level=glm::mix(start,softMin(rise,high,.127f),lift);
                float back=.183f+(.091f*boot.release+.068f*stepUp)*(1-lift)+(lead?.049f:.029f)*lift;
                vec3 step=lip+body*vec3(footX,level-lip.y,back);
                q.ankle=glm::mix(step,rest,advance);
                q.ankle.y=glm::mix(level,rest.y,ease(.403f,1,advance));
                q.ankle+=body[0]*(s*.09f*stride);
                q.boot=body*Y(-s*(.075f+.185f*stride))*X(glm::mix(pitch,.10f,lift)*(1-advance));
                q.boot=interpolate(q.boot,change.goal[i].basis,ease(.267f,1,advance));
                float release=lead?ease(.230f,.547f,u):ease(.262f,.605f,u);
                float clear=ease(.897f,.535f,u);
                vec3 relaxed=root+body*vec3(s*(.314f+.251f*clear),height-.149f+.236f*clear,-.105f);
                q.palm=glm::mix(q.palm,relaxed,release)
                     +body*vec3(s*.149f,.240f,.057f)*sinf(PI*release);
                q.hand=interpolate(q.hand,body*Z(s*.177f)*X(.09f),release);
            }
        }
        return p;
    }
    Suspended flightPose(const Traverse& t,M3 body,float dt){
        Suspended p;
        float fall=ease(-.4f,-5.43f,t.velocity.y);
        float launch=ease(-2.3f,3.83f,t.velocity.y);
        float speed=glm::length(horizontal(t.velocity));
        float pace=ease(0,4.6f,speed);
        float drop=std::max(0.f,-t.velocity.y);
        // The heels absorb some forward momentum even on a soft glide.
        change.drop=std::sqrt(sq(drop)+.21f*t.wing*sq(speed));
        // Lower the heels and flare on the last fraction of a second of
        // flight. Take altitude from the same support as the fall solver.
        float altitude=t.altitude>0?t.altitude:1000.f;
        float flare=t.wing*ease(.44f,.84f,t.age)*ease(.2f,2.f,drop);
        float reach=glm::mix(std::min(1.18f,.21f+.129f*drop),
                             glm::clamp(.34f+.29f*drop,.54f,1.88f),flare);
        float ground=std::max(fall,flare)*ease(reach,.026f,altitude);
        // A passing eave may change the nearest surface by several metres
        // in one tick. Extend the legs continuously across that boundary.
        if(dt>0)ground=glm::clamp(ground,change.flare-8.2f*dt,change.flare+10.8f*dt);
        change.flare=ground;
        float release=glm::mix(.586f,glm::clamp(.23f*drop,.81f,1.47f),flare);
        bool firstSample=dt==0&&change.opening==0;
        float cloth=t.wing*ease(.028f,release,altitude);
        if(dt>0)cloth=glm::clamp(cloth,change.opening-dt*6.25f,change.opening+dt*6.25f);
        change.opening=std::min(t.wing,cloth);
        float grip=ease(.01f,.744f,change.opening);
        // The pelvis and boots lag behind the steering bar. Estimate
        // lateral slip in the moving air mass.
        vec3 flow=t.velocity-vec3(air.x,0,air.y)*gliderWindScale;
        float slip=glm::clamp(.63f*glm::dot(flow,body[0]),-1.f,1.f);
        float suspended=grip*(1-ground);
        change.trim=glm::mix(change.trim,suspended*t.pitchTrim,firstSample?1.f:1.f-expf(-8.8f*dt));
        change.drift=glm::mix(change.drift,suspended*slip,firstSample?1.f:1.f-expf(-5.6f*dt));
        float trim=grip*change.trim,drift=grip*change.drift;
        float bank=grip*t.bank;
        float weave=sinf(time*3.20f+.36f);
        float nod=sinf(time*4.55f);
        float swing=glm::mix((.045f+.084f*launch)*pace,.027f*weave,grip);
        float tuck=(1-ground)*(1-grip);
        p.center=root+body*vec3(.049f*bank+.053f*drift,
                                  .915f-.083f*tuck+.026f*ground+.014f*grip*nod-.027f*std::abs(trim),
                                  .024f+.084f*grip-.096f*trim);
        p.pelvis=body*Z(-.078f*bank+.03f*swing+.056f*drift)*Y(swing-.103f*bank)*X(grip*.169f-.119f*trim);
        p.torso=body*Z(-.141f*bank-.03f*swing+.041f*drift)*Y(-1.36f*swing)*
                X(-.212f*tuck-.093f*launch*pace-.166f*ground+.019f*grip*nod-.146f*trim);
        p.gaze=body*Z(-.065f*bank)*Y(-.21f*bank-.34f*swing)*
               X(-.081f*fall-.204f*ground+.079f*launch-.051f*trim);
        p.grip=glm::mix(.143f+.22f*launch,.956f,grip);
        for(int i=0;i<2;i++){
            float s=side(i),lead=i==change.lead?1.f:-1.f;
            auto& q=p.target[i];
            float stride=(.107f+.192f*pace)*(.42f+.58f*launch);
            vec3 leg(s*(.154f+.053f*fall),.243f+.103f*lead*launch+.048f*launch,
                     .117f-lead*stride+.042f*weave);
            vec3 flight(.145f*s+.068f*bank+.123f*drift,
                        .194f+.031f*weave*s+.067f*std::abs(trim)+.026f*s*bank,
                        .226f-.109f*lead+.037f*nod+.145f*trim);
            vec3 foot=glm::mix(leg,flight,grip);
            q.ankle=root+body*glm::mix(foot,vec3(.122f*s,.088f,-.041f*lead),ground);
            float pitch=glm::mix(-.254f+.209f*lead*launch,-.416f+.095f*s*weave-.116f*trim,grip);
            q.boot=body*Y(-s*(.085f+.113f*(1-ground)))*X(pitch*(1-ground));
            // On take-off the opposite arm comes forward. Both extend to
            // balance a fall before reaching up for the steering bar.
            float spread=.414f+.249f*fall-.126f*ground;
            vec3 loose(s*spread,1.04f+.134f*fall-.162f*lead*launch+.036f*weave*s,
                       -.203f+lead*.185f*launch-.117f*ground);
            float draw=grip*t.pitchTrim*(1-ground);
            vec3 bar=vec3(-.082f*bank,1.882f+.016f*nod-.078f*std::abs(draw),
                          -.186f+.089f*draw)+Z(-.247f*bank)*dx(s*.317f);
            q.palm=root+body*(glm::mix(loose,bar,grip)+vec3(.114f*s,0,-.149f)*sinf(PI*grip));
            M3 relaxed=body*Z(s*(.508f+.796f*fall))*X(.435f-.201f*lead*launch)*Y(.112f*s);
            q.hand=interpolate(relaxed,body*Z(-.247f*bank)*X(-.37f-.129f*draw)*openHand(s),grip);
        }
        return p;
    }
#include "traveler_swim.inl"
    // Retain the local pose on a transition but follow its new world
    // anchor. Slerp the joints and solve the two-link chains again, so
    // the arms and legs stay connected even across a large change of yaw.
    void suspended(const Camera& c,float elapsed){
        const auto& t=c.traverse;
        bool wall=t.climbing();
        bool swim=t.swimming();
        bool entering=change.stage==Traverse::Walk||swim!=(change.stage==Traverse::Swim)||
            wall!=(change.stage==Traverse::Climb||change.stage==Traverse::Mantle);
        float dt=glm::clamp(elapsed,0.f,.1f);
        float drift=glm::distance(root*travelerScale,c.feet());
        bool cut=elapsed<0||elapsed>.35f||drift>(dt==0?.006f:.85f+28.f*dt);
        // A second view of the same instant must not advance the elbow
        // and knee contact filters, especially in the middle of a turn.
        bool sameSwim=swim&&t.cycle==water.sample&&c.bodyYaw==water.yaw;
        bool sameHold=wall&&t.phase==change.stage&&t.cycle==climb.sample&&
                      t.normal==climb.normal&&t.reach==climb.reach&&t.progress==climb.progress;
        if(!entering&&elapsed==0.f&&drift<.0001f&&(sameSwim||sameHold)){
            if(!c.following()){
                rails.view(pose,c.yaw,0.f);
                rails.retreat=vec2(0);
            }
            return;
        }
        if(entering||cut){
            bool release=!wall&&(change.stage==Traverse::Climb||change.stage==Traverse::Mantle);
            change.peel=release?ease(1.81f,1.38f,t.reach)*ease(2.f,0.f,t.velocity.y):0.f;
            change.hand=grip();
            change.source=pose;
            change.origin=root;
            change.initialHeading=heading;
            change.turn=0;
            change.phaseAge=cut||elapsed==0?1.f:0.f;
            change.drive={up(1)};
            climb={};
            change.lead=phase<.5f?0:1;
            change.drop=change.opening=change.flare=0;
            change.trim=change.drift=0;
            if(swim)water={};
        }
        change.phaseAge+=dt;
        rowing=0.f;
        vec3 oldRoot=root;
        root=c.feet()/travelerScale;
        time=fmodf(time+dt,600.f);
        float desired=glm::radians(c.bodyYaw);
        if(wall&&glm::length(horizontal(t.normal))>.5f)
            desired=atan2f(-t.normal.x,t.normal.z);
        if(t.phase==Traverse::Mantle&&(change.stage!=Traverse::Mantle||cut))
            planVault(t.end/travelerScale,desired);
        change.stage=t.phase;
        // Unwrap yaw relative to the outgoing pose. A kick away from a
        // wall can reverse heading in one tick. Turn all segments along
        // the same arc before changing pose in that moving frame.
        change.turn+=angleDiff(desired-change.initialHeading,change.turn);
        float reversing=ease(.34f,PI,std::abs(change.turn));
        float turnTime=wall?.193f+.062f*reversing:.159f+.089f*reversing;
        if(swim)turnTime=.31f+.08f*reversing;
        float yawBlend=ease(0,wall?.756f*turnTime:turnTime,change.phaseAge);
        float delay=wall?.017f+.069f*reversing:0.f;
        float blend=ease(delay,turnTime+.5f*delay,change.phaseAge);
        heading=std::remainder(change.initialHeading+change.turn*yawBlend,tau);
        M3 body=Y(-heading),carry=Y(-change.turn*yawBlend);
        auto follow=[&](vec2 previous,float rate){return glm::mix(previous,wind,1.f-expf(-rate*dt));};
        air=follow(air,8.f);drag=follow(drag,4.5f);
        auto sample=wall?wallPose(t,body,dt):swim?swimPose(c,body,cut?0.f:dt,entering||cut):flightPose(t,body,cut?0.f:dt);
        change.curl=glm::mix(change.hand,sample.grip,blend);
        float lift=4.f*blend*(1.f-blend);
        // Turn towards the real wall before committing to a hold. Until
        // then the supporting half-space follows the masonry, even if the
        // incoming stride was almost parallel to it.
        vec3 brace{};
        if(wall&&blend<1.f){
            sample.wall=unit(horizontal(t.normal),body[2]);
            sample.lip=t.grip/travelerScale;
            float turn=4.f*yawBlend*(1-yawBlend);
            brace=sample.wall*((.026f+.062f*reversing)*lift+.087f*turn*reversing);
        }
        auto previous=[&](Joint j,vec3 local){
            return root+carry*(change.source[j](local)-change.origin);
        };
        auto target=[&](Joint j,vec3 local,vec3 desired){
            return glm::mix(previous(j,local),desired,blend)+brace;
        };
        auto poleDir=[&](Joint j,vec3 base,vec3 pivot,Joint tip,vec3 end,vec3 dir){
            if(blend==1.f)return dir;
            vec3 start=previous(j,base),axis=unit(previous(tip,end)-start);
            vec3 d=previous(j,pivot)-start;
            vec3 old=unit(d-axis*glm::dot(d,axis),dir);
            return glm::mix(old,unit(dir),blend);
        };
        auto rotation=[&](Joint j,M3 r){return interpolate(carry*change.source[j].r,r,blend);};
        // A limb can point along the body’s right axis in a deep tuck.
        // Use the shortest swing from its own rest direction. Projecting
        // the body axis onto that limb would reverse the roll at this pole.
        auto basis=[&](Joint j,vec3 start,vec3 end,M3 rest){
            vec3 upAxis=unit(start-end);
            auto align=[&](M3 from){
                float c=glm::dot(from[1],upAxis);
                if(c<-.9999f)return limbAxes(start,end,from[0]);
                vec3 v=glm::cross(from[1],upAxis);
                auto arc=[&](vec3 a){
                    vec3 b=glm::cross(v,a);
                    return a+b+glm::cross(v,b)/(1.f+c);
                };
                return M3(arc(from[0]),upAxis,arc(from[2]));
            };
            M3 dest=align(rest);
            if(blend==1.f)return dest;
            return interpolate(align(carry*change.source[j].r),dest,blend);
        };
        M3 pelvis=rotation(Pelvis,sample.pelvis);
        M3 chestBasis=rotation(Chest,sample.torso);
        M3 gaze=rotation(Head,sample.gaze);
        vec3 center=target(Pelvis,hip,sample.center);
        if(swim&&blend<1.f){
            float rise=(pelvis*(chest-hip)+chestBasis*(neck-chest)).y;
            center.y=-softMin(-center.y,rise-t.waterLevel/travelerScale-.038f,.065f);
        }
        pose[Pelvis].bind(hip,center,pelvis);
        pose[Chest].bind(chest,pose[Pelvis](chest),chestBasis);
        pose[Head].bind(neck,pose[Chest](neck),gaze);
        rails.scan(world,root);
        bool protect=swim||(t.phase==Traverse::Air&&change.opening<.001f);
        if(protect){
            // The outgoing pose already contains its sleeve correction.
            // Applying the old rotation twice would kick the wrist out
            // on the first frame of the transfer.
            if(entering||cut)rails.swing[0]=rails.swing[1]=vec3(0);
            if(swim||c.feet().y<.08f)rails.gunwale(c.boat);
            rails.right=body[0];rails.back=body[2];
            rails.decay=dt>0.f&&!entering?expf(-21.f*dt):0.f;
        }
        float bank=t.bank*change.opening;
        vec3 flow=glm::transpose(body)*vec3(drag.x,0,drag.y);
        float trail=glm::clamp(.022f*change.drop+.37f*change.opening+.052f*flow.z,0.f,.77f);
        if(swim)trail=.049f+water.sweep*(.312f+.152f*water.drive+.069f*sinf(tau*t.cycle+.58f));
        for(int i=0;i<2;i++){
            float s=side(i);
            const auto& q=sample.target[i];
            vec3 h=hip+dx(s*hipX),ankle(s*hipX,ankleY,0);
            vec3 top=pose[Pelvis](h);
            Joint sole=i?SoleR:SoleL;
            M3 boot=swim?rollBoot(carry*change.source[sole].r,q.boot,body,s,blend):rotation(sole,q.boot);
            vec3 end=target(sole,ankle,q.ankle);
            if(swim)end=clearBed(end,boot);
            else if(t.flying()&&world){
                end=rails.airborneFoot(*world,end,boot);
                // When departing from a rail the separating plane may
                // change sides. Follow the last toe in the moving frame.
                if(dt>0&&!cut){
                    vec3 previous=pose[sole](ankle)+(root-oldRoot);
                    vec3 d=end-previous;
                    float limit=dt*9.6f;
                    if(glm::dot(d,d)>sq(limit))end=previous+unit(d)*limit;
                }
            }
            end=reachable(top,end,hipY-ankleY,wall?.054f:.024f);
            Joint thighId=i?ThighR:ThighL,shin=i?ShinR:ShinL;
            vec3 pivot(s*hipX,kneeY,0);
            vec3 pole=body*glm::mix(vec3(s*.171f,.12f,-1),vec3(s*.55f,.15f,-.86f),sample.climb);
            if(swim)pole=body*X(-water.tilt)*vec3(s*(.355f+.124f*water.drive),.08f,-1);
            pole=poleDir(thighId,h,pivot,sole,ankle,pole);
            if(wall)pole+=glm::cross(up(1),sample.wall)*(s*.82f*lift);
            vec3 previous=pose[shin].r[1]-pose[thighId].r[1];
            vec3 barrier=sample.wall,lip=sample.lip;
            float radius=.132f*sample.climb;
            if(t.flying()){
                // Brace for a wall before the hands catch it. Select a
                // plane at knee height, not the wall behind the shoulders.
                vec3 probe=(top+end)*.5f+unit(pole)*.29f-root;
                float gap=.21f;
                for(const auto& p:rails.contacts){
                    if(root.y+probe.y<p.bottom-.14f||root.y+probe.y>p.top+.14f)continue;
                    float room=p.distance+glm::dot(probe,p.normal);
                    if(room>=gap||p.cornerClear(probe,.14f))continue;
                    gap=room;
                    barrier=p.normal;
                    lip=root-barrier*p.distance;
                    lip.y=p.top;
                    radius=.138f;
                }
            }
            vec3 knee=bendJoint(top,end,pole,hipY-kneeY,kneeY-ankleY,
                                 barrier,lip,radius,previous,cut||swim?0.f:dt);
            if(swim)knee=clearGravel(top,end,knee,i,dt);
            M3 swivel=body*Z(s*.31f*sample.climb);
            M3 thigh=basis(thighId,top,knee,swivel);
            pose[thighId].bind(h,top,thigh);
            pose[shin].bind(pivot,knee,basis(shin,knee,end,swivel));
            pose[sole].bind(ankle,end,boot);
            pose[i?CoatR:CoatL].bind(h,top,thigh*Z(s*.074f)*X(-.085f*sample.climb));
            auto& f=foot[i];
            f.support=end+boot*vec3(0,-ankleY,-.154f);
            f.lastOrigin=horizontal(end-boot*up(ankleY));
            f.angle=heading+s*.08f;
            f.planted=false;
            f.clearance=std::max(.033f,t.altitude/travelerScale);
            vec3 shoulder(s*armX,shoulderY,0),elbow(s*armX,elbowY,0),wrist(s*armX,wristY,0);
            vec3 socket=pose[Chest](shoulder);
            Joint hand=i?HandR:HandL;
            vec3 palm=armGrip(i);
            // During a passive drop lift the fingers off the sill before
            // drawing the hands back. A jump already supplies that lift.
            float away=glm::mix(-.072f,.062f,change.peel);
            float rise=wall?.03f+.122f*ease(1.9f,1.4f,t.reach):.019f+.168f*change.peel;
            vec3 transfer=body*vec3(s*.095f,rise,away)*lift;
            vec3 gripAt=target(hand,palm,q.palm)+transfer;
            M3 fingers=rotation(hand,q.hand);
            if(wall&&blend<1.f){
                float pad=.052f+.093f*std::max(0.f,glm::dot(fingers[1],sample.wall));
                float slack=glm::dot(gripAt-sample.lip,sample.wall)-pad;
                gripAt-=sample.wall*std::min(0.f,slack)*ease(1.f,.84f,blend);
            }
            pose[hand].bind(palm,gripAt,fingers);
            vec3 handEnd=reachable(socket,pose[hand](wrist),shoulderY-wristY,wall?.032f:.024f);
            pose[hand].d+=handEnd-pose[hand](wrist);
            vec3 arc=body*glm::mix(vec3(s*(.819f+.31f*sample.climb),-.83f,.762f),
                                  vec3(s*1.52f,.408f,.51f),sample.press*blend);
            if(swim)arc=body*vec3(s,-.34f+.199f*water.drive,.59f);
            Joint arm=i?ArmR:ArmL,fore=i?ForeR:ForeL;
            arc=poleDir(arm,shoulder,elbow,hand,wrist,arc);
            vec3 hinge=bendJoint(socket,handEnd,arc,shoulderY-elbowY,elbowY-wristY);
            M3 flank=body*Z(s*.472f)*X(.242f);
            pose[arm].bind(shoulder,socket,basis(arm,socket,hinge,flank));
            M3 bracer=body*X(1.17f);
            if(swim)bracer*=Y(s*.875f);
            pose[fore].bind(elbow,hinge,basis(fore,hinge,handEnd,bracer));
            if(protect)guardArm(i,dt,blend);
            // Sash tails lag the air and the hips independently of the
            // glider. As it opens, the heavier belt stops first.
            vec3 knot(-.107f,.997f,.114f),hem(-.116f+.035f*s,i?.852f:.817f,.174f);
            float ripple=.086f*sinf(6.71f*time+.72f*s);
            float sideWind=glm::clamp(.057f*flow.x+.113f*bank,-.24f,.15f);
            Joint tail=i?SashR:SashL,tip=i?HemR:HemL;
            M3 sash=pelvis*X(-.188f-trail+ripple)*Z(sideWind+s*.064f);
            pose[tail].bind(knot,pose[Pelvis](knot),rotation(tail,sash));
            pose[tip].bind(hem,pose[tail](hem),rotation(tip,sash*X(-.126f-trail*.32f-ripple)*Y(.211f*s)));
        }
        vec3 strap(.095f,.99f,.152f),tie(-.038f,1.682f,.138f),pin(.126f,1.716f,.118f);
        pose[Purse].bind(strap,pose[Pelvis](strap),rotation(Purse,pelvis*X(-.12f-.11f*trail)));
        pose[HairTie].bind(tie,pose[Head](tie),rotation(HairTie,gaze*X(-.091f-trail)*Z(.16f*bank+.061f*flow.x)));
        pose[Drop].bind(pin,pose[Head](pin),rotation(Drop,body*X(-.42f*trail)*Z(.165f*bank+.071f*sinf(time*5.09f))));
        if(!c.following()){
            rails.view(pose,c.yaw,dt);
            // Near-view sleeve offsets must not slide a gripping hand
            // through masonry or away from a world-space steering bar.
            if(wall||swim||change.opening>.004f)rails.retreat=vec2(0);
        }
    }
    void touchdown(vec3 feet,float yaw,float dt,bool wet){
        if(change.stage!=Traverse::Walk){
            float clock=time;
            auto outgoing=pose;
            bool swim=change.stage==Traverse::Swim||wet;
            vec3 from=root;
            float initial=heading;
            float energy=ease(.57f,11.f,change.drop);
            reset(feet,swim?glm::degrees(initial):yaw);
            // The temporary rest stance may put its heels on lower steps.
            // Carry the true height into the vertical velocity limiter.
            if(!swim)previousHeight=outgoing[Pelvis](hip).y-from.y;
            if(!swim)for(int i=0;i<2;i++){
                // A raised leg may still trail the body on a wall release.
                // Carry its planar position into the ground solve, then
                // acquire the height from the new surface under that foot.
                vec3 base=outgoing[i?SoleR:SoleL]({side(i)*hipX,0,0})+feet-from;
                foot[i].lastOrigin=horizontal(base);
                foot[i].basis=outgoing[i?SoleR:SoleL].r;
                foot[i].soleY=base.y;
            }
            time=clock;
            change.source=outgoing;
            change.standUp=swim;
            change.origin=from;
            change.initialHeading=initial;
            change.impact=energy;
            change.landingAge=0;
        }
        change.landingAge=std::min(1.f,change.landingAge+std::max(0.f,dt));
    }
    // Keep the existing stair and railing contacts through touchdown.
    // Let the wrists and cloth settle after the chest bears the weight.
    M3 recover(Joint j,M3 goal,float span)const{
        return change.standUp||change.landingAge>=span?goal:
            interpolate(change.source[j].r,goal,ease(0,span,change.landingAge));
    }
