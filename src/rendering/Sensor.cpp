#include "rubblesim/rendering/Sensor.h"

#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

#include <cmath>

namespace rubblesim {

Camera sensorCamera(const SensorSpec &sensor) {
  Camera camera;
  camera.position = sensor.position;
  camera.target = sensor.lookAt;
  camera.verticalFovRadians =
      sensor.verticalFovDegrees * glm::pi<float>() / 180.0F;
  camera.nearPlane = sensor.nearMetres;
  camera.farPlane = sensor.farMetres;
  return camera;
}

std::optional<glm::vec2> projectToPixel(const SensorSpec &sensor,
                                        const glm::vec3 &point) {
  const Camera camera = sensorCamera(sensor);
  const glm::vec4 clip = projectionMatrix(camera, sensor.width, sensor.height) *
                         viewMatrix(camera) * glm::vec4(point, 1.0F);
  if (clip.w <= 0.0F) {
    return std::nullopt; // behind the camera
  }
  // Perspective divide: normalised device coordinates, -1 to 1 on screen.
  const glm::vec3 ndc = glm::vec3(clip) / clip.w;
  if (std::abs(ndc.x) > 1.0F || std::abs(ndc.y) > 1.0F ||
      std::abs(ndc.z) > 1.0F) {
    return std::nullopt; // outside the picture, or nearer than near/past far
  }
  // NDC y points up; image rows count down from the top.
  return glm::vec2((ndc.x + 1.0F) * 0.5F * static_cast<float>(sensor.width),
                   (1.0F - ndc.y) * 0.5F * static_cast<float>(sensor.height));
}

} // namespace rubblesim
