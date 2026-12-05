#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

#include <string>

namespace rubblesim {

// One object to draw this frame. It names a shape instead of pointing to a
// Mesh, so code with no OpenGL can build a list of these.
struct DrawItem {
  Shape shape = Shape::Box;
  Transform transform;
  glm::vec3 color{0.7F, 0.7F, 0.7F}; // a tint when textured
  // The picture on its surface (P7.2): empty for none, "checker" for the
  // built-in test pattern, else a PNG path relative to assets/.
  std::string texture;
};

} // namespace rubblesim
