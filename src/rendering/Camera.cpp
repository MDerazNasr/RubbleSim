#include "rubblesim/rendering/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

namespace rubblesim {

glm::mat4 viewMatrix(const Camera &camera) {
  return glm::lookAt(camera.position, camera.target, camera.up);
}

glm::mat4 projectionMatrix(const Camera &camera, int framebufferWidth,
                           int framebufferHeight) {
  float aspectRatio = 1.0F;
  if (framebufferWidth > 0 && framebufferHeight > 0) {
    // Convert before dividing: 1280 / 720 in whole numbers would be 1.
    aspectRatio = static_cast<float>(framebufferWidth) /
                  static_cast<float>(framebufferHeight);
  }

  return glm::perspective(camera.verticalFovRadians, aspectRatio,
                          camera.nearPlane, camera.farPlane);
}

} // namespace rubblesim
