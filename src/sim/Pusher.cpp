#include "rubblesim/sim/Pusher.h"

#include <glm/geometric.hpp>

#include <cmath>

namespace rubblesim {

namespace {
// Smaller moves count as standing still, so tiny noise doesn't spin the blade.
constexpr float kDeadZone = 1e-3F;
} // namespace

glm::vec3 pusherVelocity(const glm::vec2 &move, float maxSpeed) {
  glm::vec2 capped = move;
  const float length = glm::length(move);
  if (length > 1.0F) {
    capped /= length;
  }
  // The move is on the floor: its second part is z, and the blade never climbs.
  return {capped.x * maxSpeed, 0.0F, capped.y * maxSpeed};
}

float pusherHeading(const glm::vec2 &move, float currentHeading) {
  if (glm::length(move) < kDeadZone) {
    return currentHeading;
  }
  // Turning by angle a about y takes the front (0, 0, -1) to (-sin a, 0, -cos
  // a). Setting that equal to the move gives a = atan2(-x, -z).
  return std::atan2(-move.x, -move.y);
}

} // namespace rubblesim
