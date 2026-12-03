#include "rubblesim/sim/Transform.h"

#include <glm/gtc/matrix_transform.hpp>

namespace rubblesim {

glm::mat4 modelMatrix(const Transform &transform) {
  const glm::vec3 xAxis{1.0F, 0.0F, 0.0F};
  const glm::vec3 yAxis{0.0F, 1.0F, 0.0F};
  const glm::vec3 zAxis{0.0F, 0.0F, 1.0F};

  // Each GLM call multiplies on the right, so the last call acts on the point
  // first. Read from the bottom up: scale, rotate X, Y, Z, translate.
  glm::mat4 matrix{1.0F}; // identity
  matrix = glm::translate(matrix, transform.position);
  matrix = glm::rotate(matrix, transform.rotationRadians.z, zAxis);
  matrix = glm::rotate(matrix, transform.rotationRadians.y, yAxis);
  matrix = glm::rotate(matrix, transform.rotationRadians.x, xAxis);
  matrix = glm::scale(matrix, transform.scale);
  return matrix;
}

glm::mat3 normalMatrix(const glm::mat4 &model) {
  return glm::transpose(glm::inverse(glm::mat3(model)));
}

} // namespace rubblesim
