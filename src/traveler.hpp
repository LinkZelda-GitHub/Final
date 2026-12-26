#pragma once
#include "world.hpp"
#include <memory>

namespace zh {
// One mesh with stable vertex/index order. Only world-space positions and
// normals change when the skeleton moves. Foot positions are in metres.
class Traveler {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    // Interactive drawing asks only for joint matrices. Tests and other
    // CPU consumers can keep a live reference to the fully posed mesh.
    enum class Output { LiveMesh, Palette };
    explicit Traveler(Output output=Output::LiveMesh);
    struct SkinVertex {
        vec3 position,normal;
        vec4 weights;
        vec3 shift,turn;
    };
    struct Palette {
        std::array<mat4,24> joints;
        vec2 expression;
    };
    std::vector<SkinVertex> skinVertices() const;
    Palette palette() const;
    ~Traveler();
    // A non-owning contact surface for raised decks and stair flights.
    // Bind before reset(). A null world keeps the original terrain sampler.
    void setWorld(const World* world);
    // World-space air velocity in X/Z, shared with the vegetation and rain.
    void setWind(vec2 velocity);
    void reset(vec3 feet,float yaw);
    // In first person yaw is the viewing direction. Travel can then be
    // backwards or sideways relative to the torso, with the same foot locks.
    void update(vec3 feet,float yaw,float dt,bool firstPerson=false);
    // In Palette mode, call mesh() again for a fresh CPU snapshot.
    const Mesh& mesh() const;
    int firstPersonIndices() const;
    // Full-body silhouette for reduced-resolution secondary views.
    const std::vector<uint32_t>& proxyIndices() const;
    // Contact point on each sole, including any height through a swing.
    std::array<vec3,2> soles() const;
};
}
