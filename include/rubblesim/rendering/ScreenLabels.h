#pragma once

#include "rubblesim/sim/Object.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// Text labels pinned to points in the 3D scene (P5.7). The scene is drawn by
// OpenGL, but text is drawn by Dear ImGui in screen space, so each label's
// world point is projected to a pixel first. No OpenGL here: unit tested.

// Where a world point lands on a screen `width` x `height` pixels (origin top
// left, y down, as ImGui counts), or nothing if it is behind the camera or
// outside the picture. `viewProjection` is projection x view.
std::optional<glm::vec2> projectToScreen(const glm::vec3 &point,
                                         const glm::mat4 &viewProjection,
                                         float width, float height);

struct ScreenLabel {
  glm::vec2 position{0.0F, 0.0F}; // pixel the label's bottom centre sits on
  std::string text;
  glm::vec3 color{1.0F, 1.0F, 1.0F};
  float distance = 0.0F; // from the camera, metres: far labels drawn first
};

// One label per object with its id, in its state's colour (as the bounds),
// pinned just above the top of its bounds so it doesn't cover the object.
// Objects off screen get none. Sorted far to near, so nearer labels are drawn
// over further ones.
std::vector<ScreenLabel> objectLabels(std::span<const Object> objects,
                                      const glm::mat4 &viewProjection,
                                      const glm::vec3 &cameraPosition,
                                      float width, float height);

} // namespace rubblesim
