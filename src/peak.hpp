#pragma once
#include "ridge_layout.hpp"

namespace zh {
void buildPeak(World& world);

namespace peak {
// Coordinates are at the soles. The first sheltered stop is reached from
// the west opening in the pavilion. The summit faces the river.
constexpr float axis=ridge::summitZ;
constexpr float approachYaw=-90.f,summitYaw=90.f;
struct Ledge {
    float face,top;
    const char* name;
};
inline constexpr std::array<Ledge,4> ledges{{
    {-36.90f,19.42f,"听松崖"},
    {-39.30f,27.35f,"石泉台"},
    {-41.95f,36.53f,"望江台"},
    {-44.70f,45.16f,"栖云峰"}
}};
inline constexpr vec3 approach{-35.41f,ridge::top,axis};
inline constexpr vec3 summit{-46.16f,ledges.back().top,axis};
}
}
