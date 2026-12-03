#pragma once

#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

namespace rubblesim {

// The shapes the renderer has a mesh for.
enum class Shape { Box, Cylinder };

// One object to draw this frame. It names a shape instead of pointing to a
// Mesh, so code with no OpenGL can build a list of these.
struct DrawItem {
  Shape shape = Shape::Box;
  Transform transform;
  glm::vec3 color{0.7F, 0.7F, 0.7F};
};

} // namespace rubblesim
