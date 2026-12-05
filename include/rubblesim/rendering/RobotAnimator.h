#pragma once

#include "rubblesim/rendering/RobotModel.h"
#include "rubblesim/sim/FrameSnapshot.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// Turns how the robot is moving into how it stands (P7.8): legs walking in
// step with its speed, leaning into a push, leaning back when reversing.
// Drawing only, kept by the app (like the trails); the simulation never
// reads it.
//
// Each value eases towards its target rather than jumping, the same way
// whatever the frame rate: value += (target - value) * (1 - e^(-rate dt)).
class RobotAnimator {
public:
  // A step is this long; the legs make one step per half turn of the phase.
  static constexpr float kStepMetres = 0.35F;
  static constexpr float kPushLean = 0.25F;       // radians forwards
  static constexpr float kReverseLean = -0.15F;   // radians back
  static constexpr float kFullStrideSpeed = 1.0F; // metres per second

  // One frame (or tick) of `seconds`: the pusher's velocity, its turn (the
  // blade faces its local -z), and whether the blade is pushing something.
  void update(const glm::vec3 &velocity, const glm::quat &rotation,
              bool pushing, float seconds);

  const RobotPose &pose() const { return current; }
  void reset() { current = {}; }

private:
  RobotPose current;
};

// Whether the pusher's blade touches anything that can move this frame:
// a contact between it and a non-static object.
bool isPushing(const FrameSnapshot &frame);

} // namespace rubblesim
