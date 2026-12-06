#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

namespace rubblesim {

// An axis-aligned bounding box (AABB): the smallest box with sides parallel to
// the world's x, y and z axes that encloses an object. Two numbers per axis,
// the lowest and highest point the object reaches. Comparing two AABBs costs a
// few comparisons, so the world uses them to find which objects might touch
// before doing any exact work. RubbleSim also collides every shape as its AABB
// (docs/PLAN.md, "Physics model").
//
// Valid when min <= max on every axis.
struct Aabb {
  glm::vec3 min{0.0F, 0.0F, 0.0F};
  glm::vec3 max{0.0F, 0.0F, 0.0F};
};

// The AABB of a box shape placed by `transform`. Every shape's model is the
// unit cube from -0.5 to 0.5 (cylinders fit inside it), so the transform's
// scale is the object's size. A rotated box gets the box that encloses all its
// corners, which is larger than the box itself.
Aabb aabbFromTransform(const Transform &transform);

// The tight AABB of the true shape, for engines that collide shapes as
// themselves (MuJoCo). A box is as aabbFromTransform. A turned ball's AABB
// stays the ball's (aabbFromTransform would enclose the turned unit cube, up
// to 1.7 times wider). A cylinder or capsule reaches, along each world axis,
// its half-length times how much its own axis points that way, plus its
// radius times how much its round cross-section spreads that way. Sizes are
// full sizes, as in Object (diameter across x and z, length along y).
Aabb aabbOfShape(Shape shape, const Transform &transform);

// True when the boxes share any point. Touching counts: a box resting exactly
// on the floor overlaps it, so the floor's support is never missed.
bool overlaps(const Aabb &a, const Aabb &b);

// The smallest AABB that encloses both boxes (their "union").
Aabb merge(const Aabb &a, const Aabb &b);

} // namespace rubblesim
