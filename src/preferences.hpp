#pragma once
#include "interface.hpp"
#include <iomanip>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <utility>
#include <limits>
#include <locale>
#include <sstream>

namespace zh {
// Key overrides follow the original comfort preferences. The old file
// stays valid and loading a layout never restores held inputs.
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
    a.keys.write(out);
    return out.str();
}
inline void loadControls(std::istream& input,App& a){
    auto& t=a.travel;
    Bindings parsed=a.keys;
    char line[256];
    for(int i=0;i<actionCount+64&&input.getline(line,sizeof line);++i){
        std::istringstream field(line);
        field.imbue(std::locale::classic());
        std::string key;
        float value;
        if(!std::getline(field,key,'='))continue;
        if(key.compare(0,5,"bind.")==0){
            std::string codes;
            std::getline(field,codes,'\r');
            parsed.readField(key.substr(5),codes);
            continue;
        }
        if(!(field>>value)||!std::isfinite(value))continue;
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
    // A swap spans two records. Validate the whole layout only after both
    // sides have been read, never install conflicting or incomplete rows.
    if(parsed.valid())a.keys=parsed;
}

// Keep the last readable version until a complete replacement has reached
// the same directory. A read-only installation may still play in memory.
class ControlFile {
    std::filesystem::path file;
    std::string saved;
public:
    ControlFile(std::filesystem::path path,const App& a):file(std::move(path)),saved(controlSettings(a)){}
    bool save(const App& a,bool force=false){
        auto next=controlSettings(a);
        if(!force&&next==saved)return true;
        auto tmp=file;
        tmp+="."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".tmp";
        std::ofstream stream(tmp,std::ios::binary);
        if(!stream)return false;
        stream<<next;
        stream.close();
        std::error_code ec;
        if(stream)std::filesystem::rename(tmp,file,ec);
        if(!stream||ec){
            std::filesystem::remove(tmp,ec);
            return false;
        }
        saved=std::move(next);
        return true;
    }
};
} // namespace zh
