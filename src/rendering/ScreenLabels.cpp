#include "rubblesim/rendering/ScreenLabels.h"

#include "rubblesim/rendering/DebugOverlays.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>

namespace rubblesim {

std::optional<glm::vec2> projectToScreen(const glm::vec3 &point,
                                         const glm::mat4 &viewProjection,
                                         float width, float height) {
  const glm::vec4 clip = viewProjection * glm::vec4(point, 1.0F);
  // w is the distance in front of the camera: at or behind it, the divide
  // below would flip or explode the point, so there is no answer.
  if (clip.w <= 0.0F) {
    return std::nullopt;
  }
  // The perspective divide: clip space to normalised device coordinates,
  // -1 to 1 across the picture.
  const glm::vec3 ndc = glm::vec3(clip) / clip.w;
  if (std::abs(ndc.x) > 1.0F || std::abs(ndc.y) > 1.0F || ndc.z > 1.0F) {
    return std::nullopt; // off the sides, or past the far plane
  }
  // NDC y points up; screen pixels count down from the top.
  return glm::vec2((ndc.x + 1.0F) * 0.5F * width,
                   (1.0F - ndc.y) * 0.5F * height);
}

std::vector<ScreenLabel> objectLabels(std::span<const Object> objects,
                                      const glm::mat4 &viewProjection,
                                      const glm::vec3 &cameraPosition,
                                      float width, float height) {
  std::vector<ScreenLabel> labels;
  labels.reserve(objects.size());
  for (const Object &object : objects) {
    const glm::vec3 centre = object.transform.position;
    const glm::vec3 top(centre.x, object.bounds.max.y, centre.z);
    const std::optional<glm::vec2> pixel =
        projectToScreen(top, viewProjection, width, height);
    if (!pixel) {
      continue;
    }
    labels.push_back({*pixel, std::to_string(object.id), stateColor(object),
                      glm::distance(cameraPosition, top)});
  }
  // stable_sort: labels at the same distance keep id order.
  std::stable_sort(labels.begin(), labels.end(),
                   [](const ScreenLabel &a, const ScreenLabel &b) {
                     return a.distance > b.distance;
                   });
  return labels;
}

} // namespace rubblesim
