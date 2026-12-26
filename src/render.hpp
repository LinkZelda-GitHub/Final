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
    void draw(const Camera& cam,const Clock& clock,const Options& settings,float time,int width,int height);
    void profile(bool active);
    // Debug readback at the internal render resolution. Never run in the live loop.
    void checkSkinning() const;
    std::vector<unsigned char> surfaceTags() const;
    static void capture(const std::string& path,int w,int h);
    size_t triangles() const;
};
}

