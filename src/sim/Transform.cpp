#include "rubblesim/sim/Transform.h"

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace rubblesim {

glm::quat rotationFromEulerRadians(const glm::vec3 &radians) {
  const glm::vec3 xAxis{1.0F, 0.0F, 0.0F};
  const glm::vec3 yAxis{0.0F, 1.0F, 0.0F};
  const glm::vec3 zAxis{0.0F, 0.0F, 1.0F};
  // Like matrices, quaternion products act right to left: the X turn happens
  // first, then Y, then Z. angleAxis(a, axis) is (cos a/2, axis sin a/2).
  return glm::angleAxis(radians.z, zAxis) * glm::angleAxis(radians.y, yAxis) *
         glm::angleAxis(radians.x, xAxis);
}

glm::mat4 modelMatrix(const Transform &transform) {
  // Each GLM call multiplies on the right, so the last call acts on the point
  // first. Read from the bottom up: scale, rotate, translate.
  glm::mat4 matrix{1.0F}; // identity
  matrix = glm::translate(matrix, transform.position);
  matrix = matrix * glm::mat4_cast(transform.rotation);
  matrix = glm::scale(matrix, transform.scale);
  return matrix;
}

glm::mat3 normalMatrix(const glm::mat4 &model) {
  return glm::transpose(glm::inverse(glm::mat3(model)));
}

} // namespace rubblesim
