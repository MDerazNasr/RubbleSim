#include "rubblesim/rendering/DebugOverlays.h"

namespace rubblesim {

glm::vec3 stateColor(const Object &object) {
  if (object.isStatic) {
    return debugColor::kStatic;
  }
  if (object.isKinematic) {
    return debugColor::kPusher;
  }
  return object.isSleeping ? debugColor::kAsleep : debugColor::kAwake;
}

void addBounds(DebugLines &lines, std::span<const Object> objects) {
  for (const Object &object : objects) {
    addBox(lines, object.bounds, stateColor(object));
  }
}

} // namespace rubblesim
