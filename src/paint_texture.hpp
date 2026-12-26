#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace zh {
// A colourless tile of curved, overlapping filbert strokes. Red stores
// coverage, green selects a pigment, blue stores relief, alpha is paint load.
// Neutral channels are centred at 0.5 for ordinary hardware mip filtering.
constexpr int paintTileSize=512;
inline std::vector<uint8_t> paintTile(){
    constexpr int side=paintTileSize;
    std::vector<uint8_t> pixels(side*side*4,128);
    for(int i=0;i<side*side;i++)pixels[i*4]=0;
    std::mt19937 rng(0x7259a376);
    auto rand01=[&](){return float(rng()>>8)/16777216.f;};
    auto clamp=[](float a){return std::clamp(a,0.f,1.f);};
    // Several ridges travel the full width of each stroke. Each group of
    // bristles has its own reach, so the two ends are not mirror images.
    for(int i=0;i<872;i++){
        float fine=i>689?.59f:1.f;
        int cx=int(rng()%side),cy=int(rng()%side);
        float a=(17+29*rand01())*fine,b=(4.6f+6.3f*rand01())*fine;
        float tilt=(rand01()-.5f)*.381f;
        float bend=(rand01()-.4f)*1.07f;
        float value=rand01(),pigment=rand01(),phase=6.283f*rand01();
        float push=rand01()-.5f;
        std::array<float,32> teeth;
        for(auto& reach:teeth)reach=rand01()-.5f;
        int limit=int(std::ceil(b*1.47f+std::abs(tilt)*a+a*.09f));
        for(int x=-int(a);x<=int(a);x++){
            float t=x/a,t2=t*t;
            float center=tilt*x+b*(bend*(.5f-t2)+.052f*std::sin(phase+t*6.f));
            float taper=std::sqrt(std::max(0.f,1.f-t2*t2));
            float width=b*(.94f-push*t*.53f)*taper;
            for(int y=-limit;y<=limit;y++){
                float h=(y-center)/(width+.01f);
                if(std::abs(h)>1.21f)continue;
                float bristle=std::clamp(14.f+13.f*h,0.f,30.f);
                int k=int(bristle);
                float tooth=teeth[k]+(teeth[k+1]-teeth[k])*(bristle-k);
                float along=1.f-std::abs(t)+tooth*.218f;
                float across=1.f-std::abs(h)+.064f*std::sin(t*10+phase);
                float footprint=clamp(across*4.13f)*clamp(along*8.4f);
                if(footprint<.003f)continue;
                float lift=.38f*std::sin(h*16+phase+t)+.27f*std::sin(29*h+phase)+tooth*.71f;
                float ridge=clamp((std::abs(h)-.42f)*2.f)*h+.37f*(t-.14f);
                float opacity=clamp(.81f+tooth*.22f-.106f*t);
                auto index=4*(((cy+y+side)%side)*side+(cx+x+side)%side);
                float pressure=clamp(opacity+.18f*lift);
                float channels[]={pressure,pigment,.5f+.383f*ridge+.258f*lift,
                                  value+.153f*lift-.057f*t};
                for(int j=0;j<4;j++){
                    auto& prev=pixels[index+j];
                    prev=uint8_t(.5f+prev+(255.f*clamp(channels[j])-prev)*footprint);
                }
            }
        }
    }
    return pixels;
}
}
