#pragma once
#include "world.hpp"
#include <memory>

namespace zh {
struct Lens {
    Camera view;                // Render pose. The navigation pose remains untouched.
    float shift=0;              // Off-axis vertical projection in NDC.
    float arm=0;
    float actorOpacity=0;
    bool cut=true;
    bool relocated=false; // Perspective changes cut image history but preserve the stride.
    mat4 projection(float aspect,float nearZ,float farZ)const;
};

class CameraRig {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit CameraRig(const World& world);
    ~CameraRig();
    Lens evaluate(const Camera& player,const Options& opt,float seconds,float aspect);
};
}
