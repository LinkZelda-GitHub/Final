#include "interface.hpp"
#include "controls.hpp"
#include "preferences.hpp"
#include "exploration.hpp"
#include "movement.hpp"
#include "journey.hpp"
#include "ascent.hpp"
#include "river_trip.hpp"
#include "bell.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <cstdlib>
#include <cmath>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement=1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
}
#endif

namespace fs=std::filesystem;
using namespace zh;
namespace {
struct Args {
    int w=1440,h=810,view=startView,frames=1,filmRate=0;
    bool customPosition=false,airborne=false,userScale=false,resetKeys=false;
    float altitude=0;
    bool facing=false,inspect=false;
    float heading=0,walkSeconds=0,floorHint=lane;
    bool openDoors=false,sailing=false,powerStroke=false;
    float cycle=0.f,bellAge=-1.f;
    glm::vec4 pose{};
    glm::vec2 target{};
    bool pick=false;
    bool smoke=false,showUI=false,benchmark=false,route=false,hidden=false;
    bool ascent=false,river=false,quay=false;
    int peak=0;
    bool profile=false,travelerFilm=false,paintingFilm=false,exploreFilm=false,movementFilm=false,journeyFilm=false;
    std::string path,model,gallery;
};
int number(const char* s,int lo,int hi){
    int value=std::stoi(s);
    if(value<lo||value>hi)throw std::runtime_error("Out-of-range value "+std::string(s));
    return value;
}
float decimal(const char* s){
    size_t end=0;
    float value=std::stof(s,&end);
    if(!std::isfinite(value)||s[end])throw std::runtime_error("Invalid number "+std::string(s));
    return value;
}
Args arguments(int argc,char** argv,App& app){
    Args a;
    bool explicitQuality=false;
    float mist=-1;
    for(int i=1;i<argc;i++){
        std::string arg=argv[i];
        auto next=[&](){
            if(++i>=argc)throw std::runtime_error("Missing argument after "+arg);
            return argv[i];};
        if(arg=="--shot"){a.path=fs::absolute(next()).string();a.hidden=true;}
        else if(arg=="--gallery"){a.gallery=fs::absolute(next()).string();a.hidden=true;a.showUI=true;}
        else if(arg=="--stream"){a.hidden=true;a.filmRate=number(next(),1,120);}
        else if(arg=="--traveler")a.travelerFilm=true;
        else if(arg=="--painting")a.paintingFilm=true;
        else if(arg=="--explore")a.exploreFilm=true;
        else if(arg=="--motion")a.movementFilm=true;
        else if(arg=="--journey")a.journeyFilm=true;
        else if(arg=="--ascent")a.ascent=true;
        else if(arg=="--river")a.river=true;
        else if(arg=="--quay")a.quay=true;
        else if(arg=="--foothill")a.peak=1;
        else if(arg=="--summit")a.peak=2;
        else if(arg=="--detail"){
            app.options.detailHeight=glm::clamp(decimal(next()),.1f,1.85f)*travelerScale;
            app.options.detailDistance=glm::clamp(decimal(next()),.42f,5.2f);
        }
        else if(arg=="--smoke"){a.smoke=true;a.hidden=true;a.w=640;a.h=360;}
        else if(arg=="--benchmark"){a.benchmark=true;a.hidden=true;a.frames=number(next(),1,10000);}
        else if(arg=="--route")a.route=true;
        else if(arg=="--profile")a.profile=true;
        else if(arg=="--size"){a.w=number(next(),320,7680);a.h=number(next(),200,4320);}
        else if(arg=="--quality"){app.options.quality=Quality(number(next(),0,2));explicitQuality=true;}
        else if(arg=="--third")app.camera.thirdPerson=true;
        else if(arg=="--inspect")a.inspect=true;
        else if(arg=="--first")app.camera.thirdPerson=false;
        else if(arg=="--no-body")app.options.firstBody=false;
        else if(arg=="--face"){a.heading=decimal(next());a.facing=true;}
        else if(arg=="--distance")app.camera.followDistance=glm::clamp(decimal(next()),followMin,followMax);
        else if(arg=="--steps")a.walkSeconds=glm::clamp(decimal(next()),0.f,30.f);
        else if(arg=="--fov")app.camera.fov=float(number(next(),int(minFov),int(maxFov)));
        else if(arg=="--view")a.view=number(next(),1,int(views.size()))-1;
        else if(arg=="--floor")a.floorHint=decimal(next());
        else if(arg=="--open-doors")a.openDoors=true;
        else if(arg=="--ring")a.bellAge=glm::clamp(decimal(next()),0.f,9.f);
        else if(arg=="--stroke"){a.cycle=decimal(next());a.powerStroke=true;}
        else if(arg=="--walk"||arg=="--eye"||arg=="--canoe"){
            a.sailing=arg=="--canoe";
            a.airborne=arg=="--eye";
            a.pose.x=decimal(next());
            if(a.airborne)a.altitude=decimal(next());
            for(int j=1;j<4;j++)a.pose[j]=decimal(next());
            a.customPosition=true;
        }
        else if(arg=="--weather")app.options.air.choose(number(next(),0,Weather::count-1),true);
        else if(arg=="--mist")mist=glm::clamp(decimal(next()),0.f,1.4f);
        else if(arg=="--wind")app.options.air.wind=std::clamp(decimal(next()),0.f,3.f);
        else if(arg=="--direction")app.options.air.angle=decimal(next());
        else if(arg=="--style")app.options.style=number(next(),0,3);
        else if(arg=="--ink-tint")app.options.inkTint=glm::clamp(decimal(next()),0.f,1.f);
        else if(arg=="--oil-size")app.options.art[3].softness=glm::clamp(decimal(next()),0.f,1.f);
        else if(arg=="--oil-relief")app.options.art[3].depth=glm::clamp(decimal(next()),0.f,1.f);
        else if(arg=="--debug")app.options.debug=number(next(),0,6);
        else if(arg=="--season")app.clock.seasonTarget=app.clock.season=float(number(next(),0,3));
        else if(arg=="--hour")app.clock.hour=fmodf(decimal(next()),24.f);
        else if(arg=="--sun")app.options.sunAngle=decimal(next());
        else if(arg=="--aperture")app.options.aperture=glm::clamp(decimal(next()),0.f,1.f);
        else if(arg=="--focus")app.options.focus=glm::clamp(decimal(next()),.65f,21.f);
        else if(arg=="--fill")app.options.skyFill=glm::clamp(decimal(next()),.45f,1.8f);
        else if(arg=="--time")app.time=decimal(next());
        else if(arg=="--tour"){app.camera.tour=true;app.camera.tourTime=decimal(next());}
        else if(arg=="--ui")a.showUI=true;
        else if(arg=="--ui-zoom"){a.userScale=true;app.zoomUI(number(next(),0,int(menuZoom.size())-1));}
        else if(arg=="--reset-keys")a.resetKeys=true;
        else if(arg=="--bindings"){
            a.showUI=app.menu=true;app.page=5;
            int page=number(next(),0,4);
            app.panel.bindings=std::min(page,3);app.editor.pad=page==4;
        }
        else if(arg=="--pointer")app.travel.clickWalk=true;
        else if(arg=="--target"){
            a.target={decimal(next()),decimal(next())};
            a.pick=a.showUI=app.travel.clickWalk=true;
        }
        else if(arg=="--map")a.showUI=app.minimap=true;
        else if(arg=="--pin"){
            a.showUI=true;
            app.guide.set(mapSite(number(next(),1,int(highlights.size()+peakMarks.size()))-1));
        }
        else if(arg=="--page"){a.showUI=app.menu=true;app.page=number(next(),0,menuPages-1);}
        else if(arg=="--panel")a.showUI=app.menu=true;
        else if(arg=="--model")a.model=fs::absolute(next()).string();
        else if(arg=="--no-reflection")app.options.reflection=false;
        else if(arg=="--no-shadow")app.options.shadow=false;
        else if(arg=="--no-temporal")app.options.temporal=false;
        else if(arg=="--hull")app.options.outline=true;
        else if(arg=="--paused")app.clock.running=false;
        else throw std::runtime_error("Unknown option "+arg);
    }
    if(!a.gallery.empty()&&(!a.path.empty()||a.filmRate||a.smoke||a.benchmark))
        throw std::runtime_error("--gallery needs still-camera settings on standard input");
    if(mist>=0)app.options.air.mist=app.options.air.mistTarget=mist;
    if(a.bellAge>=0)app.options.bellStrike=app.time-a.bellAge;
    if(a.pick&&(a.path.empty()||app.menu||a.smoke||a.benchmark||a.filmRate||a.sailing||app.options.debug))
        throw std::runtime_error("--target needs a walking still without menu or debug buffers");
    if(a.powerStroke&&!a.sailing)throw std::runtime_error("--stroke requires --canoe");
    if(a.sailing&&(a.inspect||a.walkSeconds>0))throw std::runtime_error("Cannot walk or inspect equipment in --canoe");
    int selected=int(a.travelerFilm)+int(a.paintingFilm)+int(a.exploreFilm)+int(a.movementFilm)+int(a.journeyFilm)+int(a.ascent)+int(a.river);
    bool walk=a.exploreFilm||a.movementFilm||a.journeyFilm||a.ascent||a.river;
    if((a.peak||a.ascent||a.quay||a.river)&&(a.customPosition||a.sailing||app.camera.tour||
       int(a.peak!=0)+int(a.ascent)+int(a.river)+int(a.quay)>1))
        throw std::runtime_error("Choose a single starting position");
    if((a.ascent||a.river)&&!a.filmRate&&!a.benchmark&&a.path.empty())
        throw std::runtime_error("--ascent or --river needs --shot FILE, --stream FPS or --benchmark N");
    if(selected&&!a.filmRate&&!(walk&&a.benchmark)&&!((a.ascent||a.river)&&!a.path.empty()))
        throw std::runtime_error("Use --stream FPS, or --benchmark N for --explore, --motion and --journey");
    if(walk&&a.route)throw std::runtime_error("Choose one of --explore, --motion, --journey, --ascent, --river and --route");
    if(selected>1)throw std::runtime_error("Choose one film per stream");
    if(app.options.detailDistance>0&&(a.path.empty()||!app.camera.thirdPerson))
        throw std::runtime_error("--detail needs --shot PATH --third");
    if(a.route&&!a.benchmark)throw std::runtime_error("--route needs --benchmark N");
    if(a.profile&&!a.benchmark)throw std::runtime_error("--profile needs --benchmark N");
    if(!explicitQuality&&(!a.path.empty()||a.filmRate)&&!a.benchmark)app.options.quality=Quality::Native;
    if(!std::isfinite(app.clock.hour)||app.clock.hour<0)throw std::runtime_error("Invalid hour");
    bool tour=app.camera.tour;
    app.camera.jump(a.view);app.landmark=a.view;
    if(tour){app.camera.tour=true;app.camera.cruise(0);}
    app.options.air.drift=app.options.air.direction()*app.options.air.speed()*app.time;
    return a;
}
void placePlayer(const Args& a,App& app,World& world){
    if(a.openDoors)for(auto& d:world.doors){d.opening=true;d.progress=1.f;}
    if(a.customPosition){
        app.camera.eye=a.airborne?vec3(a.pose.x,a.altitude,a.pose.y):
            world.landing(glm::vec2(a.pose),a.floorHint)+up(eyeHeight);
        app.camera.bodyYaw=app.camera.yaw=a.pose.z;
        app.camera.pitch=glm::clamp(a.pose.w,-pitchLimit,pitchLimit);
        app.camera.fly=a.airborne;app.camera.tour=false;
        if(!a.airborne&&!a.sailing&&world.springAt(glm::vec2(a.pose))>0.f)
            trackFoot(app.camera,world,app.camera.eye,1.f/60);
    }
    if(a.quay)riverTrip(app.camera);
    if(a.river&&!a.path.empty()&&!a.benchmark){
        RiverReel sequence;
        sequence.seek(app.camera,world,app.options.air,app.time);
    }
    if(a.peak)peakTrip(app.camera,a.peak==2);
    if(a.ascent&&!a.path.empty()&&!a.benchmark){
        AscentReel sequence;
        sequence.seek(app.camera,world,app.options.air,app.time);
    }
    if(a.facing)app.camera.bodyYaw=a.heading;
    if(a.sailing){
        auto& c=app.camera;
        auto& b=c.boat;
        b.center=vec2(a.pose);
        b.yaw=c.bodyYaw;
        if(!navigable(world,b.center,b.yaw))throw std::runtime_error("Canoe is outside navigable water");
        b.state=Canoe::Paddling;
        b.weight=1.f;
        if(a.powerStroke){
            b.cycle=a.cycle;b.speed=2.19f;b.drive=1.f;
            // A single-frame preview skips the first physics step. Start
            // its compass and wake at the blade's real waterline.
            auto dip=rowingPose(b,app.time).dip;
            if(dip.z>0.f){
                vec2 axis=b.forward();
                b.blade.trail=vec2(dip);
                b.blade.contact=glm::sign(glm::dot(b.blade.trail-b.center,vec2(-axis.y,axis.x)))*dip.z;
            }
        }
        c.eye={b.center.x,1.068f,b.center.y};
    }
    if(a.inspect)app.camera.inspect();
}
void locate(const char* path){
    fs::path dir=fs::absolute(path).parent_path();
#ifdef _WIN32
    wchar_t full[32768];
    DWORD count=GetModuleFileNameW(nullptr,full,32768);
    if(count&&count<32768)dir=fs::path(full).parent_path();
#endif
    for(const auto& p:{dir,dir.parent_path(),fs::current_path(),fs::u8path(ZH_ROOT)}){
        if(fs::exists(p/"shaders/scene.frag")&&fs::exists(p/"assets/surface.png")){
            fs::current_path(p);return;
        }
    }
    throw std::runtime_error("Cannot find assets and shaders. Keep both folders next to the executable.");
}
std::string stamp(){
    auto now=std::time(nullptr);
    std::ostringstream s;
    s<<"screenshots/Zhenhe-"<<std::put_time(std::localtime(&now),"%Y%m%d-%H%M%S");
    auto path=s.str()+".png";
    for(int i=1;fs::exists(path);++i)path=s.str()+"-"+std::to_string(i)+".png";
    return path;
}
void checkGL(){
    auto err=glGetError();
    if(err!=GL_NO_ERROR)throw std::runtime_error("OpenGL error "+std::to_string(err));
}
std::vector<unsigned char> validateFrame(int w,int h){
    glFinish();checkGL();
    std::vector<unsigned char> pixels(size_t(w)*h*4);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    int lo=255,hi=0;
    for(size_t i=0;i<pixels.size();i+=4){
        int g=(pixels[i]+pixels[i+1]+pixels[i+2])/3;
        lo=std::min(lo,g);hi=std::max(hi,g);
    }
    if(hi-lo<12)throw std::runtime_error("Empty color buffer");
    return pixels;
}
double difference(const std::vector<unsigned char>& a,const std::vector<unsigned char>& b){
    size_t changed=0;
    for(size_t i=0;i<a.size();i+=4)
        for(int c=0;c<3;c++)changed+=std::abs(a[i+c]-b[i+c])>5;
    return double(changed)/(a.size()/4*3);
}
// Freeze the entire world for one eight-phase cycle. An uncentred resolve
// makes a stationary view oscillate, even with a perfectly still camera.
void checkStability(Renderer& renderer,const World& world,int w,int h){
    Camera c;
    c.jump(startView);
    Clock day;
    day.running=false;
    Options settings;
    settings.air.wind=0;
    settings.particles=false;
    auto draw=[&]{renderer.draw(c,day,settings,9.f,w,h);};
    auto measure=[&](Quality quality,const char* name){
        settings.quality=quality;
        ++c.relocation;
        for(int i=0;i<20;i++)draw();
        auto last=validateFrame(w,h);
        size_t high=0;
        double sum=0;
        for(int frame=0;frame<8;frame++){
            draw();
            auto pixels=validateFrame(w,h);
            for(size_t i=0;i<pixels.size();i+=4){
                int delta=std::abs(pixels[i]-last[i]+2*(pixels[i+1]-last[i+1])+pixels[i+2]-last[i+2]);
                sum+=.25*delta;
                high+=delta>32;
            }
            last.swap(pixels);
        }
        double samples=double(w)*h*8.;
        std::cout<<"Static "<<(quality==Quality::Balanced?"balanced ":"native ")<<name
                 <<" mean delta "<<sum/samples<<", above 8: "<<100.*high/samples<<"%\n";
        if(sum>samples*.95||high>samples*.016)
            throw std::runtime_error("Temporal jitter in a stationary frame");
    };
    for(auto quality:{Quality::Balanced,Quality::Native})measure(quality,"street");
    // A third-person wall orbit that used to pump the boom even while
    // idle. Include the actual depth, history and post-processing passes.
    c.eye={12.0442f,lane+eyeHeight,-37.7862f};
    c.yaw=c.bodyYaw=123.873f;c.pitch=16.9878f;c.perspective(world,true);
    measure(Quality::Balanced,"courtyard");

    RiverReel reel;
    reel.seek(c,world,settings.air,9.67f);
    measure(Quality::Balanced,"swimming");
    reel.seek(c,world,settings.air,12.76f);
    measure(Quality::Native,"waterline");

    // At the low swimming lens the wrist and eye are close to the same
    // plane. A bad occlusion mask can hide both hands at once.
    settings.temporal=settings.shadow=false;
    for(int style=0;style<4;style++){
        settings.style=style;
        settings.firstBody=false;draw();
        auto bare=validateFrame(w,h);
        settings.firstBody=true;draw();
        auto hands=validateFrame(w,h);
        size_t lower=0,upper=0;
        for(size_t i=0;i<hands.size();i+=4){
            int delta=0;
            for(int k=0;k<3;k++)delta+=std::abs(hands[i+k]-bare[i+k]);
            if(delta>40)(i<hands.size()/2?lower:upper)++;
        }
        std::cout<<"Swim style "<<style<<" changed pixels below / above centre "<<lower<<" / "<<upper<<"\n";
        if(lower<size_t(w)*h/650||upper>lower/2)
            throw std::runtime_error("Missing hands or obstructed view at waterline");
    }
}
bool actorTag(unsigned char value){
    return value==163||value==184||value==199;
}
// Look straight down at the step between the last stone and the hull.
// Walking and rowing use different poses, but switching solvers must
// not expose the open neck of the first-person mesh for a single frame.
void checkEyeTransfer(Renderer& renderer,const World& world,int width,int height){
    Camera c;
    c.jump(startView);
    c.thirdPerson=false;
    c.yaw=c.bodyYaw=-90.f;c.pitch=-78.f;
    vec2 edge=piers[6].shore();
    c.eye={edge.x,eyeHeight+world.floorAt(edge,ground(edge)),edge.y};
    Clock day;day.hour=16.5f;
    Options opt;
    opt.temporal=false;opt.quality=Quality::Native;
    int w=std::min(width,16*height/9),h=9*w/16;
    constexpr float dt=1.f/60;
    auto image=[&](const Camera& state,float t){
        renderer.draw(state,day,opt,t,w,h);
        auto tags=renderer.surfaceTags();
        if(std::count_if(tags.begin(),tags.end(),actorTag)<w*h/50)
            throw std::runtime_error("Missing body at the gunwale");
        return tags;
    };
    auto compare=[&](const auto& from,const auto& to){
        int changed=0;
        for(size_t i=0;i<from.size();++i)changed+=actorTag(from[i])!=actorTag(to[i]);
        if(changed>w*h/64)throw std::runtime_error("First-person silhouette jumped at the gunwale");
        return changed;
    };
    auto standing=image(c,0);
    if(!usePier(c,world))throw std::runtime_error("Cannot board in eye view");
    paddle(c,world,{},dt,false);
    int entering=compare(standing,image(c,dt));
    int i=1;
    for(;i<180&&c.boat.state==Canoe::Boarding;++i)paddle(c,world,{},dt,false);
    image(c,i*dt);
    if(c.boat.state!=Canoe::Paddling||!usePier(c,world))
        throw std::runtime_error("Cannot leave in eye view");
    for(;i<360;i++){
        Camera prior=c;
        paddle(c,world,{},dt,false);
        // Look down to the side while stepping over the gunwale. The
        // view turns independently after the foothold has been chosen.
        if(c.boat.weight<.9f&&c.boat.weight>.24f)c.yaw-=1.5f;
        if(c.boat.active())continue;
        auto before=image(prior,i*dt);
        int leaving=compare(before,image(c,(i+1)*dt));
        std::cout<<"Eye-view boarding / landing changed pixels "<<entering<<" / "<<leaving<<"\n";
        return;
    }
    throw std::runtime_error("First-person landing timed out");
}
// Point-to-walk must still see the paving through an arm close to
// the lens. A screen-door discard would leave holes across the material
// mask, especially where the nearer camera covers the lower frame.
void checkShoulder(Renderer& renderer,int width,int height){
    Options opt;
    opt.quality=Quality::Native;opt.temporal=false;
    Clock day;day.hour=16.85f;
    Camera c;c.thirdPerson=true;
    c.eye={12.332f,lane+eyeHeight,-25.727f};
    c.yaw=c.bodyYaw=15;c.pitch=-10;
    // Use the same reproducible framing even on a very wide monitor.
    int w=std::min(width,16*height/9),h=9*w/16;
    for(int style=0;style<4;style++){
        opt.style=style;
        ++c.relocation;
        renderer.draw(c,day,opt,2.f,w,h);
        validateFrame(w,h);
        renderer.checkSkinning();
        auto tags=renderer.surfaceTags();
        auto figure=[&](int i){return actorTag(tags[i]);};
        int body=0,centres=0;
        bool picked=false;
        for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
            int at=y*w+x;
            if(!figure(at))continue;
            ++body;
            if(!(figure(at-1)&&figure(at+1)&&figure(at-w)&&figure(at+w)))continue;
            ++centres;
            if(!picked&&y%8==3&&x%16==7){
                vec3 ground;
                picked=renderer.groundHit({(x+.5f)/w,1.f-(y+.5f)/h},ground)&&
                       glm::distance(ground,c.eye)>1.f&&std::abs(ground.y-lane)<.025f;
            }
        }
        std::cout<<"Shoulder style "<<style<<", solid pixels "<<centres<<" of "<<body<<", paving "<<picked<<"\n";
        if(body<w*h/125||centres<.78f*body||!picked)
            throw std::runtime_error("Broken silhouette or masked paving under a close camera");
    }
}
// Include the real mesh, per-step pose and depth test. An invisible foot
// can pass a perfect navigation test if a visual slab was placed too high.
void checkLandings(Renderer& renderer,World& world,int w,int h){
    Camera c;
    Options settings;
    settings.quality=Quality::Native;
    settings.temporal=false;
    Clock day;day.hour=14.27f;
    day.seasonTarget=day.season=1;
    float time=0;
    auto frame=[&]{
        renderer.draw(c,day,settings,time,w,h);
        return validateFrame(w,h);
    };
    c.thirdPerson=true;c.pitch=-13;
    size_t least=size_t(w)*h;
    for(vec3 foot:{vec3(-10,1.24f,-13.8f),vec3(10,1.24f,33.52f),vec3(5.457f,2.1f,44.50f)}){
        c.eye=world.landing({foot.x,foot.z},foot.y)+up(eyeHeight);
        c.bodyYaw=c.yaw=foot.y>2?180.f:foot.x<0?90.f:-90.f;
        ++c.relocation;
        frame();
        for(int i=0;i<8;i++){
            c.move(world,{0,0,1},.036f);
            time+=1.f/40;frame();
            auto tags=renderer.surfaceTags();
            size_t leather=std::count(tags.begin(),tags.end(),199);
            least=std::min(least,leather);
        }
    }
    std::cout<<"Minimum boot pixels in pavilions and on stairs: "<<least<<"\n";
    if(least<std::max<size_t>(4,size_t(w)*h/16000))throw std::runtime_error("Boots hidden by platform");
    c.thirdPerson=false;c.jump(0);
    for(int style=0;style<4;style++){
        settings.style=style;
        settings.air.choose(0,true);
        auto clear=frame();
        settings.air.mist=1.f;
        if(difference(clear,frame())<.1)throw std::runtime_error("Inactive water mist");
    }
    c.jump(2);settings.style=0;day.hour=21.3f;
    settings.air.choose(5,true);
    frame();settings.reflection=false;frame();
    settings.air.choose(0,true);settings.reflection=true;day.hour=14.27f;
    auto& door=world.doors.back();
    c.jump(startView);
    c.eye=door.sill+1.285f*vec3(-door.axis.y,0,door.axis.x)+up(lane+eyeHeight-door.sill.y);
    c.yaw=glm::degrees(atan2f(door.axis.y,door.axis.x));
    door.opening=false;door.progress=0;
    auto shut=frame();
    if(!world.toggleDoor(c.feet()))throw std::runtime_error("Cannot open shop door");
    world.tickDoors(.29f,c.feet());auto moving=frame();
    world.tickDoors(.36f,c.feet());auto open=frame();
    if(difference(shut,moving)<.02||difference(moving,open)<.02)
        throw std::runtime_error("Door leaves missing from render");
    world.toggleDoor(c.feet());world.tickDoors(.81f,c.feet());
    frame();
}
// Use broad image statistics on a fixed street, not driver-specific PNG
// hashes. Keep geometry, time, weather and exposure fixed between controls.
void checkPaint(Renderer& renderer,int w,int h){
    Camera camera;camera.jump(startView);
    Options options;
    Clock clock;clock.hour=17.35f;
    clock.season=clock.seasonTarget=0;
    options.style=2;
    auto frame=[&]{
        renderer.draw(camera,clock,options,4.f,w,h);
        return validateFrame(w,h);
    };
    const auto total=size_t(w)*h;
    {
        auto painted=frame();
        size_t white=0,chroma=0;
        for(size_t i=0;i<painted.size();i+=4){
            int r=painted[i],g=painted[i+1],b=painted[i+2];
            int range=std::max({r,g,b})-std::min({r,g,b});
            white+=.2126*r+.7152*g+.0722*b>218&&range<37;
            chroma+=range;
        }
        options.inkTint=0;
        auto tint=difference(painted,frame());
        std::cout<<"Ink: neutral highlights "<<white<<"/"<<total<<", tint response "<<tint<<"\n";
        if(white>total/25||chroma<total*28||tint<.2)
            throw std::runtime_error("Lost ink pigment or washed-out paper");
    }
    options.style=3;
    clock.hour=21.f;
    ++camera.relocation;
    {
        auto night=frame();
        size_t blue=0,amber=0;
        for(size_t i=0;i<night.size();i+=4){
            int r=night[i],g=night[i+1],b=night[i+2];
            blue+=b>r+36&&b>g+18;
            amber+=r>b+55&&g>b+23;
        }
        if(blue<total/27||amber<total/19)throw std::runtime_error("Missing blue or amber paint");
    }
    auto& oil=options.art[3];
    oil.softness=.91f;oil.depth=0;
    auto broad=frame();
    oil.softness=.12f;
    auto width=difference(broad,frame());
    oil.softness=.91f;oil.depth=1;
    auto relief=difference(broad,frame());
    std::cout<<"Oil: size response "<<width<<", relief response "<<relief<<"\n";
    if(width<.09||relief<.045)throw std::runtime_error("Inactive impasto control");
}
int previewOffset(GLFWwindow* window,const App& app,int pixels){
    if(!app.menu)return 0;
    int w,h;glfwGetWindowSize(window,&w,&h);
    if(!w||!h)return 0;
    MenuLayout sheet(float(w),float(h),app.panel.zoom);
    if(sheet.corner.x<240*sheet.unit)return 0;
    return int(std::round((w-sheet.corner.x)*.5f*pixels/w));
}
void offscreen(GLFWwindow* window,const Args& a,App& app,Renderer& renderer,World& w){
    glfwSwapInterval(0);
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    if(a.showUI&&app.menu)drawUI(app,w,renderer.triangles(),{},false);
    auto frame=[&](bool still=false){
        renderer.draw(app.camera,app.clock,app.options,app.time,width,height,previewOffset(window,app,width));
        if(a.pick&&still){
            vec3 point(a.target.x,w.footing(a.target,app.camera.feet().y),a.target.y),hit{};
            if(!renderer.groundHit(renderer.project(point),hit)||glm::distance(hit,point)>.35f||
               !app.route.start(w,app.camera,hit)||!app.route.active())
                throw std::runtime_error("Expected a visible nearby ground target");
            renderer.destination(app.route.goal(),app.time);
        }
        if(a.showUI)drawUI(app,w,renderer.triangles());
    };
    AscentReel ascent;
    RiverReel river;
    auto replay=a.journeyFilm?journeyReel:a.movementFilm?movementReel:a.exploreFilm?explorationReel:nullptr;
    bool path=replay||a.ascent||a.river;
    const float initialHour=app.clock.hour;
    auto runPath=[&](float t,float dt){
        if(replay)return replay(app,w,t,dt);
        app.time=t;
        const auto& wind=app.options.air;
        app.options.air.drift=wind.direction()*wind.speed()*t;
        // Pass from afternoon into lamplight only in the film. Still
        // frames and benchmarks use the selected hour without a time lapse.
        if(a.filmRate)app.clock.hour=fmodf(initialHour+1.1f*glm::smoothstep(0.f,35.f,t)+
            1.1f*glm::smoothstep(40.f,60.f,t)+2.5f*glm::smoothstep(62.f,71.f,t),24.f);
        if(a.river)river.seek(app.camera,w,wind,t);
        else ascent.seek(app.camera,w,wind,t);
        app.guide.visit(app.camera,t);
        return 0.f;
    };
    int pathSeconds=a.river?riverSeconds:a.ascent?ascentSeconds:a.journeyFilm?journeySeconds:a.movementFilm?movementSeconds:explorationSeconds;
    if(a.filmRate){
        app.travel.centerDot=false;
#ifdef _WIN32
        _setmode(_fileno(stdout),_O_BINARY);
#endif
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glReadBuffer(GL_BACK);
        std::vector<unsigned char> rgb(size_t(width)*height*3);
        // The ascent demonstration also teaches the contextual controls.
        // Keep its stamina ring, wind gauge and button legends visible.
        app.recording=!a.ascent&&!a.river;
        int duration=path?pathSeconds:a.paintingFilm?paintingSeconds:
                     a.travelerFilm?travelerSeconds:showcaseSeconds;
        auto sequence=a.paintingFilm?paintingReel:a.travelerFilm?travelerReel:showcase;
        for(int i=0;i<duration*a.filmRate;i++){
            float t=float(i)/a.filmRate;
            float dt=1.f/a.filmRate;
            float delta=path?runPath(t,dt):sequence(app,w,t,dt);
            if(delta>.14f)
                throw std::runtime_error("Blocked path at "+std::to_string(t));
            if(!a.movementFilm&&!a.journeyFilm&&!a.ascent&&!a.river)app.hud=t<37.f||t>=44.f;
            frame();
            glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
            checkGL();
            if(std::fwrite(rgb.data(),1,rgb.size(),stdout)!=rgb.size())
                throw std::runtime_error("Video pipe closed");
            glfwPollEvents();
        }
        return;
    }
    if(a.smoke){
        for(int i=0;i<13;i++){
            app.camera.jump(i%views.size());app.options.debug=i<=5?0:i-6;
            app.options.air.choose(i%Weather::count,true);
            app.clock.hour=fmodf(i*5.43f+1,24.f);app.clock.season=float(i%4);
            app.options.style=i%4;app.options.outline=i==1;
            frame();validateFrame(width,height);
        }
        app.options={};app.options.shadow=false;app.options.reflection=false;
        frame();validateFrame(width,height);
        if(!a.showUI){
            // The two-part shadow update must give the same finished frame
            // as a full redraw with the same camera, sun and animated geometry.
            app.camera.jump(startView);app.clock.hour=14;app.clock.season=0;
            app.options={};app.options.air.wind=2.8f;
            app.options.temporal=false; // Compare the same subpixel sample.
            for(Quality quality:{Quality::Balanced,Quality::Native}){
                app.options.quality=quality;
                app.time=4.f;frame();
                app.time+=quality==Quality::Native?.02f:.1f;frame();frame();
                auto split=validateFrame(width,height);
                app.options.shadow=false;frame();
                auto unlit=validateFrame(width,height);
                app.options.shadow=true;frame();
                auto full=validateFrame(width,height);
                size_t changed=0,errors=0;
                for(size_t j=0;j<full.size();j++){
                    changed+=std::abs(full[j]-unlit[j])>4;
                    errors+=std::abs(full[j]-split[j])>2;
                }
                std::cout<<"Shadow check "<<int(quality)<<": "<<changed<<" affected channels, "<<errors<<" mismatches\n";
                if(changed<100||errors>full.size()/10000)
                    throw std::runtime_error("Shadow update mismatch");
            }
            // Alternate between a wet street, a view away from the river
            // and a river view again, including an upscale on the fast preset.
            app.options.air.choose(3,true);
            for(Quality quality:{Quality::Fast,Quality::Native,Quality::Balanced}){
                app.options.quality=quality;
                for(float yaw:{-60.f,90.f,-80.f}){
                    app.camera.yaw=yaw;app.time+=.09f;frame();validateFrame(width,height);
                }
            }
            // Walk along the street under several lenses. Exercise
            // both cuts and moving frames with temporal history enabled.
            app.options.temporal=true;
            app.camera.jump(startView);app.options.air.choose(0,true);
            for(int style:{0,1,2,3,0}){
                app.options.style=style;
                app.camera.perspective(w,true);
                for(int i=0;i<5;i++){
                    app.camera.move(w,{0,0,1},.038f);app.time+=1.f/60;frame();
                }
                auto avatar=validateFrame(width,height);
                app.camera.perspective(w,false);
                app.time+=1.f/60;frame();
                auto eye=validateFrame(width,height);
                size_t different=0;
                for(size_t j=0;j<eye.size();j+=4)different+=std::abs(eye[j]-avatar[j])>12;
                if(different<eye.size()/32)throw std::runtime_error("Unchanged perspective");
            }
            // Include the moving eyelids as well as finger curl and foot locks.
            app.camera.jump(startView);app.time+=.03f;frame();
            for(int i=0;i<12;i++){app.time+=.243f;frame();}
            renderer.checkSkinning();
            // Verify the downward first-person view against an identical
            // clean frame. No shadow or temporal history can mask a bad cut.
            app.camera.jump(startView);app.camera.pitch=-79.f;
            app.options.temporal=false;app.options.shadow=false;
            app.options.firstBody=false;app.time+=.04f;frame();
            auto clear=validateFrame(width,height);
            app.options.firstBody=true;frame();
            auto visible=validateFrame(width,height);
            size_t lower=0,upper=0;
            for(size_t i=0;i<clear.size();i+=4){
                int delta=0;
                for(int k=0;k<3;k++)delta+=std::abs(visible[i+k]-clear[i+k]);
                if(delta>40)(i<clear.size()/2?lower:upper)++;
            }
            std::cout<<"First person changed pixels below / above centre: "<<lower<<" / "<<upper<<"\n";
            if(lower<size_t(width)*height/32||upper>lower/3)
                throw std::runtime_error("First person body framing");
            // Read actual visible leather under the eaves in both cameras.
            // This tests the final tone-mapped output, not just CPU vertices.
            app.options.quality=Quality::Native;
            app.options.style=0;app.options.temporal=true;app.options.shadow=true;
            app.clock.season=app.clock.seasonTarget=1;
            for(bool night:{false,true})for(bool third:{true,false}){
                app.camera.jump(startView);
                app.camera.perspective(w,third);
                vec2 path(5.36f,16.91f);
                app.camera.eye={path.x,ground(path)+eyeHeight,path.y};
                app.camera.bodyYaw=app.camera.yaw=0;
                app.camera.pitch=third?-9.f:-79.f;
                app.clock.hour=night?23.3f:14.f;
                app.options.air.choose(night?3:0,true);
                app.time+=.12f;frame();
                size_t covered=0,lit=0;
                for(int step=1;step<=21;step++){
                    app.camera.move(w,{0,0,1},2.15f/60);
                    app.time+=1.f/60;frame();
                    if(step%7)continue;
                    auto visible=validateFrame(width,height);
                    renderer.checkSkinning();
                    auto tags=renderer.surfaceTags();
                    size_t here=0;
                    for(size_t i=0;i<tags.size();i++){
                        if(tags[i]!=199)continue; // boot leather below the ankle
                        ++here;
                        if(visible[4*i]>74&&visible[4*i+1]>37)++lit;
                    }
                    if(third&&here<std::max<size_t>(5,size_t(width)*height/12500))
                        throw std::runtime_error("Boot silhouette vanished while walking");
                    covered+=here;
                }
                std::cout<<(third?"Follow":"Eye")<<(night?" wet night":" in shade")
                         <<" boot pixels lit / visible: "<<lit<<" / "<<covered<<"\n";
                if(covered<size_t(width)*height/5000||lit*3<covered*2)
                    throw std::runtime_error("Walking boots lost in shadow");
            }
            app.camera.perspective(w,false);
            app.camera.jump(7);app.options.air.choose(3,true);
            app.options.aperture=.51f;
            for(int i:{0,2,1,0}){
                app.options.style=i;app.time+=1.f/30;frame();validateFrame(width,height);
            }
        }
        if(!a.showUI){
            checkStability(renderer,w,width,height);
            checkEyeTransfer(renderer,w,width,height);
            checkLandings(renderer,w,width,height);
            checkShoulder(renderer,width,height);
            checkPaint(renderer,width,height);
        }
        std::cout<<"Smoke checks passed\n";return;
    }
    if(a.walkSeconds>0){
        constexpr float dt=1.f/60;
        WalkInput stride;
        frame();
        for(int i=0;i<int(std::round(a.walkSeconds*60));i++){
            // A --steps capture uses the same acceleration, tread spacing
            // and wall response as holding forward in the live window.
            auto& c=app.camera;
            if(c.fly||c.tour)c.move(w,{0,0,1},dt*app.travel.walkSpeed);
            else{
                TraverseInput input;
                input.axis={0,1};
                TravelEvent event;
                if(!traverse(c,w,app.options.air,input,dt,event)){
                    vec3 before=c.eye;
                    stride.move(w,c,input.axis,app.travel.walkSpeed,false,false,dt,app.travel.assist,true);
                    trackFoot(c,w,before,dt);
                }else stride.reset();
            }
            app.time+=dt;app.clock.tick(dt);app.options.air.tick(dt);
            frame();
        }
    }
    if(a.benchmark){
        // Repeatable camera path, independent of the player's chosen movement speed.
        // Block only in the benchmark so that percentiles include GPU execution.
        int simulationStep=0;
        int rate=std::max(60,(a.frames+pathSeconds-1)/pathSeconds);
        auto pose=[&](int i){
            if(path){
                // Retain every simulation event even if only a few frames
                // are requested. A full recording advances at 60 Hz.
                int target=i*rate*pathSeconds/a.frames;
                while(simulationStep<=target){
                    float t=float(simulationStep++)/rate;
                    if(runPath(t,1.f/rate)>.14f)
                        throw std::runtime_error("Blocked benchmark route at "+std::to_string(t));
                }
                return;
            }
            if(!a.route)return;
            float u=float(i)/a.frames;
            float z=18.55f-14.5f*u;
            app.camera.eye={4.91f,ground({4.91f,z})+eyeHeight,z};
            app.camera.bodyYaw=0;
            app.camera.yaw=-7.f-67.f*sq(sinf(u*2*PI));
            app.camera.pitch=-3.f-6.f*sinf(u*4*PI);
            app.camera.fov=72.f;
        };
        pose(0);
        for(int i=0;i<12;i++)frame();
        std::vector<double> samples;
        samples.reserve(a.frames);
        glFinish();
        if(a.profile)renderer.profile(true);
        double start=glfwGetTime();
        for(int i=0;i<a.frames;i++){
            double before=glfwGetTime();
            constexpr float dt=1.f/60;
            if(!path){
                app.time+=dt;app.clock.tick(dt);app.options.air.tick(dt);
            }
            pose(i);
            frame();glfwSwapBuffers(window);glFinish();
            samples.push_back(1000*(glfwGetTime()-before));
        }
        double elapsed=glfwGetTime()-start;
        if(a.profile)renderer.profile(false);
        std::sort(samples.begin(),samples.end());
        auto percentile=[&](int p){return samples[(a.frames*p+99)/100-1];};
        std::cout<<std::fixed<<std::setprecision(2)<<a.frames/elapsed<<" fps, "
                 <<elapsed*1000/a.frames<<" ms, p50 "<<percentile(50)<<" ms, p95 "
                 <<percentile(95)<<" ms, p99 "<<percentile(99)<<" ms, >16.7 ms "
                 <<std::count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})
                 <<"/"<<a.frames<<"\n";
    }
    if(!a.path.empty()&&!a.benchmark&&app.options.style==0&&app.options.temporal&&
       !app.options.debug&&app.options.quality!=Quality::Fast){
        // At rest the live camera converges over eight frames. Give a single
        // offscreen still exactly the same sequence at the requested time.
        for(int i=0;i<7;i++)
            renderer.draw(app.camera,app.clock,app.options,app.time,width,height);
    }
    frame(true);checkGL();
    if(!a.path.empty())Renderer::capture(a.path,width,height);
    std::cout<<width<<"x"<<height<<" main triangles "<<renderer.triangles()<<"\n";
}
// A line contains a gallery key followed by the usual still-camera flags.
// Reuse the context, font atlas and static scene. Explicit cuts reset the
// camera, pose, footsteps, shadows and temporal history between pictures.
void gallery(GLFWwindow* window,const Args& a,Renderer& renderer,World& world){
    fs::create_directories(a.gallery);
    std::string line;
    unsigned cut=0;
    while(std::getline(std::cin,line)){
        std::istringstream flags(line);
        std::string name,word;
        if(!(flags>>name)||name[0]=='#')continue;
        if(name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")
           !=std::string::npos)throw std::runtime_error("Invalid gallery key "+name);
        auto file=(fs::path(a.gallery)/(name+".png")).string();
        std::vector<std::string> words{"Zhenhe","--shot",file,"--size",std::to_string(a.w),std::to_string(a.h)};
        while(flags>>word)words.push_back(word);
        std::vector<char*> args;
        for(auto& value:words)args.push_back(value.data());
        App view;
        auto shot=arguments(int(args.size()),args.data(),view);
        if(!shot.gallery.empty()||shot.path!=file||shot.w!=a.w||shot.h!=a.h||
           !shot.model.empty()||shot.filmRate||shot.benchmark||shot.smoke)
            throw std::runtime_error("Expected fixed-size still options for "+name);
        for(auto& door:world.doors){door.opening=false;door.progress=0;}
        placePlayer(shot,view,world);
        view.camera.relocation=++cut;
        std::cout<<name<<"  "<<std::flush;
        glfwPollEvents();
        offscreen(window,shot,view,renderer,world);
    }
    if(!cut)throw std::runtime_error("No gallery frames specified");
}
void run(GLFWwindow* window,App& app,Renderer& renderer,World& world,ControlFile& settings){
    Controls controls;
    controls.attach(window);
    setupUI(window);
    // Compile the GL programs, allocate targets, draw the first scene and upload
    // the font atlas before presenting a window that the player can interact with.
    glfwSwapInterval(0);
    int width,height;glfwGetFramebufferSize(window,&width,&height);
    if(width>0&&height>0){
        // Some drivers defer shader setup until first draw. Prime every
        // painted pass before mouse capture, with no clock or gait advance.
        // A distinct relocation resets the live lens and temporal history.
        auto preview=app.camera;
        ++preview.relocation;
        auto options=app.options;
        options.shadow=false;
        for(int style:{0,1,2,3})if(style!=app.options.style){
            options.style=style;
            renderer.draw(preview,app.clock,options,app.time,width,height);
        }
        renderer.draw(app.camera,app.clock,app.options,app.time,width,height,previewOffset(window,app,width));
        drawUI(app,world,renderer.triangles());
    }
    // Synthesize the impact once while the driver finishes those draws.
    prepareBell();
    glFinish();checkGL();
    controls.show(window,app);
    glfwSwapBuffers(window);
    glfwSwapInterval(1);
    double last=glfwGetTime(),sample=last;
    int count=0;
    while(!glfwWindowShouldClose(window)){
        glfwPollEvents();
        double now=glfwGetTime();
        float dt=float(std::min(.12,now-last));last=now;
        glfwGetFramebufferSize(window,&width,&height);
        if(width<=0||height<=0||glfwGetWindowAttrib(window,GLFW_ICONIFIED)){
            glfwWaitEventsTimeout(.15);
            sample=last=glfwGetTime();count=0;
            continue;
        }
        controls.update(window,app,world,dt,&renderer);
        glfwGetFramebufferSize(window,&width,&height);
        if(width<=0||height<=0)continue;
        app.clock.tick(dt);app.options.air.tick(dt);app.time+=dt;app.noticeLife-=dt;
        if(++count>=5&&now-sample>=.55){
            app.fps=float(count/(now-sample));sample=now;count=0;
        }
        renderer.draw(app.camera,app.clock,app.options,app.time,width,height,previewOffset(window,app,width));
        if(app.save){
            app.save=false;
            try{
                auto path=stamp();renderer.captureScene(path);
                app.notify("已保存至 "+path);
            }catch(const std::exception& e){
                std::cerr<<e.what()<<"\n";app.notify("截图失败，请检查目录权限");
            }
        }
        if(app.route.active()&&app.hud&&!app.menu&&!app.options.debug)
            renderer.destination(app.route.goal(),app.time);
        drawUI(app,world,renderer.triangles());
        if(app.editor.dirty){
            app.editor.dirty=false;
            if(!settings.save(app))app.editor.message("保存失败，请检查目录权限");
        }
        controls.syncCursor(window,app);
        glfwSwapBuffers(window);
        if(!app.focused)glfwWaitEventsTimeout(.05);
    }
    shutdownUI();
    controls.detach(window);
}
}
int main(int argc,char** argv){
    bool hidden=argc>1;
    try{
        App app;
        Args a=arguments(argc,argv,app);hidden=a.hidden;
#ifdef _WIN32
        DWORD ids[2];
        if(!hidden&&GetConsoleProcessList(ids,2)==1)FreeConsole();
#endif
        locate(argv[0]);
        glfwSetErrorCallback([](int code,const char* m){std::cerr<<code<<" "<<m<<"\n";});
        if(!glfwInit())throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW,GLFW_TRUE);
        int x=0,y=0;
        if(!a.hidden){
            int w,h;glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(),&x,&y,&w,&h);
            float scale=std::min({1.f,.94f*w/a.w,.9f*h/a.h});
            a.w=int(a.w*scale);a.h=int(a.h*scale);x+=(w-a.w)/2;y+=(h-a.h)/2;
        }
        auto window=glfwCreateWindow(a.w,a.h,u8"枕河 · 四时  |  Zhenhe",nullptr,nullptr);
        if(!window)throw std::runtime_error("OpenGL 4.1 Core is required");
        if(!a.hidden){glfwSetWindowPos(window,x,y);glfwSetWindowSizeLimits(window,760,480,GLFW_DONT_CARE,GLFW_DONT_CARE);}
        glfwMakeContextCurrent(window);
        if(!gladLoadGL((GLADloadfunc)glfwGetProcAddress))throw std::runtime_error("GLAD could not load OpenGL");
        std::cerr<<"OpenGL "<<glGetString(GL_VERSION)<<" / "<<glGetString(GL_RENDERER)<<"\n";
        {
            World world;world.build(a.model);
            placePlayer(a,app,world);
            Renderer renderer(world);checkGL();
            if(a.hidden){
                if(a.filmRate)a.showUI=!a.travelerFilm&&!a.paintingFilm&&!a.exploreFilm&&!a.movementFilm&&!a.journeyFilm;
                if(a.showUI)setupUI(window);
                if(a.gallery.empty())offscreen(window,a,app,renderer,world);
                else gallery(window,a,renderer,world);
                if(a.showUI)shutdownUI();
            }else{
                // Headless shots, films and benchmarks are reproducible and
                // never read or overwrite the player's settings.
                constexpr auto file="Zhenhe-input.ini";
                int zoom=app.panel.zoom;
                bool pointer=app.travel.clickWalk;
                if(std::ifstream previous{file})loadControls(previous,app);
                if(a.userScale)app.zoomUI(zoom);
                if(pointer)app.travel.clickWalk=true;
                ControlFile settings(file,app);
                if(a.resetKeys){
                    app.keys=Bindings{};
                    if(!settings.save(app,true))app.notify("保存失败，请检查目录权限");
                }
                run(window,app,renderer,world,settings);
                if(!settings.save(app))std::cerr<<"Cannot save "<<file<<"\n";
            }
        }
        glfwDestroyWindow(window);glfwTerminate();
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";
        std::ofstream("Zhenhe-error.log")<<e.what()<<"\n";
#ifdef _WIN32
        if(!hidden)MessageBoxA(nullptr,e.what(),"Zhenhe",MB_ICONERROR);
#else
        (void)hidden;
#endif
        glfwTerminate();return 1;
    }
}
