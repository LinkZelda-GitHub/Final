#include "traversal.hpp"
#include "ridge_layout.hpp"
#include "waterway.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace zh;
namespace {
void check(bool ok,vec2 p,const char* reason){
    if(ok)return;
    std::cerr<<reason<<" at "<<p.x<<", "<<p.y<<"\n";
    throw std::runtime_error(reason);
}
void ledgeBins(){
    // The edge of the rock is in the next metre bin. Its approach ramp
    // can support the body while the planted boot is still on the soil.
    World ridgelet;
    float ground=ridge::top+.6f;
    ridgelet.terrain.push_back({{-36,-1},{4,0},{0,4},{ground,0,0},.0625f});
    ridgelet.tiles.push_back({{-34.99f,-.2f},{.8f,0},{0,.8f},{ground+.36f,0,0},1.f/.64f});
    auto test=[&]{
        vec2 near{-35.19f,0},on{-34.8f,0},far{-35.41f,0};
        check(std::abs(ridgelet.floorAt(near,ground)-ground-.075f)<.0001f,near,"lost ledge approach");
        check(ridgelet.footing(near,ground)==ground,near,"ledge extended the sole contact");
        check(ridgelet.floorAt(on,ground)==ground+.36f,on,"lost the rock");
        check(ridgelet.floorAt(far,ground)==ground,far,"inflated the rock");
    };
    test();
    ridgelet.indexPaths();
    test();
}
void coverage(const World& w){
    // Include the four sides of the playable area, cell seams, both quay
    // edges and the joints between the paved base and the distant hills.
    int land=0,river=0;
    for(int x=int(20*sceneMin.x);x<=int(20*sceneMax.x);x++)
        for(int z=int(20*sceneMin.y);z<=int(20*sceneMax.y);z++){
            vec2 p{x/20.f,z/20.f},slope;
            float h=w.terrainAt(p,&slope);
            if(std::abs(p.x)<bank&&std::abs(p.y)<50.5f){
                check(h< -999.f,p,"invisible ground in the canal");
                river++;
            }else{
                check(h>0.f&&std::isfinite(h)&&std::isfinite(glm::length(slope)),p,"missing terrain");
                land++;
            }
        }
    std::cout<<land<<" ground and "<<river<<" channel samples on a 5 cm grid\n";
}
void surfaces(const World& w){
    // Start with the triangles sent to the renderer, not the collider list.
    // A higher ridge may overlap this one, but the floor cannot be lower.
    int samples=0;
    for(const auto& block:w.blocks){
        const auto& mesh=block.second.mesh;
        for(size_t k=0;k<mesh.idx.size();k+=3){
            auto& a=mesh.v[mesh.idx[k]];
            if(a.tint.w!=Hill&&a.tint.w!=Hillside)continue;
            vec3 b=mesh.v[mesh.idx[k+1]].p,c=mesh.v[mesh.idx[k+2]].p;
            vec3 v=.37f*a.p+.22f*b+.41f*c;
            vec2 p{v.x,v.z};
            if(!sceneInside(p))continue;
            float h=w.terrainAt(p);
            check(h>=v.y-.0002f,p,"ground below visible hillside");
            if(samples%53==0){
                float all=-1000.f;
                for(const auto& f:w.terrain)all=std::max(all,f.at(p));
                check(std::abs(h-all)<.0001f,p,"spatial lookup missed a terrain facet");
            }
            samples++;
        }
    }
    check(samples>3000,{},"missing hill meshes");
    // In particular the drying terrace and the rear corner of the south
    // pagoda used to be covered by triangles from adjacent hill samples.
    int checks=0;
    for(const auto& d:w.decks){
        for(int i=-8;i<=8;i++)for(int j=-8;j<=8;j++){
            vec2 u=vec2(i,j)*d.area.half/8.01f;
            vec2 p=d.area.center+vec2(d.area.c*u.x+d.area.s*u.y,d.area.c*u.y-d.area.s*u.x);
            check(w.terrainAt(p)<=d.height+.012f,p,"soil through a deck");
            checks++;
        }
    }
    for(const auto& s:w.steps)for(int i=0;i<4*s.count;i++)for(int j=-4;j<=4;j++){
        float t=(i+.5f)*.25f*s.run;
        vec2 p=vec2(s.lower.x,s.lower.z)+s.forward*t+
               vec2(s.forward.y,-s.forward.x)*(.125f*s.width*j);
        check(w.terrainAt(p)<=s.height(t,false)+.012f,p,"soil through a stair tread");
        checks++;
    }
    std::cout<<samples<<" rendered hill faces and "<<checks<<" landing and stair samples\n";
}
void stairGeometry(const World& w){
    int count=0;
    for(const auto& run:w.steps){
        if(run.build==StairRun::Dock)continue;
        for(int i=0;i<run.count;i++)for(float f:{.03f,.24f,.50f,.79f,.98f}){
            float along=(i+f)*run.run;
            vec2 p=vec2(run.lower.x,run.lower.z)+run.forward*along;
            float top=run.height(along,false),level=run.height(along,true);
            check(!w.stairBlock(p,level,walkHeight,shinRadius),p,"stair blocks its own route");
            check(w.stairBlock(p,top-.17f,.14f,0,0).has_value(),p,"fell through a step");
            count++;
        }
    }
    // The centre of a timber stair has air below the boards. At the
    // front edge a vertical riser closes the same gap. Test both sides
    // of the rotated staircase with a point and a full capsule.
    World model;
    model.stairs({10,1,10},{11.44f,2.6f,11.92f},1.2f,8,"stone",Rock);
    model.stairs({14,2.92f,10},{16.4f,4.52f,10},1.2f,8,"wood");
    model.indexPaths();
    auto at=[](const StairRun& s,float z,float x=0.f){
        return vec2(s.lower.x,s.lower.z)+s.forward*z+vec2(s.forward.y,-s.forward.x)*x;
    };
    const auto& stone=model.steps[0];
    vec2 p=at(stone,1.35f);
    auto hit=model.stairBlock(p,lane+.08f,walkHeight);
    check(hit&&hit->area.contains(p,.001f)&&std::abs(hit->bottom-lane)<.001f&&
          std::abs(hit->top-2.f)<.001f,p,"stone stair occupies the full plinth");
    for(float x:{-.67f,.67f}){
        p=at(stone,1.35f,x);
        check(!model.stairBlock(p,lane,walkHeight)&&model.stairBlock(p,lane,walkHeight,shinRadius),
              p,"incorrect side clearance");
    }
    const auto& wood=model.steps[1];
    p=at(wood,1.35f);
    float top=wood.height(1.35f,false);
    check(!model.stairBlock(p,top-.16f,.08f)&&model.floorAt(p,lane)==lane&&
          model.footing(p,lane)==lane&&model.canStand(p,lane),p,"filled in timber underpass");
    hit=model.stairBlock(p,top-.16f,.12f);
    check(hit&&std::abs(hit->bottom-(top-.059f))<.001f,p,"timber stair underside");
    p=at(wood,1.208f);
    hit=model.stairBlock(p,top-.16f,.08f,0,0);
    check(hit&&std::abs(hit->bottom-(top-wood.rise))<.001f,p,"missing vertical riser");
    for(auto spot:std::initializer_list<vec3>{{-5.69f,3.16f,-53.43f},{-31.42f,7.96f,-5.55f},
                                               {-5.8f,6.08f,-58.78f},{6.7f,3.92f,58.4f}}){
        p={spot.x,spot.z};
        hit=w.stairBlock(p,spot.y,walkHeight,shinRadius);
        check(hit&&std::abs(hit->level-w.floorAt(p,spot.y))<.002f&&!w.canStand(p,spot.y),
              p,"body inside tower or hill stair");
    }
    p={-11.3883f,-21.12f};
    check(std::abs(w.floorAt(p,1.158f)-1.158f)<.001f&&w.canStand(p,1.158f),
          p,"passage below the tavern stairs");
    std::cout<<count<<" stair ascent and underside samples\n";
}
void lamps(const World& w){
    int arms=0;
    for(const auto& block:w.blocks)for(const auto& box:block.second.items[Box]){
        const auto& m=box.model;
        if(box.tint.w!=Lacquer||std::abs(glm::length(m[2])-.714f)>.0001f||
           std::abs(glm::length(m[0])-.084f)>.0001f)continue;
        vec3 arm=m[3];
        // Sample the overhang beyond the upright post.
        for(float sign:{-1.f,1.f}){
            vec3 q=arm+vec3(m[2])*(.42f*sign);
            vec2 p{q.x,q.z};
            bool found=false;
            for(const auto& b:w.nearFaces(p))
                if(b.area.contains(p,.001f)&&b.bottom<q.y&&b.top>q.y)found=true;
            check(found,p,"walked through lamp arm");
        }
        arms++;
    }
    check(arms>=4,{},"missing mountain guide lights");
}
void headroom(const World& w){
    // Sample the physical lintels rather than their street-level footprints.
    // The first two points are in the arcade wall and its projecting soffit.
    const vec3 parts[]={{19.401f,4.70f,13.111f},{19.401f,4.40f,13.111f},
        {11.6583f,4.414f,-9.165f},{-9.68f,7.17f,19.34f},{18.787f,3.591f,-27.707f},
        {7.694f,3.81f,-21.735f},{-5.5f,3.517f,28.89f},{7.11f,10.547f,57.44f},
        {-7.032f,3.69f,-13.505f}};
    int jumps=0;
    Weather air;
    for(size_t index=0;index<std::size(parts);index++){
        vec3 q=parts[index];
        vec2 p{q.x,q.z};
        float ceiling=1000.f;
        for(const auto& b:w.nearFaces(p))
            if(b.bottom<=q.y&&q.y<=b.top&&b.area.contains(p,.002f))ceiling=std::min(ceiling,b.bottom);
        check(ceiling<q.y,p,"unregistered upper storey, beam or lantern");
        if(index<3)continue;
        float base=w.floorAt(p,q.y-walkHeight-.4f);
        check(w.canStand(p,base),p,"blocked passage below a lintel");
        for(int rate:{24,60,144}){
            Camera c;c.eye={q.x,base+eyeHeight,q.z};
            TravelEvent event{};
            float high=base;
            for(int i=0;i<2*rate;i++){
                TraverseInput input;input.leap=i==0;
                traverse(c,w,air,input,1.f/rate,event);
                high=std::max(high,c.feet().y);
                if(!c.traverse.active())break;
            }
            check(high>base+.2f&&high+walkHeight<=ceiling+.002f,p,"jumped into a lintel");
            check(!c.traverse.active()&&std::abs(c.feet().y-base)<.002f,p,"missed landing below a beam");
            jumps++;
        }
    }
    std::cout<<jumps<<" jumps under ceilings, lintels and lamps\n";
}
void cliffSteps(const World& w){
    // The roots of these two stone flakes sit on the outside edge of the
    // terrace. Start on their rendered tops and walk towards the mountain.
    Weather air;
    for(vec3 top:std::initializer_list<vec3>{{-53.468021f,29.03958f,-18.462166f},
                                           {-52.418026f,42.96240f,-13.212189f}}){
        vec2 p{top.x,top.z};
        check(std::abs(w.footing(p,top.y)-top.y)<.001f,p,"boot buried in cliff rock");
        for(int rate:{24,60,144}){
            Camera c;c.eye=top+up(eyeHeight+1.f);c.yaw=c.bodyYaw=90.f;
            c.traverse.phase=Traverse::Air;
            TravelEvent event{};
            for(int j=0;j<rate&&c.traverse.active();j++)traverse(c,w,air,{},1.f/rate,event);
            check(!c.traverse.active()&&std::abs(c.feet().y-top.y)<.002f,p,"missed cliff rock");
            for(float sign:{1.f,-1.f}){
                for(int j=0;j<16;j++){
                    vec3 last=c.feet();
                    c.move(w,{0,0,sign},.035f,true);
                    check(!c.traverse.active()&&std::abs(c.feet().y-last.y)<.0355f,
                          p,"height jumped at the edge of a cliff rock");
                }
                if(sign>0)check(c.feet().y<top.y-.13f,p,"blocked on a stone flake");
            }
            check(glm::distance(c.feet(),top)<.003f,p,"drift across a rocky step");
        }
    }
    // Two of the other outcrops overhang a sloping earth bank. The
    // upper lip must not lift a walker still planted on the lower soil.
    for(vec2 p:std::initializer_list<vec2>{{-38.406216f,5.501052f},{-38.279217f,4.596015f}}){
        float h=w.terrainAt(p);
        check(std::abs(w.footing(p,h)-h)<.001f&&w.floorAt(p,h)<=h+.076f,
              p,"lifted off the slope beside a cliff rock");
    }
    // Approach the raised stone path sideways and jump up from its verge.
    vec2 start{-36.66f,-10.46f};
    check(w.canStand(start,w.terrainAt(start)),start,"blocked path verge");
    Camera c;c.yaw=c.bodyYaw=180;
    c.eye={start.x,w.terrainAt(start)+eyeHeight,start.y};
    c.move(w,{0,0,1},.86f,true);
    check(c.eye.z<ridge::summitZ-1.26f&&c.eye.z>start.y+.25f,
          start,"walked through the path foundation");
    TravelEvent event{};
    for(int j=0;j<90;j++){
        TraverseInput in;in.leap=j==0;in.axis={0,1};
        traverse(c,w,air,in,1.f/60,event);
        if(std::abs(c.eye.z-ridge::summitZ)<=1.09f)
            check(c.feet().y>=ridge::top-.002f,start,"jumped into the path foundation");
        if(!c.traverse.active())break;
    }
    check(!c.traverse.active()&&std::abs(c.feet().y-ridge::top)<.002f,start,"missed path after jump");
}
void rooftops(const World& w){
    // The hidden pitch must not become a second footing inside the
    // curved gables. Match points on their coping to the visible mesh.
    int checks=0;
    for(const auto& block:w.blocks){
        const auto& mesh=block.second.mesh;
        for(size_t i=0;i<mesh.idx.size();i+=3){
            const auto& v=mesh.v[mesh.idx[i]];
            if(v.tint.w!=Trim||v.p.y<7.f||v.n.y<.28f)continue;
            vec3 a=v.p,b=mesh.v[mesh.idx[i+1]].p,c=mesh.v[mesh.idx[i+2]].p;
            auto edge=[](vec3 d){
                return std::abs(d.y)<.0001f&&std::abs(glm::length(d)-.246f)<.0001f;
            };
            if(!edge(b-a)&&!edge(c-b)&&!edge(a-c))continue;
            vec3 mid=(a+b+c)/3.f;
            vec2 p{mid.x,mid.z};
            bool matched=false;
            for(const auto& tile:w.nearTiles(p))
                if(std::abs(tile.at(p)-mid.y)<.001f){matched=true;break;}
            check(matched,p,"missing gable cap");
            checks++;
        }
    }
    check(checks>500,{},"gable coverage");
    Weather air;
    // Include the exposed lip of an arcade, a narrow slot between two
    // roof slopes, garden wall, market awning, trellis and both spires.
    const vec3 spots[]={{-10.05f,9.802f,-38.1f},{6.501f,7.773f,-16.41f},
        {-8.55f,8.535f,-37.91f},{-20.16f,3.489f,-48.23f},
        {-5.969f,3.601f,-11.249f},{-11.129f,6.918f,8.531f},
        {-4.7f,32.342f,-59.65f},{6.4f,19.565f,59.3f}};
    for(float dt:{.05f,1.f/60,1.f/144}){
        for(vec3 spot:spots){
            Camera c;c.eye={spot.x,54+eyeHeight,spot.z};
            c.traverse.phase=Traverse::Air;c.traverse.velocity=up(-22.f);
            TravelEvent event{};
            for(int i=0;i<4/dt&&c.traverse.active();i++)traverse(c,w,air,{},dt,event);
            vec2 p{c.eye.x,c.eye.z};
            check(!c.traverse.active()&&std::abs(c.feet().y-spot.y)<.015f,p,"missed a rooftop landing");
            for(const auto& tile:w.nearTiles(p))
                check(tile.at(p)<=c.feet().y+.002f,p,"landed inside the roof");
        }
    }
    std::cout<<checks<<" rendered stone cap triangles and "<<3*std::size(spots)<<" rooftop landings\n";
}
void joints(const World& w){
    // Test the actual approaches from either side of the lane. The old
    // border stones had a 20-30 cm lip at their widest horizontal ring.
    int samples=0;
    for(float side:{-1.f,1.f})for(float end:{-1.f,1.f}){
        auto seam=[&](float x,float z){
            vec2 p{side*x,end*z};
            float h=w.terrainAt(p);
            for(auto step:{vec2(side*.03f,0),vec2(0,end*.03f)}){
                check(std::abs(h-w.terrainAt(p+step))<.17f,p,"abrupt garden edge");
                samples++;
            }
        };
        for(int i=0;i<525;i++)for(int j=0;j<95;j++)seam(3.68f+.03f*i,46.5f+.03f*j);
        for(int i=0;i<145;i++)for(int j=0;j<58;j++)seam(14.95f+.03f*i,54.1f+.03f*j);
        Camera c;
        for(float z:{47.71f,48.74f,49.83f}){
            vec2 p{side, end*z};
            check(waterClear(w,c.boat,p,.178f),p,"blocked arch passage");
        }
        vec2 p{side*3.21f,end*47.9f};
        check(!waterClear(w,c.boat,p,.178f),p,"swam through a gate stone");
    }
    std::cout<<samples<<" garden joints on a 3 cm grid and both water gates\n";
}
void alleys(const World& w){
    // A fall between opposed window sills or next to a bamboo clump
    // must leave at least one walking or jumping route.
    Weather air;
    const vec2 sites[]={{10.801f,17.561f},{10.801f,9.82104f},{-18.5789f,1.42108f},
        {-18.5536f,13.0864f},{18.3613f,9.98138f},{18.7063f,13.4314f}};
    for(auto start:sites){
        Camera c;c.eye={start.x,14.f+eyeHeight,start.y};
        c.traverse.phase=Traverse::Air;c.traverse.velocity=up(-22.f);
        TravelEvent event{};
        for(int i=0;i<50&&c.traverse.active();i++)traverse(c,w,air,{},.05f,event);
        vec2 p{c.eye.x,c.eye.z};
        check(!c.traverse.active()&&c.feet().y>=lane-.002f,p,"missed alley");
        auto escape=[&](bool jump){
            for(int i=0;i<16;i++){
                Camera b=c;b.yaw=b.bodyYaw=22.5f*i;
                for(int frame=0;frame<15;frame++){
                    TraverseInput in;in.axis={0,1};in.leap=jump&&frame==4;
                    if(!traverse(b,w,air,in,.05f,event))b.move(w,{0,0,1},.1075f,true);
                    if(glm::distance(p,vec2(b.eye.x,b.eye.z))>.24f)return true;
                }
            }
            return false;
        };
        check(escape(false)||escape(true),p,"trapped between the wall and garden");
    }
}
void drops(const World& w){
    Weather air;
    int count=0,grass=0;
    for(int rate:{20,60,144}){
        // Straight falls and outward impacts against the invisible boundary.
        // Reaching that boundary must leave gravity and local support intact.
        for(float x:{-58.f,-52.3f,-42.7f,-35.41f,-31.51f,-29.17f,-27.3f,-25.89f,26.58f,30.f})
            for(float z:{-65.f,-62.42f,-42.5f,-26.52f,-17.22f,ridge::summitZ,-3.17f,2.57f,
                          6.27f,21.74f,44.9f,51.24f,57.44f,62.89f,65.f}){
                Camera c;c.eye={x,54.f+eyeHeight,z};
                c.traverse.phase=Traverse::Air;
                c.traverse.velocity={x==sceneMin.x?-6.f:x==sceneMax.x?6.f:0.f,-22.f,
                                     std::abs(z)==65.f?std::copysign(6.f,z):0.f};
                TravelEvent event{};
                for(int f=0;f<rate*3&&c.traverse.active();f++){
                    traverse(c,w,air,{},1.f/rate,event);
                    vec2 p{c.eye.x,c.eye.z};
                    check(sceneInside(p)&&!c.relocation,p,"left the map or teleported");
                    check(c.feet().y>=w.terrainAt(p)-.002f,p,"fell through the ground");
                }
                vec2 p{c.eye.x,c.eye.z};
                check(!c.traverse.active()&&c.feet().y>0.f,p,"no local landing");
                if(std::abs(c.feet().y-w.terrainAt(p))<.002f)grass++;
                count++;
            }
    }
    check(grass>count/2,{},"too few hillside landings");
    std::cout<<count<<" drops at three rates, "<<grass<<" directly on terrain\n";
}
}
int main(){
    try{
        World w;w.build();
        ledgeBins();
        coverage(w);
        surfaces(w);
        stairGeometry(w);
        lamps(w);
        headroom(w);
        cliffSteps(w);
        rooftops(w);
        joints(w);
        alleys(w);
        drops(w);
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
