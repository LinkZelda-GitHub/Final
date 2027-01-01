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
    // Remaining first-person view displacement on each arm, left then right.
    vec2 firstPersonLean() const;
    // Free space and collar setback, in the same bind units as the
    // near-view offsets in traveler.vert. World-space contacts use metres.
    vec2 firstPersonFit() const;
    // Offset the collar in the eye view without displacing either grip.
    float boatSetback(const Camera& view,float lowerEdge) const;
    ~Traveler();
    // A non-owning contact surface for decks, stairs, banks and riverbed.
    // Bind before reset(). A null world keeps the original terrain sampler.
    void setWorld(const World* world);
    // World-space air velocity in X/Z, shared with the vegetation and rain.
    void setWind(vec2 velocity);
    void reset(vec3 feet,float yaw);
    // In first person yaw is the viewing direction. Travel can then be
    // backwards or sideways relative to the torso, with the same foot locks.
    void update(vec3 feet,float yaw,float dt,bool firstPerson=false);
    // Includes wall holds, glider, swimming and wading. Use this for
    // water even when the character can stand on the riverbed.
    void traversal(const Camera& camera,float dt);
    // World-space cloth, spars and suspension lines. Empty when folded.
    const Mesh& wing() const;
    // Seated pose and oar contacts in world metres.
    void row(vec3 seat,float yaw,vec3 gripL,vec3 gripR,float reach,float lean,float t,
             vec3 pier={},float weight=1.f,float shoreYaw=0.f);
    // In Palette mode, call mesh() again for a fresh CPU snapshot.
    const Mesh& mesh() const;
    int firstPersonIndices() const;
    // Full-body silhouette for reduced-resolution secondary views.
    const std::vector<uint32_t>& proxyIndices() const;
    // Contact point on each sole, including any height through a swing.
    std::array<vec3,2> soles() const;
    // Unlike the rolling support point, the middle of a planted sole
    // stays still when weight shifts from heel to toe.
    struct Boot {
        vec3 center;
        vec2 forward;
        float clearance;
        bool planted;
    };
    std::array<Boot,2> boots() const;
};
}
