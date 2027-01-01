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

        // Clearance along a box face is still valid when the nearest
        // point has just changed to a corner. In particular, the ends
        // of successive rail segments must not read as a row of walls.
        bool cornerClear(vec3 offset,float r)const{
            return corner.x>0&&corner.y>0&&
                (corner.x+glm::dot(offset,axisX)>r||corner.y+glm::dot(offset,axisZ)>r);
        }
        float across(float forward)const{
            if(corner.x<=0||corner.y<=0)return 1.f;
            float side2=sq(distance)*std::max(0.f,1.f-sq(forward));
            return ease(sq(.218f),sq(.124f),side2);
        }
    };
    std::vector<Plane> contacts;
    vec2 retreat{1};
    vec2 fit{1,0};
    vec3 origin{},lean{},swing[2]{},right{},back{};
    float decay=0,turnLimit=0;

    void gather(const Obstacle& o,float bottom,float top){
        top/=travelerScale;bottom/=travelerScale;
        if(top<origin.y+.031f||bottom>origin.y+1.59f)return;
        vec2 d=groundPoint(origin)-o.center;
        vec2 local(o.c*d.x-o.s*d.y,o.s*d.x+o.c*d.y);
        vec2 delta=(local-glm::clamp(local,-o.half,o.half))/travelerScale;
        float d2=glm::dot(delta,delta);
        if(d2<1.e-8f||d2>sq(1.25f))return;
        float len=std::sqrt(d2);
        vec3 n{o.c*delta.x+o.s*delta.y,0,o.c*delta.y-o.s*delta.x};
        vec3 xAxis{o.c,0,-o.s},zAxis{o.s,0,o.c};
        contacts.push_back({unit(n),len,bottom,top,
                        unit(xAxis)*glm::sign(delta.x),unit(zAxis)*glm::sign(delta.y),glm::abs(delta)});
    }

    // A narrow rail or parapet changes where a foot can carry weight.
    // Its centre line is also the vertical sampling path when part of
    // the boot hangs over a drop. Keep all lengths in bind units.
    struct Coping {
        vec3 normal{};
        float weight=0,offset=0,half=0;
        void inspect(const Obstacle& o,vec3 feet,float top){
            float width=std::min(o.half.x,o.half.y);
            float error=std::abs(top-feet.y*travelerScale);
            float amount=ease(.163f,.077f,width)*ease(.164f,.033f,error);
            if(amount<=weight||!o.contains(groundPoint(feet),.012f))return;
            normal=o.half.x<o.half.y?vec3(o.c,0,-o.s):vec3(o.s,0,o.c);
            offset=glm::dot(groundPoint(feet)-o.center,vec2(normal.x,normal.z))/travelerScale;
            weight=amount;
            half=width/travelerScale;
        }
        vec3 rest(vec3 ordinary,M3 basis,float side) const {
            if(weight==0)return ordinary;
            vec3 right=basis[0],front=-basis[2];
            float a=glm::dot(right,normal),b=glm::dot(front,normal);
            // Stagger the feet along the cap when facing along it. Across
            // the beam, put the middle of each sole over the support.
            float shift=.010f-.050f*a*a;
            float step=.124f*sq(sq(a))+.232f*a*b;
            return ordinary+weight*(side*(right*shift-front*step)-front*(.057f*b*b)-normal*offset);
        }
        vec3 place(vec3 p,vec3 origin,float yaw)const{
            if(weight==0)return p;
            vec3 forward{sinf(yaw),0,-cosf(yaw)};
            float d=glm::dot(p+forward*.063f-origin,normal)+offset;
            float margin=std::max(.034f,half-.024f);
            return p+normal*(weight*(glm::clamp(d,-margin,margin)-d));
        }
        vec3 support(vec3 p,vec3 origin)const{
            if(weight<=0)return p;
            return p-normal*(glm::dot(p-origin,normal)+offset);
        }
    } coping;
    bool perched=false,tiled=false,aboard=false,platform=false;
    vec2 keel{},bow{};
    void onCanoe(const Canoe& boat,vec3 feet){
        aboard=std::abs(canoeTop(boat,groundPoint(feet),canoeSole)-feet.y*travelerScale)<.018f;
        if(aboard){keel=boat.center;bow=boat.forward();}
    }
    // The collision envelope spans the open boat. For the feet, sample
    // the actual planks, seat, foot brace and curved trim in canoeMesh.
    float deck(vec3 p)const{
        vec2 q=groundPoint(p)-keel;
        float z=-glm::dot(q,bow);
        float along=std::min(std::abs(z),1.308f);
        float across=std::abs(q.x*bow.y-q.y*bow.x);
        float t=along/1.308f,t2=t*t;
        float half=.408f-.174f*t2-.168f*t2*t2;
        if(along>.844f){
            float strip=.9f+.111f*glm::clamp(std::round((along-.9f)/.111f),0.f,3.f);
            return .260f+.179f*std::pow(strip/1.308f,3.71f);
        }
        if(across>.89f*half)return .24f+.179f*std::pow(t,3.71f);
        if(std::abs(z-.105f)<.122f)return .24f;
        // canoeMesh uses negative Z towards the bow. Its two braces
        // span only the middle of the hull, clear of the planks.
        if(across<=.576f*.5f&&std::abs(along-.707f)<=.054f*.5f)
            return .138f+.0926f*.5f;
        // Planks 6..15 of the 22 rib intervals. Account for the 5 mm
        // seams and the two lower heel boards fore of interval 8.
        constexpr float pitch=2.f*1.308f/22.f;
        if(across<=.57f*.5f&&along<5*pitch){
            float board=std::floor(z/pitch);
            if(std::abs(z-(board+.5f)*pitch)<=.5f*(pitch-.005f))
                return (board< -3.f?.0748f:.078f)+.025f*.5f;
        }
        return .063f+.179f*std::pow(t,3.71f);
    }
    // The walkable street may be only a few centimetres below a sill.
    // Match the actual surface under the pelvis, not a minimum drop.
    std::optional<Obstacle> cap;

    // Share one neighbourhood query between the feet, knees and sleeves.
    // Project in bind units so a wall has exactly the same location for
    // the landing planner and the upper-body contact pass.
    void scan(const World* world,vec3 root){
        contacts.clear();
        coping={};
        perched=tiled=aboard=platform=false;
        cap.reset();
        origin=root;
        if(!world)return;
        vec2 p=groundPoint(root);
        float surface=root.y*travelerScale;
        if(surface>.035f&&std::abs(surface-lane)>.025f){
            perched=std::abs(world->floorAt(p,surface)-surface)>.035f;
            if(!perched)for(const auto& deck:world->nearDecks(p)){
                if(std::abs(deck.height-surface)<.006f&&deck.area.contains(p,.001f)){
                    platform=true;
                    break;
                }
            }
        }
        if(perched)for(const auto& tile:world->nearTiles(p)){
            if(std::abs(tile.at(p)-surface)<.035f){tiled=true;break;}
        }
        auto nearby=[&](const Obstacle& o,float bottom,float top){
            if(perched){
                top=barrierTop(o,top,p);
                coping.inspect(o,root,top);
                if(std::abs(top-surface)<.012f&&o.contains(p,.012f))cap=o;
            }
            gather(o,bottom,top);
        };
        for(const auto& o:world->nearWalls(p))nearby(o,lane,lane+o.height);
        for(const auto& b:world->nearBarriers(p))nearby(b.area,b.bottom,b.top);
        for(const auto& b:world->nearFaces(p))nearby(b.area,b.bottom,b.top);
        for(const auto& d:world->doors)for(int side:{-1,1}){
            Obstacle leaf=d.leaf(side);
            leaf.half.y=.076f; // The two brass pulls stand proud of the panel.
            gather(leaf,d.sill.y,d.sill.y+d.height);
        }
    }
    // The moored skiff can be called to any landing. Its gunwale has
    // a convex quartic profile. A tangent at the nearest point gives
    // the arms one stable plane, including at the taper towards the bow.
    void gunwale(const Canoe& boat){
        vec2 p=groundPoint(origin);
        vec2 delta;
        if(canoeTop(boat,p,.823f,&delta)<-1.f)return;
        float length=glm::length(delta);
        if(length<.0001f)return;
        vec3 n=vec3(delta.x,0,delta.y)/length;
        float d=length/travelerScale;
        contacts.push_back({n,d,-.107f/travelerScale,.47f/travelerScale,n,vec3(0),{d,0}});
    }
    // Bias the next stance slightly away from each obstruction. The
    // tangent of a wall remains free, even when the toe is almost touching.
    vec3 stance{};
    float stop=0,face=0;
    // A runner passes a row of posts along a single line. The closest
    // corner changes at every gap, so using its normal to steer the hips
    // would turn each short opening into a separate sideways step.
    vec3 flank{};
    void followEdge(const Plane& p,vec3 travel,float speed){
        if(speed<.52f||p.top<origin.y+.21f||p.bottom>origin.y+1.47f)return;
        float run=ease(.52f,2.1f,speed);
        auto side=[&](vec3 n,float d,float end){
            if(d<.15f||d>.43f)return;
            float parallel=ease(.42f,.08f,std::abs(glm::dot(n,travel)));
            if(parallel<=0)return;
            // Look both ahead and back in the direction of travel.
            // Hold a straight line through short gaps and release it
            // continuously at a long gap or the far end of the wall.
            float w=ease(1.18f,.50f,end)*parallel*run*ease(.15f,.217f,d);
            float deficit=(.401f-d)*w;
            flank+=n*std::max(0.f,deficit-glm::dot(flank,n));
        };
        side(p.axisX,p.corner.x,p.corner.y);
        side(p.axisZ,p.corner.y,p.corner.x);
    }
    void approachWall(vec3 front,vec3 travel,float speed=0){
        flank=vec3(0);
        stop=face=0;
        stance=vec3(0);
        for(const auto& p:contacts){
            followEdge(p,travel,speed);
            if(p.bottom>origin.y+.70f)continue;
            float d=p.distance;
            float approach=-glm::dot(p.normal,travel);
            float facing=-glm::dot(p.normal,front);
            // The last riser or a low platform can leave the contact list
            // halfway through push-off. Unload it progressively so the
            // trailing heel does not spring up on that one frame.
            float weight=ease(.031f,.33f,p.top-origin.y)*ease(.70f,.48f,p.bottom-origin.y);
            stop=std::max(stop,weight*ease(1.15f,.245f,d)*ease(.15f,.85f,approach)*p.across(approach));
            face=std::max(face,weight*ease(.66f,.245f,d)*ease(.10f,.93f,facing)*p.across(facing));
            float target=.278f+.038f*std::max(0.f,facing);
            float shift=-softMin(d-target,0.f,.061f);
            stance+=p.normal*std::max(0.f,shift-glm::dot(stance,p.normal));
        }
        // Let the next foot land under the displaced hip. Keep most of
        // the correction at the shoulder so a loaded ankle needn't skid.
        float lateral=glm::length(flank);
        if(lateral>.0001f){
            vec3 n=flank/lateral;
            float shift=std::min(.086f,.64f*lateral)-glm::dot(stance,n);
            stance+=n*std::max(0.f,shift);
        }
    }
    // Keep the entire toe cap and the heel on the walker's side. Use
    // the support function of the elongated welt and include the ankle
    // guard. Plan the landing with a soft margin well before contact.
    vec3 roomForBoot(vec3 anchor,float angle,bool plan)const{
        if(contacts.empty())return anchor;
        vec3 forward{sinf(angle),0,-cosf(angle)};
        for(int pass=0;pass<2;pass++){
            bool changed=false;
            for(const auto& p:contacts){
                if(p.bottom>origin.y+.70f)continue;
                vec3 offset=anchor-origin,normal=p.normal;
                auto push=[&](vec3 n,float d){
                    float f=std::max(0.f,-glm::dot(forward,n));
                    float pad=(plan?.144f:.119f)+(plan?.162f:.159f)*f;
                    float gap=d+glm::dot(offset,n)-pad;
                    return plan?-softMin(gap,0.f,.093f):std::max(-gap,0.f);
                };
                float shift=push(normal,p.distance);
                if(shift<=0.f)continue;
                // At a corner the next landing can already be beyond
                // the end post. Take the shortest separating projection
                // so the post does not block the entire first tread.
                if(p.corner.x>0&&p.corner.y>0){
                    float x=push(p.axisX,p.corner.x),z=push(p.axisZ,p.corner.y);
                    if(x<shift){normal=p.axisX;shift=x;}
                    if(z<shift){normal=p.axisZ;shift=z;}
                }
                if(shift>0.f){
                    anchor+=normal*shift;
                    changed=true;
                }
            }
            if(!changed||plan)break;
        }
        return anchor;
    }
    // The walk cylinder does not cover a tucked, leading boot during
    // a leap. Keep both ends of the shoe out of the wall and retract the
    // toes slightly downhill when landing beside a steep triangle.
    vec3 airborneFoot(const World& world,vec3 ankle,M3 boot)const{
        for(float z:{-.145f,.023f}){
            vec3 v=boot*vec3(0,-.031f,z);
            for(const auto& plane:contacts){
                vec3 p=ankle+v;
                if(p.y<plane.bottom-.051f||p.y>plane.top+.051f)continue;
                float gap=plane.distance+glm::dot(p-origin,plane.normal)-.064f;
                if(gap>=.034f||plane.cornerClear(p-origin,.066f))continue;
                ankle-=plane.normal*softMin(gap,0.f,.034f);
            }
        }
        for(int i=0;i<3;++i){
            float high=0.f;
            vec2 normal{};
            vec3 edge{};
            for(float z:{-.164f,-.062f,.042f}){
                vec3 p=ankle+boot*vec3(0,-ankleY,z);
                vec2 gradient;
                float h=world.terrainAt(groundPoint(p),&gradient)/travelerScale;
                if(h-p.y>high){high=h-p.y;normal=gradient;edge=p;}
            }
            if(high<.002f)break;
            float grade=glm::length(normal);
            vec3 retreat=horizontal(origin-edge);
            float reach=glm::length(retreat);
            if(i<2&&grade>.58f&&glm::dot(retreat,vec3(normal.x,0,normal.y))<0){
                ankle-=vec3(normal.x,0,normal.y)*(std::min(.14f,high/grade)/grade);
            }else if(i<2&&high>.065f&&reach>.012f){
                // The top of a sharp cliff can be flat. Pull the leading
                // toe back across its lip instead of following that normal.
                ankle+=retreat*std::min(1.f,.103f/reach);
            }else{
                ankle.y+=std::min(.19f,high);
                break;
            }
        }
        return ankle;
    }
    vec3 prepare(vec3 center,M3 body,float dt){
        right=body[0];back=body[2];
        // Ease out of a lean after passing the end post. The support plane
        // remains a hard limit on approach even when a frame takes longer.
        decay=dt>0?std::exp(-25.f*dt):0.f;
        turnLimit=dt>0?12.f*dt:1.f;
        vec3 previous=lean;
        lean*=decay;
        float extra=glm::length(flank);
        if(extra>.0001f){
            vec3 outward=flank/extra;
            float deficit=extra-glm::dot(center+lean-origin,outward);
            lean+=outward*std::max(0.f,deficit);
        }
        for(int pass=0;pass<2;pass++)for(const auto& plane:contacts){
            float side=std::abs(glm::dot(body[0],plane.normal));
            float reach=.362f+.036f*side;
            float gap=plane.distance+glm::dot(plane.normal,center+lean-origin);
            float active=ease(.18f,.56f,plane.top-origin.y);
            if(pass==0){
                // Start moving the shoulders away before the sleeve hits
                // the face. Measure from the free pose so this margin
                // cannot accumulate on every iteration or frame.
                float bias=glm::dot(plane.normal,lean);
                float want=-softMin(gap-bias-reach,0.f,.205f)*active;
                if(want>0)lean+=plane.normal*std::max(0.f,want-bias);
            }else if(gap<reach)lean+=plane.normal*((reach-gap)*active);
        }
        float length=glm::length(lean);
        if(length>.197f)lean*=.197f/length;
        // Opposite corners in a tight passage can trade priority as the
        // nearer corner recedes. Follow the turn of the body continuously.
        vec3 change=lean-previous;
        float step=dt*4.75f;
        if(dt>0&&glm::dot(change,change)>sq(step))
            lean=previous+unit(change)*step;
        return lean;
    }

    // The knee travels on a circle perpendicular to the hip-to-ankle
    // line. If the armour would touch a post, rotate the pole along that
    // circle. This changes neither bone length nor the locked ankle.
    vec3 clearKnee(vec3 center,vec3 axis,vec3 pole,float bend,float side,float& turn)const{
        float previous=turn;
        turn*=decay;
        if(bend<.012f)return pole;
        vec3 tangent=glm::cross(axis,pole);
        for(const auto& p:contacts){
            if(p.bottom>center.y+.22f||p.top<center.y-.22f)continue;
            float gap=p.distance+glm::dot(center-origin,p.normal);
            if(gap>bend+.18f||p.cornerClear(center-origin,.18f+bend))continue;
            float x=bend*glm::dot(pole,p.normal),y=bend*glm::dot(tangent,p.normal);
            float rest=gap+x;
            float want=.133f;
            if(rest>want+.038f)continue;
            // Take up some clearance in advance instead of snapping from
            // straight ahead to a splayed knee at the point of impact.
            float required=x-softMin(rest-want,0.f,.038f);
            if(x*cosf(turn)+y*sinf(turn)>=required)continue;
            float radius=std::sqrt(x*x+y*y);
            if(radius<.001f)continue;
            float mid=atan2f(y,x),arc=acosf(glm::clamp(required/radius,-1.f,1.f));
            float left=angleDiff(mid-arc,0),right=angleDiff(mid+arc,0);
            float bias=turn+.038f*side;
            turn=std::abs(left-bias)<std::abs(right-bias)?left:right;
            turn=glm::clamp(turn,-.82f,.82f);
        }
        turn=glm::clamp(turn,previous-turnLimit,previous+turnLimit);
        if(std::abs(turn)<.0001f)return pole;
        return pole*cosf(turn)+tangent*sinf(turn);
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
            if(p.top>origin.y+.49f&&p.distance<=.84f)room=std::min(room,std::max(.12f,p.distance-.012f));
        fit.x=std::min(room,glm::mix(room,fit.x,dt>0?std::exp(-17.f*dt):0.f));
        // The unbobbing view can be above and behind the neck when the
        // walker leans uphill. Keep the open seam below the lower frame
        // edge, including at maximum pitch and vertical field of view.
        vec3 collar=pose[Chest]({0,1.416f,-.012f})-origin;
        float angle=glm::radians(pitchLimit+maxFov*.5f-90.f);
        fit.y=glm::clamp(tanf(angle)*(eyeHeight/travelerScale-collar.y)+.14f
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
    void avoid(int side,vec3 shoulder,M3& arm,M3& fore,M3& hand,float maxChange=2.f){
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
        vec3 step=delta-swing[side];
        if(glm::dot(step,step)>sq(maxChange))delta=swing[side]+unit(step)*maxChange;
        swing[side]=delta;
        if(glm::dot(delta,delta)<1.e-10f)return;
        M3 rotation=tilt(delta);
        arm=rotation*arm;
        fore=rotation*fore;
        hand=rotation*hand;
    }
};
