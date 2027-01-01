    // The pose is evaluated in rig units. Weight runs from the standing
    // pier pose to the seated pose. Disembarking reverses the order
    // of the contacts with the deck, rim and pier.
    struct BoardingStance {
        std::array<Transform,JointCount> stance{};
        vec3 shore{};
        float heading=0;
        bool crossing=false;
    } transfer;
    float rowing=0;
    void row(vec3 seat,float yaw,vec3 gripL,vec3 gripR,float reach,float lean,float t,
             vec3 pier,float weight,float shoreYaw){
        auto blend=[](M3 a,M3 b,float u){
            return glm::mat3_cast(glm::slerp(glm::quat_cast(a),glm::quat_cast(b),u));
        };
        bool crossing=weight<1.f;
        if(crossing&&(!transfer.crossing||transfer.shore!=pier)){
            // Start from the actual final stride, even on uneven stairs.
            // When leaving the boat, solve the receiving stance once.
            if(weight>.12f||glm::distance(root,pier)>.11f)reset(pier,shoreYaw);
            transfer.stance=pose;
            transfer.shore=pier;
            transfer.heading=heading;
        }
        transfer.crossing=crossing;
        const auto& standing=transfer.stance;
        rowing=ease(.621f,.936f,weight);
        time=t;
        root=seat;
        heading=glm::radians(yaw);
        M3 body=Y(-heading);
        vec3 shaft=unit(gripR-gripL);
        float across=crossGunwale(weight);
        float settle=settleOnSeat(weight);
        float turning=turnToKeel(weight);
        // All parts turn the same way even when a player approaches
        // looking backwards. Independent shortest arcs can twist a leg.
        float start=transfer.heading;
        float arc=std::remainder(heading-start,tau);
        auto align=[&](M3 from,M3 to,float u){
            return Y(-heading+(1.f-u)*arc)*blend(Y(start)*from,Y(heading)*to,u);
        };
        float lifting=paddleLift(weight);
        float twist=glm::dot(shaft,-body[2])*lifting;
        float bank=glm::dot(pier-seat,body[0])>0?1.f:-1.f;
        float reachDown=ease(.456f,.707f,weight)*(1.f-ease(.739f,paddleInHand,weight));
        float brace=ease(.018f,.31f,weight)*(1.f-ease(.4f,.644f,weight));
        M3 keel=body*Z(Canoe::hullRoll(reach));
        M3 pelvis=keel*Y(.216f*twist)*Z(.026f*reach)*X(.053f);
        M3 chestBasis=body*Y(1.06f*twist-.12f*reach)*Z(reach*lifting)*X(-lean+.009f*sinf(2.28f*t));
        M3 gaze=body*Y(.19f*twist+.043f*sinf(.86f*t))*Z(.28f*reach*lifting)*X(-.34f*lean);
        vec3 sit=seat;
        if(crossing){
            // Stand over the feet before stepping. Draw the hips forward
            // clear of the cushion, then transfer weight across the rim.
            vec3 lifted=seat+body*vec3(0,.445f,-.222f)/travelerScale;
            vec3 origin=standing[Pelvis](hip);
            sit=glm::mix(origin,lifted,across);
            sit.y=glm::mix(origin.y,lifted.y,ease(.015f,.482f,weight));
            sit.y+=.105f*ease(.416f,.567f,weight)*(1.f-ease(.589f,.74f,weight));
            sit=glm::mix(sit,seat,settle);
            pelvis=align(standing[Pelvis].r,pelvis,turning)*X(-.112f*reachDown-.061f*brace);
            chestBasis=align(standing[Chest].r,chestBasis,turning)
                      *Z(bank*(.168f*reachDown-.035f*brace))*X(-.436f*reachDown-.216f*brace);
            gaze=align(standing[Head].r,gaze,ease(.047f,.68f,weight))
                *X(-.222f*brace-.318f*reachDown)*Y(bank*.232f*reachDown);
        }
        // The outboard boot crosses first and stays on the floorboard
        // until the other one has landed. Both then extend to the brace.
        std::array<vec3,2> ankles;
        std::array<M3,2> boots;
        for(int i=0;i<2;i++){
            float s=side(i);
            vec3 rowAnkle=seat+keel*vec3(s*.129f,-.177f,-.716f);
            M3 rowBoot=keel*Y(-s*.071f)*X(.491f);
            if(!crossing){ankles[i]=rowAnkle;boots[i]=rowBoot;continue;}
            bool lead=s!=bank;
            float step=lead?ease(.034f,.431f,weight):ease(.441f,.751f,weight);
            float extend=lead?ease(.731f,.964f,weight):ease(.762f,.998f,weight);
            auto from=standing[i?SoleR:SoleL];
            vec3 deck=seat+body*vec3(s*(lead?.083f:.114f),.0905f+ankleY*travelerScale-.325f,
                                    lead?-.323f:-.267f)/travelerScale;
            vec3 end=glm::mix(from({s*hipX,ankleY,0}),deck,step);
            end+=up((lead?.196f:.146f)*sinf(PI*step));
            float swivel=lead?step:ease(.438f,.663f,weight);
            M3 boot=align(from.r,body*Y(-s*.093f),swivel)*X(.156f*sinf(PI*step));
            ankles[i]=glm::mix(end,rowAnkle,extend);
            boots[i]=blend(boot,rowBoot,extend);
        }
        // A wide final step may leave the trailing boot high on the stair.
        // Keep the heel fixed. Limit both the sideways transfer and the
        // height of the hips until the forward foot is carrying the load.
        if(crossing){
            constexpr float extent=hipY-ankleY-.002f;
            for(int i=0;i<2;i++){
                vec3 line=horizontal(ankles[i]-sit-pelvis*dx(side(i)*hipX));
                float length=glm::length(line);
                constexpr float limit=.801f;
                if(length>limit)sit+=line*((length-limit)/length);
            }
            for(int i=0;i<2;i++){
                vec3 offset=pelvis*dx(side(i)*hipX);
                vec3 line=horizontal(ankles[i]-sit-offset);
                float height=sqrtf(std::max(.00001f,sq(extent)-glm::dot(line,line)));
                sit.y=std::min(sit.y,ankles[i].y+height-offset.y);
            }
        }
        pose[Pelvis].bind(hip,sit,pelvis);
        pose[Chest].bind(chest,pose[Pelvis](chest),chestBasis);
        pose[Head].bind(neck,pose[Chest](neck),gaze);
        // A pole vector determines the bend plane. Keep both knees high
        // and the elbows outside them as the blade changes sides.
        auto joint=[](vec3 base,vec3 end,vec3 pole,float a,float b){
            vec3 delta=end-base;
            float len=std::max(.001f,glm::length(delta));
            vec3 axis=delta/len;
            float along=glm::clamp((a*a-b*b+len*len)/(2.f*len),-a,a);
            return base+axis*along+unit(pole-axis*glm::dot(axis,pole))*sqrtf(std::max(0.f,a*a-along*along));
        };
        for(int i=0;i<2;i++){
            float s=side(i);
            vec3 h=hip+dx(s*hipX);
            vec3 start=pose[Pelvis](h);
            vec3 ankle=ankles[i];
            M3 boot=boots[i];
            M3 swivel=blend(pelvis,boot,.38f*(1.f-settle));
            vec3 anchor(s*hipX,ankleY,0);
            vec3 kneeBind{s*hipX,kneeY,0};
            vec3 pole=horizontal(swivel*vec3(.097f*s,0,-1.f))+up(.39f*settle);
            pole+=.46f*glm::cross(swivel[0],unit(ankle-start));
            float join=ease(0.f,.183f,weight);
            if(join<1.f){
                vec3 bend=standing[i?ShinR:ShinL].r[1]-standing[i?ThighR:ThighL].r[1];
                pole=glm::mix(bend,pole,join);
            }
            vec3 knee=joint(start,ankle,pole,hipY-kneeY,kneeY-ankleY);
            // The thigh can point nearly sideways while the trailing
            // boot clears the rim. Use the moving hinge so the boot
            // cannot spin around the hip.
            vec3 hinge=unit(glm::cross(ankle-start,pole),swivel[0]);
            auto axis=[&](Joint part,vec3 dir){
                return join==1.f?dir:glm::mix(standing[part].r[0],dir,join);
            };
            M3 thigh=limbAxes(start,knee,axis(i?ThighR:ThighL,hinge));
            pose[i?ThighR:ThighL].bind(h,start,thigh);
            pose[i?ShinR:ShinL].bind(kneeBind,knee,limbAxes(knee,ankle,axis(i?ShinR:ShinL,hinge)));
            pose[i?SoleR:SoleL].bind(anchor,ankle,boot);
            pose[i?CoatR:CoatL].bind(h,start,thigh*Z(s*.087f));
            foot[i].support=ankle+boot*vec3(0,-ankleY,.047f);
            vec3 shoulder(s*armX,shoulderY,0),elbow(s*armX,elbowY,0),wrist(s*armX,wristY,0);
            vec3 socket=pose[Chest](shoulder);
            vec3 grip=i?gripR:gripL;
            auto palmOn=[&](vec3 axis,float angle){
                vec3 along=unit(glm::cross(axis,up(1)));
                vec3 vertical=glm::cross(along,axis);
                vec3 across=axis*s;
                vec3 face=s*(vertical*sinf(angle)-along*cosf(angle));
                return M3(face,glm::cross(across,face),across);
            };
            vec3 out=chestBasis*vec3(s*.82f,-1,1.19f);
            float lift=ease(.845f,.997f,weight);
            float roll=lifting*1.51f;
            if(lift>0.f){
                // Give the pushing arm space at shoulder height and
                // let the pulling elbow fold close to the hip on exit.
                float high=ease(-.12f,.21f,grip.y-socket.y);
                float exit=ease(.124f,.486f,-s*twist);
                vec3 open=body*vec3(s*(.9f+.91f*high-.74f*exit),
                                    -1.2f+.33f*high-.67f*exit,.93f-1.77f*high-.51f*exit);
                out=glm::mix(out,open,lift);
                // Roll each fist about its grip so the wrist continues
                // the line of the forearm on either end of the paddle.
                // Its bind offset (.032, .083) gives length .089 and
                // an angular offset of .368 radians from the palm axis.
                vec3 bend=joint(socket,grip,open,shoulderY-elbowY,elbowY-wristY+.089f);
                vec3 back=unit(glm::cross(shaft,up(1)));
                vec3 vertical=glm::cross(back,shaft);
                vec3 delta=bend-grip;
                float wish=atan2f(glm::dot(delta,back),glm::dot(delta,vertical))+.368f;
                roll+=lift*std::remainder(wish-roll,tau);
            }
            // While only the outboard hand is carrying the paddle, let
            // the shaft roll in its grip as the elbow folds past the hip.
            bool far=s!=bank;
            if(crossing&&far)
                roll+=(.44f+.88f*ease(.719f,.851f,weight))*(1.f-ease(.82f,.979f,weight));
            M3 palm=palmOn(shaft,roll);
            vec3 palmCenter(s*(armX-.032f),.751f,-.005f);
            auto& hand=pose[i?HandR:HandL];
            hand.bind(palmCenter,grip,palm);
            if(crossing){
                float catchGrip=far?ease(.458f,paddleAtRest,weight):ease(.715f,.975f,weight);
                auto from=standing[i?HandR:HandL];
                // The free hand balances over the stair and braces on
                // the near knee as the other hand stows the paddle.
                // Tuck the arms in while pivoting over the first foot.
                float tuck=ease(.11f,.51f,weight)*(1.f-ease(.53f,.74f,weight));
                vec3 balance=sit+pelvis*vec3((.346f+.073f*brace-.066f*tuck)*s,
                                            .036f+.122f*brace,-.327f+.085f*tuck);
                if(!far){
                    vec3 kneeRest=knee+body*vec3(s*.038f,.092f,.037f);
                    balance=glm::mix(balance,kneeRest,ease(.458f,.704f,weight));
                }
                vec3 handPos=glm::mix(from(palmCenter),balance,ease(.038f,.347f,weight));
                handPos=glm::mix(handPos,grip,catchGrip);
                M3 orientation;
                if(far){
                    handPos+=up(.033f*sinf(PI*catchGrip));
                    orientation=blend(from.r,palm,catchGrip);
                }else{
                    handPos+=body*vec3(.16f*s,.086f,-.054f)*sinf(PI*catchGrip);
                    M3 grasp=palmOn(body*vec3(.872f,.49f*bank,0),1.51f);
                    M3 ready=blend(from.r,grasp,ease(.569f,.826f,weight));
                    orientation=blend(ready,palm,ease(.826f,.976f,weight));
                }
                // While the palm is free, guide it along the forearm
                // instead of rotating a rigid fist through the knee.
                // Retain a little wrist flex and yield fully to the grip.
                float freedom=.85f*ease(.014f,.182f,weight)*(1.f-ease(.69f,.997f,catchGrip));
                if(freedom>0.f){
                    vec3 jointPos=joint(socket,handPos,out,shoulderY-elbowY,elbowY-wristY+.089f);
                    vec3 forearm=unit(handPos-jointPos);
                    vec3 direction=unit(orientation*(palmCenter-wrist));
                    float error=acosf(glm::clamp(glm::dot(forearm,direction),-1.f,1.f));
                    if(error>.001f){
                        vec3 pivot=unit(glm::cross(direction,forearm),orientation[0]);
                        orientation=glm::mat3_cast(glm::angleAxis(freedom*error,pivot))*orientation;
                    }
                }
                hand.bind(palmCenter,handPos,orientation);
            }
            vec3 end=hand(wrist);
            // Ease out at full extension when turning from the bank.
            // The hand is unconstrained again by the time it takes hold.
            float gap=glm::length(end-socket);
            float width=.055f*ease(.14f,.32f,weight)*(1.f-ease(.64f,paddleAtRest,weight));
            constexpr float limit=shoulderY-wristY;
            float length=width>.0001f?softMin(gap,limit-.17f*width,width):std::min(gap,limit);
            if(length<gap){
                vec3 target=socket+(end-socket)*(length/gap);
                hand.d+=target-end;end=target;
            }
            if(join<1.f)out=glm::mix(standing[i?ForeR:ForeL](elbow)-socket,out,join);
            vec3 bend=joint(socket,end,out,shoulderY-elbowY,elbowY-wristY);
            vec3 flex=unit(glm::cross(out,end-socket),chestBasis[0]);
            pose[i?ArmR:ArmL].bind(shoulder,socket,limbAxes(socket,bend,axis(i?ArmR:ArmL,flex)));
            pose[i?ForeR:ForeL].bind(elbow,bend,limbAxes(bend,end,axis(i?ForeR:ForeL,flex)));
            // The loose ends of the belt trail over the back of the bench.
            vec3 knot(-.107f,.997f,.114f),hem(-.116f+.035f*s,i?.852f:.817f,.174f);
            auto& sash=pose[i?SashR:SashL];
            sash.bind(knot,pose[Pelvis](knot),pelvis*X(-1.34f*settle)*Z(.056f*s));
            pose[i?HemR:HemL].bind(hem,sash(hem),pelvis*X(-1.21f*settle+.095f*sinf(t*3+s)));
        }
        vec3 strap(.095f,.99f,.152f);
        pose[Purse].bind(strap,pose[Pelvis](strap)+up(.042f),pelvis*X(-.62f*settle));
        vec3 tie(-.038f,1.682f,.138f),pin(.126f,1.716f,.118f);
        pose[HairTie].bind(tie,pose[Head](tie),gaze*X(-.104f-.051f*sinf(3.2f*t))*Z(-.44f*reach));
        pose[Drop].bind(pin,pose[Head](pin),pelvis*Z(.061f*sinf(t*4.17f)+.4f*reach));
        if(weight<.183f){
            float u=ease(0.f,.183f,weight);
            for(int index=Purse;index<JointCount;index++){
                auto& out=pose[index];
                auto& old=standing[index];
                vec3 bind=index==HairTie||index==Drop?neck:hip;
                out.bind(bind,glm::mix(old(bind),out(bind),u),blend(old.r,out.r,u));
            }
        }
    }
