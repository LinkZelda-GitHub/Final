#pragma once
#include "world.hpp"
#include <memory>

namespace zh {
// A short walk to a visible point. Input owns the camera and steps the
// regular movement controller. This class never writes a player position.
class PointerWalk {
    struct Search;
    std::shared_ptr<Search> search;
    struct Point {vec3 p;float speed;};
    std::vector<Point> route;
    size_t next=0;
    vec3 destination{},marker{},previous{};
    vec2 heading{};
    unsigned relocation=0;
    float stalled=0;
    bool stopped=false;
    void fail();
public:
    static constexpr float range=20.f;
    // Hit is reconstructed from the rendered scene depth at the cursor.
    bool start(const World&,const Camera&,vec3 hit);
    bool active() const {return search||next<route.size();}
    bool blocked() const {return stopped;}
    void cancel();
    vec3 goal() const {return marker;}
    // World X/Z direction, scaled down at corners and on arrival.
    vec2 direction(const World&,const Camera&,float dt);
};
} // namespace zh
