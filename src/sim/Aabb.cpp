#include "rubblesim/sim/Aabb.h"

#include <glm/common.hpp>
#include <glm/mat3x3.hpp>

#include <cmath>

namespace rubblesim {

Aabb aabbFromTransform(const Transform &transform) {
  // The model matrix's 3x3 part holds rotation and scale. Its column `axis` is
  // where the unit cube's own axis ends up in the world (already stretched by
  // the scale). A corner of the cube is centre + sum of ±0.5 × each column.
  //
  // To reach as far as possible along world x, every column must point the
  // positive way, so the furthest reach is the sum of 0.5 × |column.x|. The
  // same holds for y and z. No need to visit the 8 corners one by one.
  const glm::mat3 axes(modelMatrix(transform));
  glm::vec3 reach{0.0F, 0.0F, 0.0F};
  for (int axis = 0; axis < 3; ++axis) {
    reach += glm::abs(axes[axis]) * 0.5F;
  }
  return {transform.position - reach, transform.position + reach};
}

Aabb aabbOfShape(Shape shape, const Transform &transform) {
  if (shape == Shape::Box) {
    return aabbFromTransform(transform);
  }
  const float radius = 0.5F * transform.scale.x;
  glm::vec3 reach(radius);
  if (shape != Shape::Sphere) {
    // The shape's own axis in the world, unit length.
    const glm::vec3 axis = transform.rotation * glm::vec3(0.0F, 1.0F, 0.0F);
    const float halfLength = 0.5F * transform.scale.y;
    for (int i = 0; i < 3; ++i) {
      const float along = std::abs(axis[i]);
      if (shape == Shape::Cylinder) {
        // The end discs: a disc of radius r facing along `axis` reaches
        // r * sqrt(1 - axis_i^2) along world axis i. 1 - axis_i^2 is the
        // other two components squared; adding those avoids subtracting two
        // nearly equal numbers, which loses precision when axis_i is near 1.
        const float a = axis[(i + 1) % 3];
        const float b = axis[(i + 2) % 3];
        const float spread = std::sqrt(a * a + b * b);
        reach[i] = halfLength * along + radius * spread;
      } else { // capsule: the straight part, then a ball on each end
        reach[i] = (halfLength - radius) * along + radius;
      }
    }
  }
  return {transform.position - reach, transform.position + reach};
}

bool overlaps(const Aabb &a, const Aabb &b) {
  // Separating axis test for boxes: they are apart if, on any one axis, one
  // box ends before the other begins. Equal edges (touching) are not apart.
  for (int axis = 0; axis < 3; ++axis) {
    if (a.max[axis] < b.min[axis] || b.max[axis] < a.min[axis]) {
      return false;
    }
  }
  return true;
}

Aabb merge(const Aabb &a, const Aabb &b) {
  return {glm::min(a.min, b.min), glm::max(a.max, b.max)};
}

} // namespace rubblesim
