#pragma once
#include "world.hpp"

namespace zh {
// Local input is (right, forward). The view itself is never steered by a
// change in travel direction. Releasing both axes stops in the same frame.
class WalkInput {
    vec2 velocity{};
    unsigned relocation=0;
public:
    void reset(){velocity={};}
    void move(const World& world,Camera& camera,vec2 axis,float baseSpeed,
              bool sprint,bool precise,float dt,bool assist);
};
} // namespace zh
