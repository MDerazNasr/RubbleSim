#include "rubblesim/rendering/DebugLines.h"

namespace rubblesim {

void DebugLines::line(const glm::vec3 &from, const glm::vec3 &to,
                      const glm::vec3 &color, DebugLayer layer) {
  std::vector<DebugVertex> &target =
      layer == DebugLayer::Scene ? vertices : topVertices;
  target.push_back({from, color});
  target.push_back({to, color});
}

void addBox(DebugLines &lines, const Aabb &box, const glm::vec3 &color) {
  // Corner i takes min or max on each axis from bits 0 (x), 1 (y), 2 (z).
  const auto corner = [&box](int i) {
    return glm::vec3((i & 1) != 0 ? box.max.x : box.min.x,
                     (i & 2) != 0 ? box.max.y : box.min.y,
                     (i & 4) != 0 ? box.max.z : box.min.z);
  };
  // An edge joins two corners that differ in exactly one bit.
  for (int i = 0; i < 8; ++i) {
    for (const int bit : {1, 2, 4}) {
      if ((i & bit) == 0) {
        lines.line(corner(i), corner(i | bit), color);
      }
    }
  }
}

void addAxes(DebugLines &lines, const glm::vec3 &origin, float length) {
  lines.line(origin, origin + glm::vec3(length, 0.0F, 0.0F),
             {1.0F, 0.2F, 0.2F});
  lines.line(origin, origin + glm::vec3(0.0F, length, 0.0F),
             {0.2F, 1.0F, 0.2F});
  lines.line(origin, origin + glm::vec3(0.0F, 0.0F, length),
             {0.3F, 0.5F, 1.0F});
}

} // namespace rubblesim
