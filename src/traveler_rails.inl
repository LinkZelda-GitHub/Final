// The folded elbow, bracer and palm can all reach beyond the walking
// cylinder. Build supporting planes from just the solids within arm's reach.
// Each plane faces the walker, so a long swing never seeks an escape route
// through the far side of a thin rail.
struct RailContact {
    struct Plane {
        vec3 normal;
        float distance,bottom,top;
        vec3 axisX,axisZ;
        vec2 corner;
    };
    std::vector<Plane> contacts;
    vec2 retreat{1};
    vec2 fit{1,0};
    vec3 origin{},lean{},swing[2]{},right{},back{};
    float decay=0;

    void gather(const Obstacle& o,float bottom,float top){
        if(top<origin.y+.33f||bottom>origin.y+1.59f)return;
        vec2 d=vec2(origin.x,origin.z)-o.center;
        vec2 local(o.c*d.x-o.s*d.y,o.s*d.x+o.c*d.y);
        vec2 delta=local-glm::clamp(local,-o.half,o.half);
        float d2=glm::dot(delta,delta);
        if(d2<1.e-8f||d2>sq(.84f))return;
        float len=std::sqrt(d2);
        vec3 n{o.c*delta.x+o.s*delta.y,0,o.c*delta.y-o.s*delta.x};
        vec3 xAxis{o.c,0,-o.s},zAxis{o.s,0,o.c};
        contacts.push_back({unit(n),len,bottom,top,
                        unit(xAxis)*glm::sign(delta.x),unit(zAxis)*glm::sign(delta.y),glm::abs(delta)});
    }

    vec3 prepare(const World* world,vec3 root,vec3 center,M3 body,float dt){
        contacts.clear();
        origin=root;
        if(!world){lean={};decay=0;return {};}
        right=body[0];back=body[2];
        if(root.y<lane+2.48f)for(const auto& o:world->walls)gather(o,lane,lane+3.92f);
        for(const auto& b:world->barriers)gather(b.area,b.bottom,b.top);
        for(const auto& d:world->doors)for(int side:{-1,1}){
            Obstacle leaf=d.leaf(side);
            leaf.half.y=.076f; // The two brass pulls stand proud of the panel.
            gather(leaf,d.sill.y,d.sill.y+d.height);
        }
        // Ease out of a lean after passing the end post. The support plane
        // remains a hard limit on approach even when a frame takes longer.
        decay=dt>0?std::exp(-25.f*dt):0.f;
        lean*=decay;
        for(int pass=0;pass<2;pass++)for(const auto& plane:contacts){
            float side=std::abs(glm::dot(body[0],plane.normal));
            float reach=.304f+.094f*side;
            float gap=plane.distance+glm::dot(plane.normal,center+lean-root);
            float active=ease(.46f,.84f,plane.top-root.y);
            if(gap<reach)lean+=plane.normal*((reach-gap)*active);
        }
        float length=glm::length(lean);
        if(length>.197f)lean*=.197f/length;
        return lean;
    }

    // Measure only the side compressed by the rail, in the moving torso
    // frame. A rail behind the back leaves both skirt plates free.
    float pressure(float side) const {
        return ease(.02f,.158f,-side*glm::dot(lean,right));
    }

    // Rotate all three joints by the same small arc in the contact plane.
    // The elbow's animated bend and the wrist's twist relative to the bracer
    // survive unchanged. Restrict only the component going into the rail.
    static M3 tilt(vec3 delta){
        float angle=glm::length(delta);
        if(angle<1.e-6f)return M3(1);
        return M3(glm::rotate(mat4(1),angle,glm::cross(delta,up(1))/angle));
    }
    // In the eye view the renderer sets the body back above the ankles.
    // Limit that extra displacement along the eye's actual back vector,
    // which can differ from the torso direction during a sidestep.
    void view(const std::array<Transform,JointCount>& pose,float yaw,float dt){
        vec3 direction=Y(-glm::radians(yaw))[2];
        float room=1.f;
        for(const auto& p:contacts)
            if(p.top>origin.y+.49f)room=std::min(room,std::max(.12f,p.distance-.012f));
        fit.x=std::min(room,glm::mix(room,fit.x,dt>0?std::exp(-17.f*dt):0.f));
        // The unbobbing view can be above and behind the neck when the
        // walker leans uphill. Keep the open seam below the lower frame
        // edge, including at maximum pitch and vertical field of view.
        vec3 collar=pose[Chest]({0,1.416f,-.012f})-origin;
        float angle=glm::radians(pitchLimit+maxFov*.5f-90.f);
        fit.y=glm::clamp(tanf(angle)*(eyeHeight-collar.y)+.14f
                         -glm::dot(collar,direction)-.346f,0.f,.65f);
        for(int i=0;i<2;i++){
            const auto& arm=pose[i?ArmR:ArmL];
            const auto& fore=pose[i?ForeR:ForeL];
            const auto& hand=pose[i?HandR:HandL];
            float x=i?armX:-armX;
            float target=1.f;
            for(const auto& plane:contacts){
                float approach=-glm::dot(plane.normal,direction);
                if(approach<-.18f)continue;
                float weight=ease(-.18f,0.f,approach);
                auto bound=[&](const Transform& joint,float y,float r){
                    vec3 p=joint({x,y,0});
                    float outside=std::max(p.y-plane.top,plane.bottom-p.y)-r;
                    if(outside>.083f)return;
                    float d=plane.distance+glm::dot(plane.normal,p-origin)-r;
                    float h=p.y+r-origin.y;
                    float extra=.31f*ease(.19f,1.37f,h)+.073f*ease(.13f,.65f,h);
                    float limit=glm::clamp((d-.032f)/(.049f+extra*std::max(0.f,approach)),0.f,1.f);
                    target=std::min(target,1-(1-limit)*weight*ease(.083f,0.f,outside));
                };
                bound(arm,1.311f,.139f);bound(arm,1.193f,.117f);
                bound(arm,elbowY,.101f);bound(fore,1.005f,.092f);
                bound(fore,.922f,.082f);bound(fore,wristY,.075f);
                bound(hand,.764f,.067f);bound(hand,.707f,.067f);
            }
            float decay=dt>0?std::exp(-15.f*dt):0.f;
            retreat[i]=std::min(target,glm::mix(target,retreat[i],decay));
        }
    }
    void avoid(int side,vec3 shoulder,M3& arm,M3& fore,M3& hand){
        vec3 delta=swing[side]*decay;
        for(int pass=0;pass<5&&!contacts.empty();pass++){
            M3 rot=tilt(delta);
            vec3 a=-rot*arm[1],b=-rot*fore[1],h=-rot*hand[1];
            vec3 elbow=a*(shoulderY-elbowY),wrist=elbow+b*(elbowY-wristY);
            vec3 n{};
            float angle=0;
            for(const auto& plane:contacts){
                float d=plane.distance+glm::dot(plane.normal,shoulder-origin);
                if(d>.79f)continue;
                auto contact=[&](vec3 offset,float r){
                    float overlap=r-d-glm::dot(plane.normal,offset);
                    if(overlap<=0.f)return;
                    float y=shoulder.y+offset.y;
                    float above=std::max(y-plane.top,plane.bottom-y)-r;
                    if(above>.055f)return;
                    // A corner's tangent alone can overstate contact with a
                    // post the arm has passed. Test both visible faces too.
                    vec3 toward=plane.normal;
                    vec3 from=shoulder+offset-origin;
                    vec2 q=plane.corner+vec2(glm::dot(from,plane.axisX),glm::dot(from,plane.axisZ));
                    q=glm::max(q,vec2(0));
                    float ds=glm::dot(q,q);
                    if(ds>sq(r))return;
                    if(ds>.00004f){
                        toward=unit(q.x*plane.axisX+q.y*plane.axisZ);
                        overlap=r-std::sqrt(ds);
                    }
                    float turn=overlap*ease(.055f,0.f,above)/std::max(.18f,-offset.y);
                    if(turn>angle){angle=turn;n=toward;}
                };
                contact(a*.134f,.125f);            // pauldron skirt
                contact(a*.23f,.096f);
                contact(elbow,.098f);              // pleated sleeve
                contact(elbow+b*.087f,.086f);
                contact(elbow+b*.159f,.08f);       // gauntlet
                contact(wrist,.072f);
                contact(wrist+h*.076f,.053f);      // palm and thumb
                contact(wrist+h*.139f,.044f);      // hooked fingertips
            }
            if(angle<.0003f)break;
            // Slide forward or back along the surface once the sleeve
            // approaches the rib cage. Preserve as much lateral clearance
            // as the forward-facing component of the contact allows.
            vec3 axis=side?right:-right;
            float inward=-glm::dot(n,axis);
            if(inward>0.f&&inward<.95f){
                float flank=.214f-.052f*ease(.076f,.193f,std::abs(glm::dot(elbow,back)));
                float room=(armX+glm::dot(elbow,axis)-flank)/std::max(.15f,-elbow.y);
                float limit=std::max(0.f,room);
                if(angle*inward>limit){
                    vec3 tangent=n+axis*inward;
                    vec3 v=tangent*((angle-limit*inward)/(1-inward*inward))-axis*limit;
                    angle=glm::length(v);n=v/angle;
                }
            }
            delta+=n*std::min(.39f,angle);
        }
        float size=glm::length(delta);
        if(size>.98f)delta*=.98f/size;
        swing[side]=delta;
        if(size<1.e-5f)return;
        M3 rotation=tilt(delta);
        arm=rotation*arm;
        fore=rotation*fore;
        hand=rotation*hand;
    }
};
