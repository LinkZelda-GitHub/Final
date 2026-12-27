#include "bell.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <vector>
#include <cstring>
#endif

namespace zh {
#ifdef _WIN32
namespace {
// One non-musical impact. The inharmonic modes decay independently.
// Store the wave in memory for the entire lifetime of PlaySound's reader.
std::vector<char> bronze(){
    constexpr int hz=24000,count=hz*7,bytes=count*2;
    std::vector<char> wav(44+bytes);
    auto put=[&](int k,unsigned value,int n=4){
        for(int i=0;i<n;i++)wav[k+i]=char((value>>(8*i))&255u);
    };
    std::memcpy(wav.data(),"RIFF",4);put(4,36+bytes);
    std::memcpy(wav.data()+8,"WAVEfmt ",8);put(16,16);
    put(20,1,2);put(22,1,2);put(24,hz);put(28,hz*2);put(32,2,2);put(34,16,2);
    std::memcpy(wav.data()+36,"data",4);put(40,bytes);
    struct Mode {double frequency,energy,decay;};
    constexpr Mode partials[]={{146.3,.187,.78},{148.1,.056,.89},{311.8,.164,1.02},
        {430.6,.133,1.62},{525.4,.052,1.36},{723.9,.074,1.46},{976,.04,2.53},
        {1317.2,.031,3.74},{1850.9,.016,5.1},{104.8,.135,24.1},{2137.7,.029,67.9}};
    for(const auto& mode:partials){
        // Complex rotation avoids thousands of sin/exp calls at the strike.
        double phase=mode.frequency*6.283185307179586/hz,d=std::exp(-mode.decay/hz);
        double x=d*std::cos(phase),y=d*std::sin(phase);
        double a=mode.energy*25300,b=0;
        int start=int(bellImpact*hz);
        for(int i=start;i<count;i++){
            double next=a*x-b*y;
            b=b*x+a*y;a=next;
            int old=static_cast<int16_t>(uint8_t(wav[44+2*i])|(uint8_t(wav[45+2*i])<<8));
            double window=std::min({1.,(i-start)/87.,(count-i)/3400.});
            put(44+2*i,unsigned(std::clamp(old+int(window*b),-32767,32767)),2);
        }
    }
    return wav;
}
struct BellSample {
    const std::vector<char> wave=bronze();
    bool started=false;
    ~BellSample(){
        // A player can exit during the seven-second tail. Stop the async
        // reader before releasing the buffer that backs SND_MEMORY.
        if(started)PlaySoundA(nullptr,nullptr,0);
    }
};
BellSample& bellSample(){
    static BellSample sample;
    return sample;
}
}
#endif
void prepareBell(){
#ifdef _WIN32
    (void)bellSample();
#endif
}
void strikeBell(){
#ifdef _WIN32
    auto& sample=bellSample();
    if(PlaySoundA(sample.wave.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT))sample.started=true;
#endif
}
} // namespace zh
