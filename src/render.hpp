#pragma once
#include "world.hpp"
#include <memory>
namespace zh {
class Renderer {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    Renderer(const World& world);
    ~Renderer();
    void draw(const Camera& cam,const Clock& clock,const Options& settings,float time,int width,int height,
              int previewOffset=0);
    // Normalized window coordinates, upper left at (0,0). Samples use the
    // actual display lens even as the follow camera retracts under eaves.
    bool groundHit(vec2 cursor,vec3& hit) const;
    vec2 project(vec3 world) const;
    void destination(vec3 goal,float time) const;
    // F12 always writes the uncropped camera, including from the journal.
    void captureScene(const std::string& path);
    void profile(bool active);
    // Debug readback at the internal render resolution. Never run in the live loop.
    void checkSkinning() const;
    std::vector<unsigned char> surfaceTags() const;
    static void capture(const std::string& path,int w,int h);
    size_t triangles() const;
};
}

