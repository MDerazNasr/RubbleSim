#include "rubblesim/sim/Transform.h"

#include <doctest/doctest.h>

// A default Transform must leave an object where its mesh was modelled: at the
// origin, unrotated, at its original size.
TEST_CASE("Transform defaults to identity") {
  const rubblesim::Transform transform;

  CHECK(transform.position == glm::vec3(0.0F, 0.0F, 0.0F));
  CHECK(transform.rotationRadians == glm::vec3(0.0F, 0.0F, 0.0F));
  CHECK(transform.scale == glm::vec3(1.0F, 1.0F, 1.0F));
}
