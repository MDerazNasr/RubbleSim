#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// Where the viewer is and how much they see. Distances are in metres, in world
// space. Plain data: the functions below turn it into matrices.
struct Camera {
  glm::vec3 position{6.0F, 5.0F, 8.0F};
  glm::vec3 target{0.0F, 0.0F, 0.0F}; // the point in the centre of the picture
  glm::vec3 up{0.0F, 1.0F, 0.0F};     // which way is up in the world
  float verticalFovRadians = 1.0471976F; // 60 degrees, top to bottom
  float nearPlane = 0.1F;                // nothing closer is drawn
  float farPlane = 100.0F;               // nothing further away is drawn
};

// World space to view space: the camera at the origin, looking down -Z.
// position and target must differ, and the view direction must not be parallel
// to up (looking straight down with up = +Y has no defined "right").
glm::mat4 viewMatrix(const Camera &camera);

// View space to clip space, with perspective. Takes the framebuffer size in
// pixels, not the window size, which is in screen units and can differ on
// high-density displays. An empty framebuffer (minimized window) is treated as
// square so the result never contains infinities.
glm::mat4 projectionMatrix(const Camera &camera, int framebufferWidth,
                           int framebufferHeight);

} // namespace rubblesim
