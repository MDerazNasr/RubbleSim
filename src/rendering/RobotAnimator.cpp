#include "rubblesim/rendering/RobotAnimator.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace rubblesim {

namespace {

// Eases `value` towards `target`: after t seconds the gap is e^(-rate t) of
// what it was, however t is split into frames.
void ease(float &value, float target, float rate, float seconds) {
  value += (target - value) * (1.0F - std::exp(-rate * seconds));
}

} // namespace

void RobotAnimator::update(const glm::vec3 &velocity, const glm::quat &rotation,
                           bool pushing, float seconds) {
  const glm::vec3 flat{velocity.x, 0.0F, velocity.z};
  const float speed = glm::length(flat);
  // Forwards is the way the blade pushes: its local -z.
  const glm::vec3 forward = rotation * glm::vec3(0.0F, 0.0F, -1.0F);
  const float forwards = glm::dot(flat, forward);

  // Legs: the phase advances half a turn per step; the stride grows with
  // speed, up to a full stride at 1 m/s.
  current.walkPhase += glm::pi<float>() * speed / kStepMetres * seconds;
  current.walkPhase =
      std::fmod(current.walkPhase, 2.0F * glm::pi<float>()); // stay small
  ease(current.stride, std::min(speed / kFullStrideSpeed, 1.0F), 8.0F, seconds);

  // Body: into a push going forwards, back when reversing, else upright.
  float lean = 0.0F;
  if (pushing && forwards > -0.05F) {
    lean = kPushLean;
  } else if (forwards < -0.05F) {
    lean = kReverseLean;
  }
  ease(current.lean, lean, 6.0F, seconds);
}

bool isPushing(const FrameSnapshot &frame) {
  if (!frame.pusherId) {
    return false;
  }
  const std::uint32_t blade = *frame.pusherId;
  for (const Contact &contact : frame.contacts) {
    if (contact.first != blade && contact.second != blade) {
      continue;
    }
    const std::uint32_t other =
        contact.first == blade ? contact.second : contact.first;
    if (other < frame.objects.size() && !frame.objects[other].isStatic) {
      return true;
    }
  }
  return false;
}

} // namespace rubblesim
