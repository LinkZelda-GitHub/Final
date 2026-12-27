#pragma once
#include "world.hpp"

namespace zh::ridge {
// The lower tea walk is continuous under the eastern edge of the high
// lookout. Both paths share the same two middle landings.
constexpr float first=lane+16*.174f,tea=first+16*.174f;
constexpr float bridge=tea+8*.174f,top=bridge+18*.174f;
constexpr float startX=-20.82f,firstEndX=-25.62f;
constexpr float valleyX=-27.30f,passX=-31.61f;
constexpr float outside=-26.19f,inside=-28.41f,upper=-30.57f,brow=-32.70f;
struct Approach {
    float gate,dir; // +Z from the north, -Z from the south.
    constexpr float foot() const {return gate+1.21f*dir;}
    constexpr float head() const {return foot()+4.32f*dir;}
    constexpr float turn() const {return head()+1.22f*dir;}
    constexpr float exit() const {return head()+2.44f*dir;}
    constexpr float upperFoot() const {return exit()+(dir>0?3.12f:0.f);}
    constexpr float summit() const {return upperFoot()+4.90f*dir;}
};
constexpr Approach north{-27.50f,1},south{6.66f,-1};
constexpr float stream=.5f*(north.exit()+north.upperFoot());
constexpr float summitZ=.5f*(north.summit()+south.summit());
constexpr float summitX=-28.89f,alleyX=-17.51f;
inline std::array<vec2,6> ascent(Approach a){
    return {{{alleyX,a.gate},{valleyX,a.gate},{valleyX,a.turn()},
             {passX,a.turn()},{passX,summitZ},{summitX,summitZ}}};
}
}
