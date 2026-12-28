#pragma once

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace zh::art {

enum class Motif {
    Time, Weather, Travel, Image, Map, Controller,
    Spring, Summer, Autumn, Winter,
    Sun, Cloud, Drizzle, Rain, Fog, Mist,
    Dawn, Noon, Dusk, Night,
    Keys, Pointer, Pad,
    Crag, Climb, Leap, Glider, Swim, Wade
};

namespace detail {
constexpr float tau=6.28318530718f;
inline ImU32 tint(ImU32 ink,float amount){
    auto alpha=(ink&IM_COL32_A_MASK)>>IM_COL32_A_SHIFT;
    return (ink&~IM_COL32_A_MASK)|(ImU32(alpha*amount+.5f)<<IM_COL32_A_SHIFT);
}

// The 32-unit stamps use the same pen as the riverside vignette. Below one
// pixel, attenuate the ink instead of losing a spoke or merging the hatching.
struct Pen {
    ImDrawList* dl;
    ImVec2 origin;
    float scale;
    ImU32 ink;
    ImVec2 pt(float x,float y) const{
        return {origin.x+x*scale,origin.y+y*scale};
    }
    void start(float x,float y) const{dl->PathLineTo(pt(x,y));}
    void bend(float x,float y,float u,float v,int n=4) const{
        dl->PathBezierQuadraticCurveTo(pt(x,y),pt(u,v),n);
    }
    void stroke(float width=1.85f,float alpha=1,bool closed=false) const{
        float w=width*scale;
        // Integral thickness uses the atlas' antialiased line strip. Keep
        // fractional widths on small icons where rounding would be visible.
        float pixel=std::max(1.f,std::floor(w+.5f));
        if(std::abs(pixel-w)<w*.13f)w=pixel;
        dl->PathStroke(tint(ink,alpha*std::min(1.f,w)),closed?ImDrawFlags_Closed:0,std::max(1.f,w));
    }
    void line(std::initializer_list<ImVec2> pts,float width=1.85f,float alpha=1,bool closed=false) const{
        for(auto p:pts)start(p.x,p.y);
        stroke(width,alpha,closed);
    }
    void dot(float x,float y,float r,float alpha=1) const{
        dl->AddCircleFilled(pt(x,y),r*scale,tint(ink,alpha));
    }
    void ring(float x,float y,float r,float width=1.85f,float alpha=1) const{
        int steps=std::clamp(int(3*r*std::sqrt(scale)),12,36);
        dl->PathArcTo(pt(x,y),r*scale,0,tau*(1-1.f/steps),steps-1);
        stroke(width,alpha,true);
    }
    void diamond(float x,float y,float a,float b,float alpha=1) const{
        dl->AddQuadFilled(pt(x,y-b),pt(x+a,y),pt(x,y+b),pt(x-a,y),tint(ink,alpha));
    }
    void sun(float x,float y,float radius) const{
        dot(x,y,radius,.21f);
        ring(x,y,radius,1.8f);
        for(int i=0;i<8;i++){
            float a=tau*i/8,dx=std::cos(a),dy=std::sin(a);
            float r=1.62f*radius,l=(i%2?.51f:.73f)*radius;
            start(x+dx*r,y+dy*r);start(x+dx*(r+l),y+dy*(r+l));
            stroke(1.92f,i%2?.82f:1.f);
        }
    }
    void cloud(float y) const{
        start(9,y);
        bend(3,y,3,y-4.6f);
        bend(3,y-9.2f,8.6f,y-9.4f);
        bend(11,y-15,16.4f,y-14.5f,5);
        bend(22,y-14.1f,23.1f,y-8.4f,5);
        bend(29,y-8.7f,29,y-4);
        bend(29,y,24,y);
        start(14,y);
        bend(11,y,11,y-2.7f);
        bend(11,y-5.5f,15.8f,y-5.5f);
        stroke(1.94f);
    }
    void ripples() const{
        line({{2.5f,20},{29.5f,20}});
        line({{7,24.5f},{21,24.5f}},1.7f,.83f);
        line({{23,24.5f},{26,24.5f}},1.7f,.83f);
        line({{12,28.5f},{20,28.5f}},1.65f,.68f);
    }
    void gamepad() const{
        start(10,7);bend(15,8.7f,22,7);
        bend(26.6f,5.8f,28,13);
        bend(32,27,27,25.8f,6);
        bend(24.9f,25.5f,21.2f,21);
        start(10.8f,21);
        bend(7.1f,25.5f,5,25.8f);
        bend(0,27,4,13,6);
        bend(5.4f,5.8f,10,7);
        stroke(1.9f);
        line({{7,14},{13,14}},2.1f);
        line({{10,11},{10,17}},2.1f);
        dot(20.4f,15.5f,1.5f);
        dot(24.3f,12.1f,1.5f);
    }
};
} // namespace detail

inline void icon(ImDrawList* dl,Motif kind,ImVec2 center,float size,ImU32 color){
    if(size<2.f||!(color&IM_COL32_A_MASK))return;
    const detail::Pen p{dl,{center.x-size*.5f,center.y-size*.5f},size/32.f,color};
    switch(kind){
    case Motif::Time:
        p.ring(16,16,12.1f);
        for(float s:{-1.f,1.f}){
            p.line({{16+9.1f*s,16},{16+11.5f*s,16}},1.7f);
            p.line({{16,16+9.1f*s},{16,16+11.5f*s}},1.7f);
        }
        p.line({{11.1f,12.6f},{16,16},{22.4f,8.9f}},2.05f);
        p.diamond(16,16,2.2f,2.2f);
        break;
    case Motif::Weather:
        p.start(7.2f,15.2f);p.bend(6,10.1f,10.6f,8.5f);
        p.bend(15.3f,6.9f,17.6f,11.5f);
        p.stroke();
        p.line({{5.1f,6.6f},{6.5f,8}});
        p.line({{11.8f,2},{11.8f,5.1f}});
        p.line({{18.1f,6.2f},{20.2f,4.2f}});
        p.line({{1.8f,13},{4.1f,13}});
        p.start(8,26);p.bend(3,26,3,22);
        p.bend(3,17.2f,9.5f,17.7f);
        p.bend(11.5f,12.4f,16.6f,13);
        p.bend(21.4f,13.2f,22.9f,18.1f);
        p.bend(29,16.9f,29,22);
        p.bend(29,26,23.6f,26);
        p.start(14.4f,26);p.bend(9.1f,26,11.5f,22.8f);
        p.bend(12.7f,21.1f,16.4f,21.5f);
        p.stroke();
        break;
    case Motif::Travel:
        p.ring(16,16,11.25f,1.65f);
        for(float s:{-1.f,1.f}){
            p.diamond(16,16+s*12,1.9f,2.7f);
            p.diamond(16+s*12,16,2.7f,1.9f);
        }
        p.line({{21.4f,8.5f},{19.2f,18.3f},{10.6f,23.5f},{12.8f,13.7f}},1.65f,1,true);
        dl->AddTriangleFilled(p.pt(21.4f,8.5f),p.pt(19.2f,18.3f),p.pt(12.8f,13.7f),color);
        break;
    case Motif::Image:
        p.line({{3.6f,5.3f},{28.4f,5.3f},{28.4f,26.7f},{3.6f,26.7f}},1.85f,1,true);
        p.line({{3.7f,22.7f},{10,15.1f},{15.2f,20.3f}},1.7f);
        p.line({{12.5f,23.8f},{21.5f,11.7f},{28,20.2f}},1.9f);
        p.dot(13.2f,10.7f,2.32f);
        break;
    case Motif::Map:
        p.line({{3.4f,7.3f},{11.9f,3.9f},{20.3f,7.3f},{28.6f,4},{28.6f,24.7f},
                {20.3f,28.1f},{11.9f,24.7f},{3.4f,28}},1.8f,1,true);
        p.line({{11.9f,4.6f},{11.9f,24.2f}},1.58f,.88f);
        p.line({{20.3f,8},{20.3f,27.4f}},1.58f,.88f);
        p.diamond(16,14.4f,2.23f,3.1f);
        break;
    case Motif::Controller:
        for(int i=0;i<3;i++){
            float y=7+i*9.f,x=i==1?21.f:11.f;
            p.line({{3,y},{x-3.4f,y}});
            p.line({{x+3.4f,y},{29,y}});
            p.line({{x-3.6f,y},{x,y-3.6f},{x+3.6f,y},{x,y+3.6f}},1.8f,1,true);
        }
        break;
    case Motif::Spring:
        for(int i=0;i<5;i++){
            float angle=detail::tau*i/5,x=std::sin(angle),y=-std::cos(angle);
            auto petal=[&](float s,float t){return p.pt(16+s*x-t*y,16+s*y+t*x);};
            dl->PathLineTo(petal(3.7f,-2));
            dl->PathBezierQuadraticCurveTo(petal(10,-8.5f),petal(13.2f,-2.6f),5);
            dl->PathBezierQuadraticCurveTo(petal(14.4f,0),petal(13.2f,2.6f),4);
            dl->PathBezierQuadraticCurveTo(petal(10,8.5f),petal(3.7f,2),5);
            p.stroke(1.78f);
            p.dot(16+6.7f*x,16+6.7f*y,1.f,.9f);
        }
        p.dot(16,16,2.23f);
        break;
    case Motif::Summer:
        p.start(16,22.9f);p.bend(6.2f,16,16,4.4f,7);p.bend(25.8f,16,16,22.9f,7);
        p.stroke(1.8f);
        for(float s:{-1.f,1.f}){
            p.start(16+s*4.7f,14.4f);p.bend(16+s*8.7f,11,16+s*13.1f,11.5f);
            p.bend(16+s*12.7f,21.7f,16+s,22.8f,6);p.stroke(1.8f);
        }
        p.line({{7,27.4f},{25,27.4f}},1.7f,.8f);
        break;
    case Motif::Autumn:
        p.line({{16,2.6f},{20,11.7f},{27.9f,7.7f},{25.4f,16.2f},{29.7f,17.7f},
                {21.3f,22.4f},{22.4f,26.3f},{16,24.1f},{9.6f,26.3f},{10.7f,22.4f},
                {2.3f,17.7f},{6.6f,16.2f},{4.1f,7.7f},{12,11.7f}},1.72f,1,true);
        p.line({{16,29.8f},{16,12.1f}},1.7f);
        p.line({{10.4f,15.9f},{16,21},{21.6f,15.9f}},1.47f);
        break;
    case Motif::Winter:
        for(int i=0;i<6;i++){
            float a=detail::tau*i/6,x=std::sin(a),y=-std::cos(a);
            p.line({{16,16},{16+x*13.5f,16+y*13.5f}});
            p.line({{16+x*10.5f+y*3.2f,16+y*10.5f-x*3.2f},
                    {16+x*7.f,16+y*7.f},
                    {16+x*10.5f-y*3.2f,16+y*10.5f+x*3.2f}},1.72f);
        }
        break;
    case Motif::Sun:
        p.sun(16,16,6.05f);
        break;
    case Motif::Cloud:
        p.cloud(22.5f);
        break;
    case Motif::Drizzle:
        p.cloud(18.7f);
        p.line({{12.5f,22},{10.7f,25.8f}});
        p.line({{21.2f,23.5f},{19.4f,27.3f}});
        break;
    case Motif::Rain:
        p.cloud(17.7f);
        p.line({{9,20.5f},{5,28.4f}},2.04f);
        p.line({{15,20.5f},{11.7f,27.1f}},2.04f);
        p.line({{21,20.5f},{16.6f,29.3f}},2.04f);
        p.line({{27,20.5f},{23.4f,27.7f}},2.04f);
        break;
    case Motif::Fog:
    case Motif::Mist:
        p.line({{4,13.5f},{11,6.2f},{14.3f,9.6f}},1.75f);
        p.line({{11,14},{20.4f,3.7f},{28,13.4f}},1.9f);
        p.line({{2,17.8f},{17,17.8f}});
        p.line({{19.6f,17.8f},{30,17.8f}});
        if(kind==Motif::Fog){
            p.line({{6,22.5f},{25,22.5f}});
            p.line({{2,27},{11,27}},1.8f,.83f);
            p.line({{13.5f,27},{29,27}},1.8f,.83f);
        }else for(float x:{10.f,17.f,24.f})
            p.line({{x,21},{x-3.1f,27.7f}},1.74f);
        break;
    case Motif::Dawn:
    case Motif::Dusk:
        dl->PathArcTo(p.pt(16,20),7.1f*p.scale,detail::tau*.5f,detail::tau,11);
        p.stroke();
        p.ripples();
        if(kind==Motif::Dawn){
            p.line({{16,10.5f},{16,3.3f}},1.92f);
            p.line({{12,7.1f},{16,3.1f},{20,7.1f}});
            p.line({{5,10.1f},{8.4f,13.5f}});
            p.line({{27,10.1f},{23.6f,13.5f}});
        }else{
            p.line({{16,2.9f},{16,10.1f}},1.92f);
            p.line({{12,6.3f},{16,10.3f},{20,6.3f}});
        }
        break;
    case Motif::Noon:
        p.sun(16,12.5f,4.58f);
        p.line({{3,24.5f},{29,24.5f}},1.7f,.9f);
        p.line({{9,28.6f},{23,28.6f}},1.7f,.77f);
        break;
    case Motif::Night:
        p.start(13.5f,4.5f);p.bend(1,8.3f,4.5f,19.9f,8);
        p.bend(8.4f,31.6f,20.6f,26.8f,8);
        p.bend(25.2f,24.9f,27.4f,19.6f);
        p.bend(8.6f,22.9f,13.5f,4.5f,10);p.stroke(1.85f);
        p.diamond(21.6f,8,2.49f,4.58f);
        p.diamond(27.1f,13.7f,1.49f,2.5f);
        break;
    case Motif::Keys:
        for(int i=0;i<4;i++){
            float x=i==0?16.f:i*10.f-4,y=i==0?10.f:21.f;
            dl->AddRect(p.pt(x-3.7f,y-4.3f),p.pt(x+3.7f,y+4.3f),color,p.scale*1.45f,0,
                        std::max(1.f,p.scale*1.7f));
        }
        p.diamond(16,10,1.5f,2.3f);
        break;
    case Motif::Pointer:
        p.line({{4.5f,3.4f},{25.2f,15.8f},{17.7f,17.5f},{24.8f,25.7f},
                {20.7f,28.8f},{14,20.9f},{10.5f,27.1f}},1.85f,1,true);
        p.line({{16,7},{17.8f,3.3f}},1.8f);
        p.line({{21.7f,9.8f},{25.4f,6.7f}},1.8f);
        break;
    case Motif::Crag:
        // Broken outlines leave a seam of mist between the two rock faces.
        p.line({{2,25},{8,13.5f},{11.4f,18.5f}},1.85f,.85f);
        p.line({{7.5f,25},{17.7f,5},{28.5f,25}},2.f);
        p.line({{13.9f,12.6f},{16.5f,14.1f},{18.1f,11.9f},{20.6f,14.4f},{21.8f,12.8f}},1.55f);
        p.line({{12,25},{24,25}},1.58f,.87f);
        p.dot(6.8f,6.9f,2.8f,.87f);
        break;
    case Motif::Climb:
        p.line({{29,3},{23,3},{22,12.5f},{26,13},{24,20},{20,20.9f},{19,29}},1.8f,.78f);
        p.dot(11.9f,7.8f,2.9f);
        p.line({{5,15},{11.8f,12.1f},{16,11},{18.7f,4.5f}},2.32f);
        p.line({{12.2f,12},{9.5f,19},{7.9f,23.2f},{3.5f,26}},2.64f);
        p.line({{9.6f,19},{16.8f,17.2f},{18.6f,21.4f}},2.5f);
        break;
    case Motif::Leap:
        p.dot(18.5f,6.4f,2.8f);
        p.line({{4,10},{10,11.5f},{15,10.5f},{19.3f,12.7f},{24.5f,9.6f}},2.22f);
        p.line({{15,10.5f},{11,16},{8.3f,20.75f},{3.6f,19}},2.64f);
        p.line({{11,16},{18.8f,16.8f},{21.6f,23.6f}},2.5f);
        p.line({{2.4f,25.1f},{9.7f,25},{11.2f,29}},1.8f,.83f);
        p.line({{24.2f,29},{25.6f,25.2f},{30,25.2f}},1.8f,.83f);
        break;
    case Motif::Wade:
    case Motif::Swim:
        if(kind==Motif::Swim){
            p.dot(22.1f,11.f,3.34f);
            p.line({{4.4f,17.9f},{13.4f,13.3f},{19.8f,16.2f}},2.9f);
            p.line({{14.8f,14.f},{10.f,7.7f},{16.1f,4.4f}},2.6f);
        }else{
            p.dot(17.9f,5.6f,2.98f);
            p.line({{16.5f,10.1f},{13.7f,16.6f},{10.1f,20.4f}},2.8f);
            p.line({{14.1f,15.7f},{19.4f,15.7f},{20.6f,20.8f}},2.1f);
            p.line({{7.f,15.2f},{10.6f,10.3f},{16.f,10.1f},{20.9f,12.f},{25.8f,10.6f}},1.92f);
        }
        for(float y:{20.6f,26.3f}){
            p.start(2,y);p.bend(5.5f,y+3.6f,9,y);
            p.bend(12.5f,y+3.6f,16,y);p.bend(19.5f,y+3.6f,23,y);
            p.bend(26.5f,y+3.6f,30,y);p.stroke(1.96f);
        }
        break;
    case Motif::Glider:
        // Swallow wings, two suspension lines and a seated pilot.
        p.start(1.4f,12.4f);p.bend(7.6f,4.25f,16,4.25f,6);
        p.bend(24.4f,4.25f,30.6f,12.4f,6);
        p.bend(21,9.5f,16,13.3f);p.bend(10,9.5f,1.4f,12.4f);
        p.stroke(1.8f);
        for(float s:{-1.f,1.f}){
            p.line({{16+s*10.1f,12.2f},{16+s*3.13f,21.9f}},1.68f);
            p.start(16,4.5f);p.bend(16+s*4,6,16+s*5.45f,10.74f);p.stroke(1.47f,.86f);
        }
        p.dot(16,18.2f,2.15f);
        p.line({{12.5f,21.2f},{16,22.2f},{19.5f,21.2f}},2.2f);
        p.line({{16,22.2f},{16,25.6f},{19.7f,26.2f},{20.9f,29}},2.2f);
        break;
    case Motif::Pad:
        p.gamepad();
        break;
    }
}

namespace detail {
// A wash between two contours, kept as a single strip so no dark seams appear
// where adjacent translucent faces meet. Used for the hills, roofs and arch.
struct Strip {
    const Pen& pen;
    ImU32 top,base;
    ImVec2 a{},b{},uv=ImGui::GetFontTexUvWhitePixel();
    Strip(const Pen& p,float edge,float bottom)
        :pen(p),top(tint(p.ink,edge)),base(tint(p.ink,bottom)){}
    void begin(float x,float y,float z){a=pen.pt(x,y);b=pen.pt(x,z);}
    void next(float x,float y,float z){
        auto d=pen.dl;
        ImVec2 l=a,r=b;
        begin(x,y,z);
        d->PrimReserve(6,6);
        d->PrimVtx(l,uv,top);d->PrimVtx(a,uv,top);d->PrimVtx(b,uv,base);
        d->PrimVtx(l,uv,top);d->PrimVtx(b,uv,base);d->PrimVtx(r,uv,base);
    }
};

inline void hills(const Pen& p,std::initializer_list<ImVec2> crest,float opacity){
    Strip wash(p,opacity,0);
    auto i=crest.begin();
    wash.begin(i->x,i->y,52);
    for(++i;i!=crest.end();++i)wash.next(i->x,i->y,52);
    p.line(crest,.72f,opacity*1.27f);
}

// Swept roof with lifted tips, an exposed line of rafters and a ridge cap.
inline void roof(const Pen& p,float x,float y,float half,float rise,float alpha){
    Strip tile(p,.5f*alpha,.91f*alpha);
    tile.begin(x-half,y-1.8f,y-1.3f);
    tile.next(x-.78f*half,y-.8f,y);
    tile.next(x-.32f*half,y-rise*.62f,y+.56f);
    tile.next(x-.12f*half,y-rise,y+.63f);
    tile.next(x+.12f*half,y-rise,y+.63f);
    tile.next(x+.32f*half,y-rise*.62f,y+.56f);
    tile.next(x+.78f*half,y-.8f,y);
    tile.next(x+half,y-1.8f,y-1.3f);
    p.start(x-half,y-2.4f);p.bend(x-half*.91f,y+.8f,x,y+.55f,5);
    p.bend(x+half*.91f,y+.8f,x+half,y-2.4f,5);p.stroke(.97f,alpha);
}
inline void house(const Pen& p,float x,float y,float half,float alpha){
    float e=.73f*half;
    p.dl->AddRectFilledMultiColor(p.pt(x-e,y),p.pt(x+e,53),tint(p.ink,.13f*alpha),
        tint(p.ink,.13f*alpha),tint(p.ink,.44f*alpha),tint(p.ink,.44f*alpha));
    for(float s:{-1.f,1.f}){
        float u=x+s*e;
        p.line({{u,y},{u,53}},1.1f,alpha);
        p.line({{x+s*.31f*e,y+1},{x+s*.31f*e,53}},.92f,.79f*alpha);
    }
    if(half>12.f){
        for(float s:{-1.f,1.f}){
            float u=x+s*e*.52f;
            p.line({{u,y+2},{u,50}},1.36f,.6f*alpha);
            p.diamond(x+s*e*1.17f,y+2.4f,.98f,1.85f,alpha);
        }
        p.line({{x-e,y+4.6f},{x+e,y+4.6f}},.76f,alpha);
    }
    roof(p,x,y,half,half*.34f,alpha);
}
inline void willow(const Pen& p){
    p.start(283,53);p.bend(290,41,285,36);p.bend(282,31,286,22);
    p.stroke(1.64f,.86f);
    p.start(286,44);p.bend(296,36,293,31);p.bend(291,26,297,22);
    p.stroke(1.1f,.88f);
    p.start(285,37);p.bend(280,23,270,28);
    p.stroke(1.02f,.89f);
    // Unmatched lengths break up the drooping sprays at the waterline.
    auto spray=[&](float x,float y,float dir){
        p.start(x-dir*7,y+1);
        p.bend(x,y-6,x+dir*8.2f,y+1);
        p.stroke(.96f,.82f);
        for(float i:{-2.f,-1.f,0.f,1.f,2.f}){
            float u=x+i*2.21f,len=12.f+3.8f*std::sin(x+4.6f*i);
            p.start(u,y-2.4f+i*i*.29f);
            p.bend(u+dir*5,y+2,u+dir*2.2f,y+len*.64f,5);
            p.bend(u+dir*.96f,y+len-2,u+dir*2.1f,y+len,3);
            p.stroke(.82f,.79f);
        }
    };
    spray(272,26,-1);
    spray(292,21,1);
    spray(300,33,1);
}
inline void tower(const Pen& p){
    constexpr float x=235.f;
    p.line({{x,1.8f},{x,11.5f}},1.09f,.95f);
    p.diamond(x,6.7f,1.76f,2.7f);
    for(int i=0;i<6;i++){
        float y=15+6.8f*i,half=9.6f+1.42f*i,e=.56f*half;
        float rise=i==0?5.7f:3.63f;
        roof(p,x,y,half,rise,.98f);
        p.line({{x-e,y+1},{x-e,y+4.45f}},1.08f);
        p.line({{x+e,y+1},{x+e,y+4.45f}},1.08f);
        p.diamond(x,y+2.68f,1.66f,1.66f,.95f);
        if(p.scale>.94f)p.line({{x-e-1.35f,y+4.28f},{x+e+1.35f,y+4.28f}},.75f,.89f);
    }
    p.line({{214,53.3f},{257,53.3f}},1.37f);
}
inline void bridge(const Pen& p){
    constexpr float x=114;
    auto outer=[](float d){return 34.f+.00643f*d*d;};
    Strip stone(p,.38f,.17f);
    stone.begin(x-54,outer(-54),53);
    for(int i=-13;i<=13;i++){
        float d=i*3.91f;
        stone.next(x+d,outer(d),std::min(53.f,37.4f+.0193f*d*d));
    }
    stone.next(x+54,outer(54),53);
    // The underside of the arch and the parapet converge at the banks.
    p.start(x-54,53);p.bend(x,15,x+54,53,21);p.stroke(1.3f,.94f);
    p.start(x-28.5f,53);p.bend(x,21.8f,x+28.5f,53,15);p.stroke(1.26f);
    p.start(x-54,49.6f);p.bend(x,11.6f,x+54,49.6f,21);p.stroke(.86f,.97f);
    for(int i=-6;i<=6;i++){
        float d=i*8.56f,y=outer(d);
        p.line({{x+d,y+.1f},{x+d,y-4.45f}},1.19f,.97f);
        if(i%3==0)p.diamond(x+d,y-4.9f,1.26f,1.4f);
    }
    for(float s:{-1.f,1.f}){
        float u=x+35.8f*s;
        p.start(u-4,52.8f);p.bend(u,44.3f,u+4,52.8f,7);p.stroke(.98f,.88f);
        p.line({{u-7*s,53},{u+18*s,53}},.86f,.81f);
    }
}
inline void boat(const Pen& p){
    p.start(149,55);p.bend(171,59.3f,190,53.8f,7);p.stroke(1.16f);
    p.start(152,56);p.bend(172,62.1f,187,54.9f,7);p.stroke(1.67f,.92f);
    // Low woven canopy, a forked punt pole and a straw hat.
    p.start(164,56.5f);p.bend(164,49.3f,169,49.3f);
    p.start(176,49.3f);p.bend(180,49.7f,180,55.6f);p.stroke(1.15f);
    p.start(171,56.5f);p.bend(171,49.2f,176,49.3f);p.stroke(.91f,.89f);
    p.line({{175,51.5f},{175.8f,55.9f}},4.9f,.41f);
    p.line({{154,55.8f},{155.4f,51.1f},{156.6f,48.5f}},2.56f);
    p.line({{157.3f,50.6f},{152.2f,50.9f},{150.5f,50.1f}},1.22f);
    p.dl->AddTriangleFilled(p.pt(152.7f,46.6f),p.pt(157.7f,44.2f),p.pt(161.5f,48.3f),p.ink);
    p.line({{154.4f,47},{140,61}},1.f,.88f);
    p.line({{144,61},{163,61}},.71f,.87f);
}
} // namespace detail

// The left and right banks dissolve into the host panel. A fixed vertical
// scale keeps the tower and bridge in proportion as their frame changes.
inline void riverside(ImDrawList* dl,ImVec2 min,ImVec2 max,ImU32 color){
    float w=max.x-min.x,h=max.y-min.y;
    if(w<8||h<4||!(color&IM_COL32_A_MASK))return;
    float scale=std::min(h/72.f,w/276.f);
    const detail::Pen p{dl,{min.x+w*.5f-168*scale,min.y+h*.5f-36*scale},scale,color};
    dl->PushClipRect(min,max,true);
    int first=dl->VtxBuffer.Size;
    p.dot(173,20.5f,13.2f,.38f);
    p.ring(173,20.5f,13.2f,.87f,.68f);
    detail::hills(p,{{0,34},{21,29},{33,19},{39,21},{46,14},{50,14},{52,12},{59,17},{65,16},{75,27},{78,27},{83,33},
           {91,31},{98,35},{103,36},{115,37},{129,43},{137,39},{144,40},{161,36},{172,38},{181,31},{187,25},
           {191,22},{204,14},{207,17},{211,18},{214,16},{223,28},{230,31},{250,34},{264,26},{268,25},{274,27},
           {296,14},{303,19},{311,18},{321,28},{336,32}},.14f);
    detail::hills(p,{{0,42},{28,28},{36,26},{45,30},{66,37},{77,33},{88,43},{103,41},
           {124,46},{153,39},{165,42},{179,36},{190,32},{205,37},{221,44},{239,39},
           {252,35},{270,19},{278,26},{302,35},{319,33},{336,41}},.23f);
    p.line({{32,24},{69,24}},.71f,.74f);
    p.line({{62,21.3f},{79,21.3f}},.7f,.56f);
    p.line({{180,32},{201,32}},.8f,.71f);
    p.line({{186,28.4f},{212,28.4f}},.75f,.69f);
    p.line({{245,31.3f},{269,31.3f}},.76f,.54f);
    for(ImVec2 bird: {ImVec2{106,11},ImVec2{120,17},ImVec2{136,13}}){
        float x=bird.x,y=bird.y;
        p.start(x-5,y-2.8f);p.bend(x-.8f,y-2,x,y,3);p.bend(x+1.9f,y-3.7f,x+5,y-3.7f,3);
        p.stroke(1.16f,.93f);
    }
    detail::house(p,16,45,9,.7f);
    detail::house(p,37,40,15,.87f);
    detail::willow(p);
    detail::house(p,259,42,14,.89f);
    detail::house(p,209,43,12,.84f);
    detail::tower(p);
    const detail::Pen crossing{dl,p.pt(-11,0),scale,color};
    detail::bridge(crossing);
    detail::boat({dl,p.pt(11,0),scale,color});

    // A broken reflection of the arch. Short, tapered strokes catch the
    // moonlight at different distances from the two quays.
    for(float d:{-1.f,1.f}){
        crossing.start(114+28.5f*d,53.4f);
        crossing.bend(114+21*d,59.7f,114+13.6f*d,61.1f,5);
        p.stroke(.8f,.72f);
    }
    for(ImVec2 ripple: {ImVec2{68,58},ImVec2{212,59},ImVec2{115,63},ImVec2{63,64},
                       ImVec2{242,65},ImVec2{149,68},ImVec2{263,58},ImVec2{282,61},
                       ImVec2{224,68},ImVec2{190,64},ImVec2{40,61},ImVec2{224,59}})
        p.diamond(ripple.x,ripple.y,18,.78f,.72f);
    p.line({{6,53.2f},{75,53.2f}},1.45f,.61f);
    p.line({{199,53.2f},{330,53.2f}},1.4f,.75f);
    p.line({{213,56},{257,56}},1.12f,.54f);
    p.line({{222,61.7f},{253,61.7f}},1.3f,.61f);
    p.line({{23,56.5f},{61,56.5f}},1.14f,.56f);
    p.line({{87,66.3f},{132,66.3f}},.97f,.41f);
    p.line({{165,63.8f},{191,63.8f}},1.1f,.82f);
    for(int i=first;i<dl->VtxBuffer.Size;i++){
        auto& v=dl->VtxBuffer[i];
        float u=std::abs(v.pos.x-(min.x+w*.5f))/std::min(.5f*w,168.f*scale);
        float f=std::clamp((1.f-u)*3.25f,0.f,1.f);
        v.col=detail::tint(v.col,f*f*(3-2*f));
    }
    dl->PopClipRect();
}

} // namespace zh::art
