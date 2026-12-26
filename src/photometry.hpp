#pragma once
#include <glad/gl.h>
#include "world.hpp"

namespace zh {
Mesh leafSpray();
// Tile data and sky captures live on two array samplers, leaving the other
// 14 guaranteed texture units available to shadows, decals and reflections.
class Photometry {
    GLuint materials=0,skies=0;
public:
    Photometry();
    ~Photometry();
    Photometry(const Photometry&)=delete;
    Photometry& operator=(const Photometry&)=delete;
    void bind() const;
};
}
