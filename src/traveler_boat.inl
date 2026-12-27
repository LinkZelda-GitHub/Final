    // The paddle, seat and boat are solved from the same world-space frame.
    // Bind both hands to the moving shaft, then solve back to the shoulders.
    // All lengths here are rig-space metres, like the walking solver.
    bool rowing=false;
    void row(vec3 seat,float yaw,vec3 gripL,vec3 gripR,float reach,float lean,float t,
                   vec3 pier,float weight,float shoreYaw){
        std::array<Transform,JointCount> standing;
        auto blend=[](M3 a,M3 b,float u){
            return glm::mat3_cast(glm::slerp(glm::quat_cast(a),glm::quat_cast(b),u));
        };
        if(weight<1.f){
            reset(pier,shoreYaw);
            standing=pose;
        }
        rowing=true;
        time=t;
        root=seat;
        heading=glm::radians(yaw);
        M3 body=Y(-heading);
        vec3 shaft=unit(gripR-gripL);
        float twist=glm::dot(shaft,-body[2]);
        M3 pelvis=body*X(.053f);
        M3 chestBasis=body*Y(.56f*twist)*Z(reach)*X(-lean+.009f*sinf(2.28f*t));
        M3 gaze=body*Y(.09f*twist+.043f*sinf(.86f*t))*Z(.28f*reach)*X(-.41f*lean);
        // The load transfers to the outboard foot before sitting. Do
        // the reverse on disembarking, even if the boat faces downstream.
        vec3 sit=seat;
        if(weight<1.f){
            sit=glm::mix(standing[Pelvis](hip),seat,weight)+up(.044f*sinf(weight*PI*2));
            pelvis=blend(standing[Pelvis].r,pelvis,weight);
            chestBasis=blend(standing[Chest].r,chestBasis,weight)*X(-.149f*sinf(PI*weight));
            gaze=blend(standing[Head].r,gaze,weight);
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
            vec3 ankle=seat+body*vec3(s*.129f,-.177f,-.716f);
            vec3 anchor(s*hipX,ankleY,0);
            M3 boot=body*Y(-s*.071f)*X(.491f);
            if(weight<1.f){
                bool lead=glm::dot(seat-pier,body[0])*s>=0;
                float w=lead?ease(.0f,.68f,weight):ease(.30f,1.f,weight);
                auto from=standing[i?SoleR:SoleL];
                ankle=glm::mix(from(anchor),ankle,w)+up(.248f*sinf(PI*w));
                boot=blend(from.r,boot,w);
                // Never stretch the leg when striding across the gunwale.
                vec3 span=ankle-start;
                if(glm::length(span)>hipY-ankleY)ankle=start+unit(span)*(hipY-ankleY);
            }
            vec3 knee=joint(start,ankle,pelvis*vec3(.068f*s,.53f,-1.f),hipY-kneeY,kneeY-ankleY);
            M3 thigh=limbAxes(start,knee,pelvis[0]);
            pose[i?ThighR:ThighL].bind(h,start,thigh);
            pose[i?ShinR:ShinL].bind({s*hipX,kneeY,0},knee,limbAxes(knee,ankle,pelvis[0]));
            pose[i?SoleR:SoleL].bind(anchor,ankle,boot);
            pose[i?CoatR:CoatL].bind(h,start,thigh*Z(s*.087f));
            foot[i].support=ankle+boot*vec3(0,-ankleY,.047f);
            vec3 shoulder(s*armX,shoulderY,0),elbow(s*armX,elbowY,0),wrist(s*armX,wristY,0);
            vec3 socket=pose[Chest](shoulder);
            vec3 grip=i?gripR:gripL;
            vec3 along=unit(body[2]-shaft*glm::dot(shaft,body[2])+.061f*up(1));
            vec3 across=shaft*s;
            vec3 face=unit(glm::cross(along,across));
            M3 palm(face,glm::cross(across,face),across);
            vec3 palmCenter(s*(armX-.032f),.751f,-.005f);
            auto& hand=pose[i?HandR:HandL];
            hand.bind(palmCenter,grip,palm);
            if(weight<1.f){
                auto from=standing[i?HandR:HandL];
                float u=ease(0.f,.983f,weight);
                vec3 contact=glm::mix(from(palmCenter),grip,u)
                            +pelvis*vec3(.213f*s,.258f,-.24f)*sinf(u*PI);
                hand.bind(palmCenter,contact,blend(from.r,palm,u));
            }
            vec3 end=hand(wrist);
            if(glm::length(end-socket)>shoulderY-wristY){
                vec3 target=socket+unit(end-socket)*(shoulderY-wristY);
                hand.d+=target-end;end=target;
            }
            vec3 bend=joint(socket,end,chestBasis*vec3(s*.99f,-1,.52f),shoulderY-elbowY,elbowY-wristY);
            pose[i?ArmR:ArmL].bind(shoulder,socket,limbAxes(socket,bend,chestBasis[0]));
            pose[i?ForeR:ForeL].bind(elbow,bend,limbAxes(bend,end,chestBasis[0]));
            // The loose ends of the belt trail over the back of the bench.
            vec3 knot(-.107f,.997f,.114f),hem(-.116f+.035f*s,i?.852f:.817f,.174f);
            auto& sash=pose[i?SashR:SashL];
            sash.bind(knot,pose[Pelvis](knot),pelvis*X(-1.34f*weight)*Z(.056f*s));
            pose[i?HemR:HemL].bind(hem,sash(hem),pelvis*X(-1.21f*weight+.095f*sinf(t*3+s)));
        }
        vec3 strap(.095f,.99f,.152f);
        pose[Purse].bind(strap,pose[Pelvis](strap)+up(.042f),pelvis*X(-.62f*weight));
        vec3 tie(-.038f,1.682f,.138f),pin(.126f,1.716f,.118f);
        pose[HairTie].bind(tie,pose[Head](tie),gaze*X(-.104f-.051f*sinf(3.2f*t))*Z(-.44f*reach));
        pose[Drop].bind(pin,pose[Head](pin),pelvis*Z(.061f*sinf(t*4.17f)+.4f*reach));
    }
