#include "rubblesim/rendering/OrbitCamera.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace rubblesim {

namespace {

constexpr float kRadiansPerUnit = 0.005F; // about 0.3 degrees
constexpr float kMaxPitch = 1.5533F;      // 89 degrees
constexpr float kDistanceFactorPerStep = 0.9F;
constexpr float kMinDistance = 0.5F;
constexpr float kMaxDistance = 50.0F;

} // namespace

void OrbitCamera::orbit(const glm::vec2 &mouseDelta) {
  // Dragging right turns the scene right, so the camera moves left.
  yawRadians -= mouseDelta.x * kRadiansPerUnit;
  pitchRadians = std::clamp(pitchRadians + mouseDelta.y * kRadiansPerUnit,
                            -kMaxPitch, kMaxPitch);
}

void OrbitCamera::pan(const glm::vec2 &mouseDelta, int windowHeight) {
  if (windowHeight <= 0) {
    return;
  }

  const Camera camera = toCamera();
  const glm::vec3 forward = glm::normalize(camera.target - camera.position);
  const glm::vec3 right = glm::normalize(glm::cross(forward, camera.up));
  const glm::vec3 up = glm::cross(right, forward);

  // Height in metres of the visible slice at the target, per screen unit.
  const float metresPerUnit = 2.0F * distance *
                              std::tan(camera.verticalFovRadians / 2.0F) /
                              static_cast<float>(windowHeight);
  target += (up * mouseDelta.y - right * mouseDelta.x) * metresPerUnit;
}

void OrbitCamera::zoom(float scrollSteps) {
  distance =
      std::clamp(distance * std::pow(kDistanceFactorPerStep, scrollSteps),
                 kMinDistance, kMaxDistance);
}

Camera OrbitCamera::toCamera() const {
  const glm::vec3 direction{std::cos(pitchRadians) * std::sin(yawRadians),
                            std::sin(pitchRadians),
                            std::cos(pitchRadians) * std::cos(yawRadians)};
  Camera camera;
  camera.position = target + direction * distance;
  camera.target = target;
  return camera;
}

} // namespace rubblesim
