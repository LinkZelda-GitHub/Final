#include "world.hpp"
#include "canoe.hpp"
#include "ridge_layout.hpp"
#include "panel_ranges.hpp"
#include "showcase.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <queue>
#include <set>
#include <stdexcept>

using namespace zh;
void require(bool ok,const std::string& context){
    if(!ok)throw std::runtime_error(context);
}
void checkTime(){
    Clock c;
    c.daySeconds=120;c.hour=23.8f;c.cycle=true;
    c.tick(2);
    require(std::abs(c.hour-.2)<.001&&c.seasonTarget==1,"midnight wrap");
    c.running=false;
    float start=c.hour;
    for(int j=0;j<5;j++){
        c.choose(j);
        auto prev=c.weights();
        for(int i=0;i<240;i++){
            c.tick(.016f);
            vec4 w=c.weights();
            require(std::abs(glm::dot(w,vec4(1))-1)<.0001f,"season blend");
            require(glm::all(glm::greaterThanEqual(w,vec4(0))),"negative weight");
            require(glm::length(w-prev)<.04f,"discontinuous transition");
            prev=w;
        }
        require(c.weights()[j%4]>.999f,"season endpoint");
    }
    require(c.hour==start,"pause changes clock");
    c.hour=0;c.running=true;c.daysPerSeason=3;c.choose(0);
    for(int i=1;i<=12;i++){
        c.tick(c.daySeconds);
        require(c.seasonTarget==float(i/3%4)&&c.daysElapsed==i%3,"annual cycle");
    }
}
void checkWalkAndWeather(const World& w){
    for(float fps:{24.f,30.f,60.f,144.f}){
        App app;
        for(int i=0;i<20*fps;i++){
            float t=i/fps;
            float err=showcase(app,w,t,1/fps);
            if(err>.028f){
                std::cerr<<"Route diverges at "<<t<<" s, pos "<<app.camera.eye.x<<" / "<<app.camera.eye.z<<" err "<<err<<"\n";
                require(false,"blocked walk");
            }
            require(!app.camera.tour&&!app.camera.fly,"unexpected flight");
        }
        require(app.camera.eye.x<-13.3f,"missed moon gate");
        require(app.options.air.wet>.99f,"ground stayed dry");
        bool shown[4]={};
        for(int i=int(20*fps);i<showcaseSeconds*fps;i++){
            float t=i/fps;
            showcase(app,w,t,1/fps);
            if(t>=44){
                require(app.camera.following()&&app.camera.eye==views[0].eye,"inconsistent bridge comparison");
                shown[app.options.style]=true;
            }
        }
        require(shown[0]&&shown[1]&&shown[2]&&shown[3],"missing comparison style");
        App reel;
        for(int i=0;i<paintingSeconds*fps;i++){
            const float t=i/fps;
            require(paintingReel(reel,w,t,1/fps)<.028f,"blocked art walk");
            require(reel.camera.fly==(t>=5&&t<11),"wrong painting camera");
            require(reel.options.style==(t<8?2:3),"wrong painting mode");
        }
    }
    Weather a;
    a.choose(3);a.angle=90.f;
    for(int i=0;i<180;i++)a.tick(1.f/30);
    require(a.rain==1&&a.wet==1&&a.cloud==1&&a.drift.y>5,"rain transition");
    a.choose(0);
    for(int i=0;i<90;i++)a.tick(1.f/30);
    require(a.rain==0&&a.wet>.5f,"puddles disappeared too soon");
    for(int i=0;i<720;i++)a.tick(1.f/30);
    require(a.wet==0,"road failed to dry");
    Camera c;c.jump(startView);
    auto start=c.eye;
    for(int i=0;i<320;i++){
        c.move(w,{0,0,1},.05f);
        require(std::abs(c.eye.y-start.y)<1.e-5f,"head bob on level ground");
    }
    require(c.eye.z<start.z-15.95f&&!c.fly&&!c.tour,"initial W movement");
    c.fov=70.f;c.jump(0);
    require(c.fov==70.f,"landmark changed field of view");
    c.toggleTour(w);c.move(w,{0,0,1},.12f);
    require(!c.tour&&!c.fly&&c.traverse.flying()&&std::abs(c.eye.x)<.001f,
            "leaving tour did not restore gravity over the river");
    c.jump(startView);
    for(float s:{-1.f,1.f})for(float z:docks){
        if(z==9.8f&&s>0)continue;
        c.eye={s*4.45f,lane+eyeHeight,z};c.yaw=-90*s;
        c.move(w,{0,0,1},2.4f);
        require(c.eye.y<eyeHeight+.55f&&std::abs(c.eye.x)>2.53f,"dock step "+std::to_string(s)+" at "+std::to_string(z));
    }
}
void checkGeometry(const World& w){
    auto check=[](const Mesh& m){
        for(auto i:m.idx)require(i<m.v.size(),"mesh index range");
        for(auto& v:m.v){
            require(std::isfinite(glm::length(v.p)),"invalid vertex");
            require(std::abs(glm::length(v.n)-1.f)<.01,"invalid normal");
        }
    };
    size_t triangles=0,items=0;
    for(auto& m:w.shapes)check(m);
    auto lantern=roundedShape(Shade,24,12);
    require(lantern.v.size()==25*13&&lantern.idx.size()==24*12*6,"lantern grid reuse");
    for(int y=0;y<=12;y++){
        auto& a=lantern.v[y];auto& b=lantern.v[24*13+y];
        require(glm::length(a.p-b.p)<1.e-5f&&a.uv.x==0.f&&b.uv.x==1.f,"lantern UV seam");
    }
    auto pole=roundedShape(Rod,8,1);
    require(pole.v.size()==38&&pole.idx.size()==8*12,"pole cap reuse");
    for(size_t i=0;i<pole.idx.size();i+=3){
        const auto& a=pole.v[pole.idx[i]];
        vec3 b=pole.v[pole.idx[i+1]].p,c=pole.v[pole.idx[i+2]].p;
        require(glm::dot(glm::cross(b-a.p,c-a.p),a.n)>0,"pole winding");
    }
    std::set<int> lamps;
    int carvingVertices=0,paperVertices=0;
    for(auto& entry:w.blocks){
        auto& b=entry.second;
        check(b.mesh);
        for(const auto& vertex:b.mesh.v){
            int s=int(vertex.tint.w+.5f);
            if(s==Tablet){
                require(vertex.n.z*vertex.p.z>0.f,"inward bridge inscription");
                ++carvingVertices;
            }
            if(s==100+Glow)++paperVertices;
        }
        triangles+=b.mesh.idx.size()/3;
        for(int i=0;i<ShapeCount;i++){
            for(auto& item:b.items[i]){
                require(std::abs(glm::determinant(item.model))>1.e-10f,"singular transform");
                if(i==Shade){
                    require(item.hinge.y>item.model[3].y,"lamp detached from suspension");
                    int print=int(item.hinge.w);
                    require(print>=PlumSpray&&print<49,"invalid calligraphy cell");
                    lamps.insert(print);
                }
                triangles+=w.shapes[i].idx.size()/3;
                items++;
            }
        }
    }
    require(items>1000&&w.lights.size()>50,"incomplete world");
    for(int print:{int(FortuneMark),int(MoonMark),int(LotusMark),int(RiverWaves),
                   int(PlumSpray),int(PlainPaper),22,30})
        require(lamps.count(print)!=0,"missing lantern motif");
    require(carvingVertices==8&&paperVertices>0,"missing bridge inscription or floating lights");
    std::cout<<items<<" instances, "<<triangles<<" triangles, "<<w.lights.size()<<" lights\n";
}
void checkPanels(const World& w){
    TownPanels panels(w);
    size_t vertex=0,index=0;
    for(const auto& entry:w.blocks){
        const auto& m=entry.second.mesh;
        for(auto i:m.idx)
            require(index<panels.mesh.idx.size()&&panels.mesh.idx[index++]==vertex+i,
                    "panel merge altered draw order");
        vertex+=m.v.size();
    }
    require(vertex==panels.mesh.v.size()&&index==panels.mesh.idx.size(),"panel count");
    int full=0,coarse=0;
    Weather gust;gust.wind=3;gust.choose(3,true);
    auto swing=2.f*sinf(.5f*.137f*gust.speed());
    for(const auto& part:panels.ranges){
        require(part.full.first==full&&part.coarse.first==coarse,"gap between panel spans");
        int end=full+part.full.count,limit=coarse+part.coarse.count;
        require(end<=int(index)&&limit<=int(panels.coarse.size())&&end%3==0&&limit%3==0,"panel span");
        for(;full<end;full++){
            auto i=panels.mesh.idx[full];
            if(coarse<limit&&panels.coarse[coarse]==i)++coarse;
            const auto& v=panels.mesh.v[i];
            int tag=int(v.tint.w+.5f);
            float travel=tag>=100?.021f+.011f*gust.speed():0.f;
            if(v.hook.y>0.f){
                float extra=tag%100==SilkFringe?.336f*v.uv.y*sinf(.54f):0.f;
                travel+=(extra+swing)*glm::distance(v.p,v.hook);
            }
            vec3 required=glm::abs(v.p-part.center)+vec3(travel);
            require(glm::all(glm::lessThanEqual(required,part.extent)),"moving panel escaped culling bounds");
        }
        require(coarse==limit,"reflection span reorders triangles");
    }
    require(full==int(index)&&coarse==int(panels.coarse.size())&&coarse>0&&coarse<full,
            "incomplete panel stream");
}
void checkPaths(const World& w){
    // Flood-fill a 20 cm grid. Bridge rails and shop corners are solid even at sprint speed.
    constexpr int nx=605,nz=665; // Include the western mountain and both tower galleries.
    std::vector<int> grid(nx*nz);
    auto xy=[](int index){return vec2((index%nx-nx/2)*.2f,(index/nx-nz/2)*.2f);};
    auto index=[](vec2 p){return (nz/2+int(roundf(p.y*5)))*nx+nx/2+int(roundf(p.x*5));};
    std::vector<float> elevation(grid.size());
    for(int i=0;i<int(grid.size());i++){
        vec2 p=xy(i);
        elevation[i]=w.floorAt(p,ground(p));
        grid[i]=w.canStand(p,elevation[i])?1:0;
    }
    std::queue<int> todo;
    todo.push(index({views[startView].eye.x,views[startView].eye.z}));
    int n=0;
    while(!todo.empty()){
        int p=todo.front();todo.pop();
        if(grid[p]!=1)continue;
        n++;grid[p]=2;
        require(p>=nx&&p+nx<int(grid.size())&&p%nx>0&&p%nx<nx-1,"world exceeded grid");
        for(int d:{1,-1,nx,-nx})
            if(grid[p+d]==1&&std::abs(elevation[p]-elevation[p+d])<=.221f)
                todo.push(p+d);
    }
    auto target=[&](vec2 p){
        if(grid[index(p)]!=2){
            std::cerr<<"Inaccessible "<<p.x<<", "<<p.y<<"\n";
            require(false,"missing route");
        }
    };
    std::cout<<n*.04f<<" m2 accessible, "<<std::count(grid.begin(),grid.end(),1)*.04f<<" m2 isolated\n";
    for(float z:bridges){
        for(float x=-reach;x<reach;x+=.09f){
            require(w.walkable({x,z}),"blocked bridge");
            require(std::abs(ground({x,z})-ground({x+.05f,z}))<.05,"bridge step");
        }
        target({0,z});
        require(!w.walkable({0,z+bridgeWidth(z)}),"bridge railing");
    }
    for(float s:{-1.f,1.f}){
        for(float z:{-44.f,-35.f,-19.f,-7.f,8.f,22.f,32.f,44.f}){
            target({s*4.93f,z});
            target({s*(z==-7.f&&s>0?17.4f:14.03f),z});
        }
    }
    // The individual ridge, tower and boat tests start at these approaches.
    // Verify the link from the ordinary spawn with all shop doors closed.
    for(const auto& pier:piers)target(pier.shore());
    for(float gate:{ridge::north.gate,ridge::south.gate})target({ridge::alleyX,gate});
    for(float side:{-1.f,1.f})target({side*5.457f,side*41.50f});
    for(auto& entry:w.doors)
        target(vec2(entry.sill.x,entry.sill.z)+vec2(-entry.axis.y,entry.axis.x)*1.2f);
    for(float side:{-1.f,1.f}){
        target({side*10,side>0?33.52f:-13.8f});
        target({0,side*46.83f});
        for(float x:{-5.457f,5.457f})target({x,49.25f*side});
    }
    for(auto& v:views){
        vec2 p(v.eye.x,v.eye.z);
        if(v.fly)continue;
        require(w.walkable(p),std::string("invalid spawn ")+v.name);
        target(p);
        require(std::abs(ground(p)+eyeHeight-v.eye.y)<.001f,"wrong camera height");
    }
    for(float x=-22;x<=22;x+=2)for(float z=-49;z<49;z+=2)
        require(w.walkable(w.nearestPath({x,z})),"unsafe landing");
    Camera c;c.jump(0);
    c.move(w,{0,0,1},12.f);
    require(c.eye.z>25.8f,"tunneling");
    c.toggleFlight(w);c.move(w,{0,1,0},67);
    require(std::abs(c.eye.y-63)<.001f,"flight bounds");
    c.toggleFlight(w);
    require(!c.fly&&w.walkable({c.eye.x,c.eye.z}),"flight to walk");
    for(int k=0;k<720;k++){
        c.cruise(.1f);
        require(std::isfinite(glm::length(c.forward())),"tour orientation");
        require(c.eye.y>ground({c.eye.x,c.eye.z})+.33f,"tour intersects bridge");
    }
}
int main(){
    try{
        checkTime();
        World w;w.build();
        checkGeometry(w);checkPanels(w);checkPaths(w);checkWalkAndWeather(w);
        std::cout<<"All world checks passed\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}

