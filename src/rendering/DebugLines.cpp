#include "rubblesim/rendering/DebugLines.h"

namespace rubblesim {

void DebugLines::line(const glm::vec3 &from, const glm::vec3 &to,
                      const glm::vec3 &color) {
  vertices.push_back({from, color});
  vertices.push_back({to, color});
}

void addAxes(DebugLines &lines, float length) {
  const glm::vec3 origin(0.0F);
  lines.line(origin, {length, 0.0F, 0.0F}, {1.0F, 0.2F, 0.2F});
  lines.line(origin, {0.0F, length, 0.0F}, {0.2F, 1.0F, 0.2F});
  lines.line(origin, {0.0F, 0.0F, length}, {0.3F, 0.5F, 1.0F});
}

} // namespace rubblesim
