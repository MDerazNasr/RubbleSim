#pragma once

#include <glm/vec2.hpp>

namespace rubblesim {

// The resolution the scene is drawn at for the pixel look (P7.9): `height`
// rows, and as many columns as keep the window's shape (rounded, at least
// 1). A height of 0, or at least the window's own, means full resolution.
glm::ivec2 pixelResolution(int windowWidth, int windowHeight, int height);

} // namespace rubblesim
