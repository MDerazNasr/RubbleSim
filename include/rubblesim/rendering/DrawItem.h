#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

#include <cstdint>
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
  // Above 0: the texture repeats across the surface every this many metres,
  // whatever the object's size (floors and walls, P7.6).
  float tileMetres = 0.0F;
  // A flat picture (P7.6): drawn as a 1 x 1 square facing its local +z,
  // scaled by the transform, instead of the shape.
  bool flat = false;
  // For the object-ID mask (P9.4): the simulated object this shows, plus 1;
  // 0 for things that aren't objects (pictures on walls).
  std::uint32_t maskId = 0;
};

} // namespace rubblesim
