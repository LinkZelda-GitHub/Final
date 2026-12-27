#pragma once
#include "interface.hpp"
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace zh {
// Keep only explicit comfort preferences. A new walk starts in the same
// place, stopped, with the usual camera, weather and keyboard shortcuts.
inline std::string controlSettings(const App& a){
    const auto& t=a.travel;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(std::numeric_limits<float>::max_digits10)
       <<"uiPercent="<<std::lround(100*menuZoom[a.panel.zoom])<<'\n'
       <<"pointAndWalk="<<t.clickWalk<<'\n'
       <<"dragLook="<<t.dragLook<<'\n'
       <<"mouseSensitivity="<<t.sensitivity<<'\n'
       <<"walkSpeed="<<t.walkSpeed<<'\n'
       <<"smoothTurn="<<t.assist<<'\n'
       <<"centerDot="<<t.centerDot<<'\n'
       <<"invertY="<<t.invertY<<'\n'
       <<"hints="<<t.hints<<'\n'
       <<"gamepad="<<t.padEnabled<<'\n'
       <<"stickSensitivity="<<t.padSensitivity<<'\n';
    return out.str();
}
inline void loadControls(std::istream& input,App& a){
    auto& t=a.travel;
    char line[160];
    for(int i=0;i<64&&input.getline(line,sizeof line);++i){
        std::istringstream field(line);
        field.imbue(std::locale::classic());
        std::string key;
        float value;
        if(!std::getline(field,key,'=')||!(field>>value)||!std::isfinite(value))continue;
        field>>std::ws;
        if(!field.eof())continue;
        if(key=="uiPercent"){
            for(int k=0;k<int(menuZoom.size());++k)if(std::lround(100*menuZoom[k])==value)a.zoomUI(k);
        }else if(key=="mouseSensitivity"&&value>=.25f&&value<=2.5f)t.sensitivity=value;
        else if(key=="stickSensitivity"&&value>=.35f&&value<=2.4f)t.padSensitivity=value;
        else if(key=="walkSpeed"&&value>=1.1f&&value<=3.4f)t.walkSpeed=value;
        else if(value==0||value==1){
            if(key=="pointAndWalk")t.clickWalk=value!=0;
            else if(key=="dragLook")t.dragLook=value!=0;
            else if(key=="smoothTurn")t.assist=value!=0;
            else if(key=="centerDot")t.centerDot=value!=0;
            else if(key=="invertY")t.invertY=value!=0;
            else if(key=="hints")t.hints=value!=0;
            else if(key=="gamepad")t.padEnabled=value!=0;
        }
    }
}
} // namespace zh
