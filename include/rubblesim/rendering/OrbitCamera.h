#pragma once

#include "rubblesim/rendering/Camera.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// A camera that circles a target, described by angles and a distance (spherical
// coordinates). No window code: it receives mouse movement as numbers, so it
// can be unit tested.
struct OrbitCamera {
  glm::vec3 target{0.0F, 0.0F, 0.0F};
  float distance = 3.354F;      // metres from the target
  float yawRadians = 0.6435F;   // around the Y axis; 0 looks from +Z
  float pitchRadians = 0.4636F; // above (+) or below (-) the target

  // Mouse movement is in screen units, with +x right and +y down.

  // Turns around the target. Stops just short of straight up and down, where
  // the view matrix is undefined.
  void orbit(const glm::vec2 &mouseDelta);

  // Slides the view so the target plane follows the mouse exactly.
  void pan(const glm::vec2 &mouseDelta, int windowHeight);

  // Moves closer (positive) or further away (negative) by a percentage per
  // step.
  void zoom(float scrollSteps);

  // The position, target and field of view to draw with.
  Camera toCamera() const;
};

} // namespace rubblesim
