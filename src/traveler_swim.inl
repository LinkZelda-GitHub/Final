    struct WaterMotion {
        bool wading=false;
        float depth=0,ford=0,drive=0,stroke=0,room=1,sweep=1,roll=0,tilt=0;
        vec3 shift{};
        float swivel[2]{};
        float sample=-1.f,yaw=0.f;
    } water;
    // As water reaches the belt, bring the elbows out to balance and
    // carry the hands in front. Keep this in the walking contact pass
    // so a narrow stair can still fold the near arm against the tunic.
    void wadeArms(float s,M3 body,M3& arm,M3& fore,M3& hand)const{
        float w=water.ford;
        float sweep=s*shoulders.value;
        float lift=.045f*sinf(3.74f*time+.27f*s)+.16f*sweep;
        M3 bent=body*Z(s*(.475f+.212f*w-lift))*X(.16f-.27f*sweep);
        M3 lower=bent*Y(.39f*s)*X(1.15f+.24f*w+.145f*sweep);
        arm=interpolate(arm,bent,w);
        fore=interpolate(fore,lower,w);
        hand=interpolate(hand,lower*X(-.24f+.108f*lift)*Y(s*.81f),w);
    }
    // A swimmer's feet can trail a metre behind the camera anchor. Test
    // that bay as well as the hands. In a confined space scull upright
    // and tuck the legs instead of letting an extended kick cross a hull.
    void swimRoom(const Camera& camera,M3 body,float dt){
        vec3 shift{};
        float room=1,sweep=1;
        if(world){
            auto free=[&](vec3 p,float radius){
                return waterClear(*world,camera.boat,groundPoint(p),radius*travelerScale);
            };
            auto clearance=[&](vec3 p,float radius){
                if(free(p,radius))return radius;
                float lo=0.f,hi=radius;
                for(int i=0;i<7;i++){
                    float r=(lo+hi)*.5f;
                    if(free(p,r))lo=r;else hi=r;
                }
                return lo;
            };
            // Probe in world space so rotating the camera cannot change
            // which way the torso leans when floating beside the bank.
            if(!free(root,.89f)){
                for(int i=0;i<8;i++){
                    vec3 axis=radial(i*.25f*PI);
                    float d=clearance(root+axis*.285f,.60f);
                    shift-=axis*(.169f*ease(.60f,.14f,d));
                }
                float r=glm::length(shift);
                if(r>.361f)shift*=.361f/r;
            }
            const float span=clearance(root+shift,1.095f);
            sweep=ease(.485f,.898f,span);
            room=ease(.576f,1.078f,span);
            if(room>0.f){
                room*=ease(.17f,.725f,clearance(root+shift+body[2]*.794f,.737f));
                // A kick straight back up a steep shelf would reach the
                // gravel while the chest is still over deep water.
                float bed=waterBed(groundPoint(root+shift+body[2]*1.108f));
                room*=ease(.33f,1.067f,camera.traverse.waterLevel-bed);
            }
        }
        auto open=[dt](float from,float to){
            return dt>0?std::min(to,approach(from,to,8.5f,dt)):to;
        };
        water.shift=dt>0?glm::mix(shift,water.shift,expf(-44.f*dt)):shift;
        water.sweep=open(water.sweep,sweep);
        water.room=open(water.room,room);
    }
    // Apply the rail contact pass after the transfer as well. A palm
    // being carried through a turn can sweep a post even when its start
    // and end positions are both clear.
    void guardArm(int i,float dt,float weight=1.f){
        float s=side(i);
        Joint upper=i?ArmR:ArmL,fore=i?ForeR:ForeL,hand=i?HandR:HandL;
        vec3 shoulder(s*armX,shoulderY,0),elbow(s*armX,elbowY,0),wrist(s*armX,wristY,0);
        vec3 socket=pose[upper](shoulder);
        M3 a=pose[upper].r,b=pose[fore].r,h=pose[hand].r;
        if(change.stage==Traverse::Swim||change.standUp){
            // Roll the palm with the forearm during recovery, but soften
            // the bend at the wrist as the fingers come together.
            float flex=acosf(glm::clamp(glm::dot(b[1],h[1]),-1.f,1.f));
            float release=(flex-softMin(flex,.696f,.165f))*weight;
            if(release>0.f)
                h=M3(glm::rotate(mat4(1),release,unit(glm::cross(h[1],b[1]),b[0])))*h;
        }
        rails.avoid(i,socket,a,b,h,dt>0.f?dt*16.7f:2.f);
        pose[upper].bind(shoulder,socket,a);
        pose[fore].bind(elbow,pose[upper](elbow),b);
        pose[hand].bind(wrist,pose[fore](wrist),h);
    }
    // A head-up breaststroke. The pull raises the mouth for a breath,
    // the heels recover while the hands sweep in, and the kick trails
    // the forward reach. At rest each foot describes a separate circle.
    // The skeleton follows the waterline. None of this bob feeds the eye.
    Suspended swimPose(const Camera& camera,M3 body,float dt,bool initialize){
        const auto& t=camera.traverse;
        Suspended p;
        water.sample=t.cycle;
        water.yaw=camera.bodyYaw;
        if(dt>0.f||initialize)swimRoom(camera,body,dt);
        float speed=glm::length(horizontal(t.velocity));
        auto follow=[dt,initialize](float value,float goal,float response){
            return dt>0?approach(value,goal,response,dt):initialize?goal:value;
        };
        float travel=ease(.023f,1.95f,speed);
        float slip=glm::dot(t.velocity,body[0]);
        water.drive=follow(water.drive,.31f*ease(.02f,.65f,speed)+.69f*travel,8.2f);
        water.stroke=follow(water.stroke,t.stroke,12.f);
        water.roll=follow(water.roll,glm::clamp(.228f*slip,-.22f,.22f),8.f);
        // Begin lifting the chest when the gravel first comes within
        // reach, while the feet can still trail freely over deeper water.
        float shoal=t.waterDepth>0.f?ease(.962f,1.743f,t.waterDepth):1.f;
        float swim=water.room*water.drive*t.swimBlend*shoal;
        float power=swim*glm::clamp(.79f*water.stroke+.36f*ease(1.91f,3.1f,speed),0.f,1.f);
        float u=frac(t.cycle),a=tau*u;
        float sweep=ease(.021f,.301f,u)*ease(.586f,.296f,u);
        float draw=ease(.176f,.493f,u)*ease(.91f,.627f,u);
        float pull=ease(.086f,.414f,u)*ease(.719f,.461f,u);
        float fold=ease(.32f,.63f,u)*ease(.93f,.657f,u);
        float kick=ease(.572f,.737f,u)*ease(.959f,.762f,u);
        float roll=water.roll+.043f*sinf(a+.17f)+.51f*(1-shoal)*glm::dot(water.shift,body[0]);
        float tilt=.156f+.969f*swim-.238f*pull*swim+.067f*power;
        water.tilt=tilt;
        float rest=1.f-swim;
        p.pelvis=body*Z(-roll*.64f)*X(-tilt)*Y(.094f*rest*cosf(a));
        p.torso=body*Z(-roll)*X(-.174f-.84f*swim+.226f*pull*swim-.082f*power)
                     *Y(-.055f*rest*cosf(a));
        p.gaze=body*Z(-.32f*roll)*Y(-.34f*water.roll+.061f*rest*sinf(1.17f*time))
                   *X(.058f+.083f*pull-.066f*swim+.035f*sinf(a+.47f));
        p.grip=.042f+.132f*draw*swim;
        float breath=.022f*rest*sinf(a+.131f)+(.079f*pull-.014f)*swim;
        float entry=.022f*t.impact*ease(.38f,0.f,t.age);
        float neckHeight=t.waterLevel/travelerScale+.066f+breath-entry;
        // A feet-first entry spends part of the first stroke above the
        // water. Let the lower body descend before buoyancy takes over.
        float y=-softMin(-neckHeight,-root.y-1.404f,.139f);
        vec3 head=root+water.shift+body*vec3(.024f*rest*cosf(a),y-root.y,-.033f-.193f*swim);
        p.center=head-p.pelvis*(chest-hip)-p.torso*(neck-chest);
        for(int i=0;i<2;i++){
            auto& q=p.target[i];
            float s=side(i);
            float scull=sinf(a+.125f*s),lag=cosf(a+.125f*s);
            float wide=water.sweep;
            vec3 socket=head+p.torso*(vec3(s*armX,shoulderY,0)-neck);
            vec3 floatArm(s*(.037f+wide*(.214f+.133f*scull)),-.337f+wide*(.241f+.057f*lag),
                          -.163f+wide*(-.141f+.111f*lag));
            // The elbows lead the inward pull. Hold the wrists a little
            // wider at the chest so the fingertips pass side by side.
            vec3 stroke(s*(-.044f+.438f*sweep+(.036f-.070f*sweep)*draw),
                        .043f-.228f*pull+.034f*power-.026f*draw,
                        -.541f+.281f*sweep+.334f*draw-.143f*draw*sweep);
            vec3 wrist=socket+body*glm::mix(floatArm,stroke,swim);
            float yaw=glm::mix(-.206f+.473f*lag,-.368f*sweep+.287f*draw,swim);
            float reach=glm::mix(1.13f+.326f*wide+.115f*scull,1.479f-.41f*pull,swim);
            float palm=glm::mix(1.12f+.335f*lag,1.277f-.608f*sweep+.145f*draw,swim);
            q.hand=body*Y(s*yaw)*X(reach)*Y(s*palm);
            q.palm=wrist+q.hand*(armGrip(i)-vec3(s*armX,wristY,0));
            vec3 tread(s*(.16f+wide*(.073f+.099f*s*sinf(a+.51f))),
                       -.665f+.107f*s*cosf(a),.053f+.152f*wide*s*sinf(a));
            vec3 thrust(s*(.122f+.056f*fold+.196f*kick),-.308f+.195f*fold+.062f*power,
                        .797f-.347f*fold-.134f*kick);
            q.ankle=p.center+body*glm::mix(tread,thrust,swim);
            float flex=glm::mix(-.604f-.217f*s*sinf(a),-2.337f+.698f*fold-.083f*power,swim);
            q.boot=body*Y(-s*(.134f+.314f*fold))*X(flex)*Z(s*.114f*kick);
        }
        return p;
    }
    // Both the tip and the counter can become the lowest point when
    // pointing the toes. Probe the *blended* boot during the transition,
    // including swivels from a sideways or backwards wading step.
    vec3 clearBed(vec3 ankle,M3 boot)const{
        if(!world)return ankle;
        float base=waterBed(groundPoint(ankle))/travelerScale;
        if(base+.75f<ankle.y)return ankle;
        auto bed=[&](vec3 p){return waterBed(groundPoint(p))/travelerScale;};
        auto scan=[&](){
            float h=-1000.f;
            for(float side:{-.053f,.053f}){
                for(vec3 d:{vec3(side,-.069f,-.193f),vec3(side,-.079f,-.086f),
                            vec3(side,-.079f,.057f),vec3(side,.081f,-.064f),vec3(side,.078f,.059f)}){
                    vec3 offset=boot*d;
                    h=std::max(h,bed(ankle+offset)-offset.y);
                }
            }
            return h;
        };
        float h=scan();
        // A skiff can force the shoulders towards a steep landing. Pull
        // the heels back down the gradient before the boot would meet
        // the hip and the knee's bend direction would become undefined.
        float excess=-softMin(root.y+.434f-h,0.f,.093f);
        if(excess>0.f){
            vec3 normal=(dx(bed(ankle+dx(.063f))-bed(ankle-dx(.063f)))+
                         dz(bed(ankle+dz(.063f))-bed(ankle-dz(.063f))))/.126f;
            float grade=glm::length(normal);
            if(grade>.33f){
                ankle-=normal*(std::min(.354f,excess/grade)/grade);
                h=scan();
            }
        }
        ankle.y=-softMin(-ankle.y,-h-.015f,.044f);
        return ankle;
    }
    // A folded knee can be closer to the gravel than either endpoint.
    // Swivel it along the two-link circle to clear the tangent plane
    // under the kneecap, preserving the leg lengths and the planted heel.
    vec3 clearGravel(vec3 hip,vec3 ankle,vec3 knee,int i,float dt){
        if(!world)return knee;
        auto bed=[](vec3 p){return waterBed(groundPoint(p))/travelerScale;};
        float& turn=water.swivel[i];
        float height=knee.y-bed(knee);
        if(height>.416f&&turn==0.f)return knee;
        vec3 axis=unit(ankle-hip);
        vec3 delta=knee-hip;
        vec3 radial=delta-axis*glm::dot(delta,axis);
        vec3 tangent=glm::cross(axis,radial);
        float aim=0.f;
        if(height<.416f){
            vec3 normal=unit(vec3(bed(knee-dx(.052f))-bed(knee+dx(.052f)),.104f,
                                  bed(knee-dz(.052f))-bed(knee+dz(.052f))));
            float lift=-softMin(height*normal.y-.121f,0.f,.055f);
            float x=glm::dot(normal,radial),z=glm::dot(normal,tangent);
            float reach=sqrtf(x*x+z*z);
            if(lift>0.f&&reach>.019f){
                // Near the fall line the two solutions can be equally
                // close. Stay on the same side of the knee's circle.
                float arc=acosf(glm::clamp((x+lift)/reach,-1.f,1.f));
                float mid=atan2f(z,x);
                float a=angleDiff(mid-arc,0.f),b=angleDiff(mid+arc,0.f);
                float bias=turn-side(i)*.37f*ease(.76f,.08f,std::abs(turn));
                aim=std::abs(a-bias)<std::abs(b-bias)?a:b;
                aim=glm::clamp(aim,-1.39f,1.39f);
            }
        }
        float rate=dt>0?dt*14.8f:3.f;
        turn+=glm::clamp(aim-turn,-rate,rate);
        return knee+radial*(cosf(turn)-1.f)+tangent*sinf(turn);
    }
    // Buoyancy takes the weight off the downstream leg in chest-deep
    // water. Lift that ankle before it pulls the mouth underwater.
    void releaseHeel(vec3& center,M3 pelvis,float depth,float minimum=.875f,float slope=0){
        float y=root.y+std::max(minimum,depth/travelerScale-.406f);
        // Allow a little extra flexion when the rear leg unloads
        // on rock. A fully extended knee snaps at the reach limit.
        float reach=hipY-ankleY-.002f-.010f*slope;
        center.y=-softMin(-center.y,-y,.054f+.019f*slope);
        for(int i=0;i<2;i++){
            auto& f=foot[i];
            vec3 start=center+pelvis*dx(side(i)*hipX);
            vec3 flat=horizontal(f.ankle-start);
            float r2=glm::dot(flat,flat);
            float low=start.y-sqrtf(std::max(.13f,sq(reach)-r2));
            float lift=-softMin(-f.ankle.y,-low,.019f+.025f*slope)-f.ankle.y;
            f.ankle.y+=lift;
            f.support.y+=lift;
            f.clearance+=lift;
        }
    }
    // A pointed swimming toe and a boot on a steep uphill slope can
    // differ by just over pi. Pass through a neutral ankle angle instead
    // of switching the sign of a shortest-path slerp on alternate frames.
    static M3 rollBoot(M3 from,M3 to,M3 body,float side,float u){
        if(u<=0.f)return from;
        if(u>=1.f)return to;
        M3 middle=body*Y(-.115f*side)*X(-.781f);
        return interpolate(interpolate(from,middle,u),interpolate(middle,to,u),u);
    }
    // On finding the bottom let the leading heel load first, then the
    // other. Re-solve both legs for the moving pelvis. Blend in the frame
    // of the current root so even an immediate turn cannot stretch a bone.
    void leaveWater(M3 body,float dt){
        float t=change.landingAge;
        if(t>.35f){change.standUp=false;return;}
        auto desired=pose;
        M3 carry=body*Y(change.initialHeading);
        auto before=[&](Joint j,vec3 p){
            return root+carry*(change.source[j](p)-change.origin);
        };
        auto rotation=[&](Joint j,float span){
            return interpolate(carry*change.source[j].r,desired[j].r,ease(0,span,t));
        };
        M3 pelvis=rotation(Pelvis,.33f);
        vec3 center=glm::mix(before(Pelvis,hip),desired[Pelvis](hip),ease(0,.322f,t));
        pose[Pelvis].bind(hip,center,pelvis);
        auto attach=[&](Joint j,Joint parent,vec3 pivot,float lag){
            pose[j].bind(pivot,pose[parent](pivot),rotation(j,lag));
        };
        attach(Chest,Pelvis,chest,.31f);
        attach(Head,Chest,neck,.298f);
        for(int i=0;i<2;i++){
            float s=side(i),u=ease(0,i==change.lead?.238f:.325f,t);
            vec3 h=hip+dx(s*hipX),k(s*hipX,kneeY,0),anchor(s*hipX,ankleY,0);
            Joint leg=i?ThighR:ThighL,shin=i?ShinR:ShinL,sole=i?SoleR:SoleL;
            vec3 start=pose[Pelvis](h);
            vec3 end=glm::mix(before(sole,anchor),desired[sole](anchor),u)+up(.115f*sinf(PI*u));
            M3 boot=rollBoot(carry*change.source[sole].r,desired[sole].r,body,s,u);
            end=reachable(start,clearBed(end,boot),hipY-ankleY);
            // Retain the outgoing knee pole and bone roll through the
            // first contact. A stroke folds the knees sideways, whereas
            // the next walking step aims the knee along the toes.
            auto pole=[&](vec3 a,vec3 b,vec3 c){
                vec3 axis=unit(c-a);
                return unit(b-a-axis*glm::dot(b-a,axis),-pelvis[2]);
            };
            vec3 from=pole(before(leg,h),before(shin,k),before(sole,anchor));
            vec3 to=pole(desired[leg](h),desired[shin](k),desired[sole](anchor));
            vec3 knee=bendJoint(start,end,glm::mix(from,to,u),hipY-kneeY,kneeY-ankleY);
            knee=clearGravel(start,end,knee,i,dt);
            auto lateral=[&](Joint j){
                return interpolate(carry*change.source[j].r,desired[j].r,u)[0];
            };
            M3 thigh=limbAxes(start,knee,lateral(leg));
            pose[leg].bind(h,start,thigh);
            pose[shin].bind(k,knee,limbAxes(knee,end,lateral(shin)));
            pose[sole].bind(anchor,end,boot);
            pose[i?CoatR:CoatL].bind(h,start,thigh*Z(s*.06f));
            if(u<1.f){
                // The walk planner has already picked the next heel strike.
                // Preserve that decision even while the rendered boot is aloft.
                foot[i].support=end+pose[sole].r*vec3(0,-ankleY,-.08f);
            }
            Joint arm=i?ArmR:ArmL,fore=i?ForeR:ForeL,tail=i?SashR:SashL;
            attach(arm,Chest,{s*armX,shoulderY,0},.288f);
            attach(fore,arm,{s*armX,elbowY,0},.319f);
            attach(i?HandR:HandL,fore,{s*armX,wristY,0},.343f);
            guardArm(i,dt);
            attach(tail,Pelvis,{-.107f,.997f,.114f},.291f);
            attach(i?HemR:HemL,tail,{-.116f+.035f*s,i?.852f:.817f,.174f},.334f);
        }
        attach(Purse,Pelvis,{.095f,.99f,.152f},.30f);
        attach(HairTie,Head,{-.038f,1.682f,.138f},.321f);
        attach(Drop,Head,{.126f,1.716f,.118f},.34f);
    }
