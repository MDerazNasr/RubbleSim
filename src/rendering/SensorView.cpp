#include "rubblesim/rendering/SensorView.h"

#include "rubblesim/rendering/Sensor.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace rubblesim {

namespace {

struct ModeInfo {
  SensorMode mode;
  std::string_view name;
  std::string_view title;
};

constexpr std::array<ModeInfo, 4> kModes{{
    {SensorMode::Camera, "camera", "Camera"},
    {SensorMode::Depth, "depth", "Depth"},
    {SensorMode::ObjectIds, "ids", "Object IDs"},
    {SensorMode::Contacts, "contacts", "Contacts"},
}};

} // namespace

std::string_view sensorModeName(SensorMode mode) {
  return kModes[static_cast<std::size_t>(mode)].name;
}

std::string_view sensorModeTitle(SensorMode mode) {
  return kModes[static_cast<std::size_t>(mode)].title;
}

std::optional<SensorMode> sensorModeNamed(std::string_view name) {
  for (const ModeInfo &info : kModes) {
    if (info.name == name) {
      return info.mode;
    }
  }
  return std::nullopt;
}

std::array<glm::vec3, 4> frustumCorners(const SensorSpec &sensor,
                                        float distance) {
  // The camera's own axes, as the view matrix builds them: forward to the
  // look-at point, right across, up completing the set.
  const glm::vec3 forward = glm::normalize(sensor.lookAt - sensor.position);
  glm::vec3 right = glm::cross(forward, glm::vec3(0.0F, 1.0F, 0.0F));
  right = glm::length(right) > 1e-6F ? glm::normalize(right)
                                     : glm::vec3(1.0F, 0.0F, 0.0F);
  const glm::vec3 up = glm::cross(right, forward);
  // Half the image's height at that distance is distance x tan(fov / 2);
  // its width follows from the image's shape.
  const float halfHeight = distance * std::tan(sensor.verticalFovDegrees *
                                               glm::pi<float>() / 360.0F);
  const float halfWidth = halfHeight * static_cast<float>(sensor.width) /
                          static_cast<float>(sensor.height);
  const glm::vec3 centre = sensor.position + forward * distance;
  const glm::vec3 across = right * halfWidth;
  const glm::vec3 down = -up * halfHeight;
  return {centre - across - down, centre + across - down,
          centre + across + down, centre - across + down};
}

void addSensorFrustum(DebugLines &lines, const SensorSpec &sensor) {
  const float distance = glm::length(sensor.lookAt - sensor.position);
  const std::array<glm::vec3, 4> corners = frustumCorners(sensor, distance);
  const DebugLayer top = DebugLayer::OnTop;
  for (std::size_t i = 0; i < 4; ++i) {
    lines.line(sensor.position, corners[i], kSensorColour, top);
    lines.line(corners[i], corners[(i + 1) % 4], kSensorColour, top);
  }
  // A triangle standing on the top edge, a fifth of its width wide.
  const glm::vec3 topLeft = corners[0];
  const glm::vec3 topRight = corners[1];
  const glm::vec3 middle = (topLeft + topRight) * 0.5F;
  const glm::vec3 halfBase = (topRight - topLeft) * 0.1F;
  const glm::vec3 lift = (corners[0] - corners[3]) * 0.12F;
  lines.line(middle - halfBase, middle + lift, kSensorColour, top);
  lines.line(middle + lift, middle + halfBase, kSensorColour, top);
  // The look-at point.
  const float arm = distance * 0.03F;
  lines.line(sensor.lookAt - glm::vec3(arm, 0.0F, 0.0F),
             sensor.lookAt + glm::vec3(arm, 0.0F, 0.0F), kSensorColour, top);
  lines.line(sensor.lookAt - glm::vec3(0.0F, 0.0F, arm),
             sensor.lookAt + glm::vec3(0.0F, 0.0F, arm), kSensorColour, top);
}

std::size_t markContacts(Image &picture, const SensorSpec &sensor,
                         std::span<const Contact> contacts) {
  // The sensor's projection, scaled to the picture (they're the same size
  // in the app; a smaller picture still gets the marks in the right place).
  const float sx =
      static_cast<float>(picture.width) / static_cast<float>(sensor.width);
  const float sy =
      static_cast<float>(picture.height) / static_cast<float>(sensor.height);
  std::size_t marked = 0;
  for (const Contact &contact : contacts) {
    const std::optional<glm::vec2> at = projectToPixel(sensor, contact.point);
    if (!at) {
      continue;
    }
    const int cx = static_cast<int>(at->x * sx);
    const int cy = static_cast<int>(at->y * sy);
    // Grows with the square root of the push, as the arrows do (P5.3).
    const int half = std::clamp(
        1 + static_cast<int>(std::lround(
                4.0 * std::sqrt(std::max(contact.normalImpulse, 0.0F)))),
        1, 10);
    for (int y = cy - half - 1; y <= cy + half + 1; ++y) {
      for (int x = cx - half - 1; x <= cx + half + 1; ++x) {
        if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) {
          continue;
        }
        const bool rim = std::abs(x - cx) > half || std::abs(y - cy) > half;
        picture.setPixel(x, y,
                         rim ? glm::u8vec4{20, 10, 10, 255}
                             : glm::u8vec4{255, 80, 30, 255});
      }
    }
    ++marked;
  }
  return marked;
}

} // namespace rubblesim
