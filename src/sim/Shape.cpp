#include "rubblesim/sim/Shape.h"

#include <glm/gtc/constants.hpp>

namespace rubblesim {

float shapeVolume(Shape shape, const glm::vec3 &size) {
  const float pi = glm::pi<float>();
  const float radius = size.x / 2.0F; // round shapes: across x (and z)
  switch (shape) {
  case Shape::Box:
    return size.x * size.y * size.z;
  case Shape::Cylinder:
    return pi * radius * radius * size.y; // circle area times length
  case Shape::Sphere:
    return 4.0F / 3.0F * pi * radius * radius * radius;
  case Shape::Capsule: {
    // The straight middle part, plus the two half-balls: one whole ball.
    const float middle = size.y - 2.0F * radius;
    return pi * radius * radius * middle +
           4.0F / 3.0F * pi * radius * radius * radius;
  }
  }
  return 0.0F; // unreachable; -Wall warns if a Shape is missing above
}

} // namespace rubblesim
