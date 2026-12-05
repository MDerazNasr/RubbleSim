#include "rubblesim/rendering/DrawParts.h"

namespace rubblesim {

std::vector<DrawPart> drawParts(Shape shape, const Transform &transform) {
  if (shape != Shape::Capsule) {
    return {{shape, transform}};
  }
  // Full sizes: the diameter across x and z, the length along y with both
  // round ends included.
  const float diameter = transform.scale.x;
  const float straight = transform.scale.y - diameter;

  // The ends sit half the straight part from the centre, along the capsule's
  // own y axis, wherever it is turned.
  const glm::vec3 axis = transform.rotation * glm::vec3(0.0F, 1.0F, 0.0F);
  Transform end = transform;
  end.scale = glm::vec3(diameter);
  std::vector<DrawPart> parts;
  if (straight > 0.0F) {
    Transform middle = transform;
    middle.scale.y = straight;
    parts.push_back({Shape::Cylinder, middle});
  }
  for (const float side : {1.0F, -1.0F}) {
    end.position = transform.position + axis * (side * 0.5F * straight);
    parts.push_back({Shape::Sphere, end});
    if (straight <= 0.0F) {
      break; // both ends in the same place: one ball
    }
  }
  return parts;
}

} // namespace rubblesim
