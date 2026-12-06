#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <vector>

namespace rubblesim {

// One mesh to draw for an object: which unit mesh, and where.
struct DrawPart {
  Shape mesh = Shape::Box; // Box, Cylinder or Sphere: the meshes that exist
  Transform transform;
};

// The pieces that draw a shape with the given transform (full sizes, as in
// Object). Boxes, cylinders and balls are their own mesh, scaled. A capsule
// can't be: scaling a unit capsule to make it longer would stretch its round
// ends into ovals. It is drawn as a cylinder for its straight part and a ball
// at each end, all turned with the capsule; a capsule with no straight part is
// just a ball. No OpenGL: unit tested.
std::vector<DrawPart> drawParts(Shape shape, const Transform &transform);

} // namespace rubblesim
