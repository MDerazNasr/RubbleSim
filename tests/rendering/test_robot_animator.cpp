#include "rubblesim/rendering/RobotAnimator.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

using rubblesim::RobotAnimator;

namespace {

const glm::quat kFacingNorth{1.0F, 0.0F, 0.0F, 0.0F}; // pushes towards -z

// Runs the animator for `seconds` in steps of `dt`.
void run(RobotAnimator &animator, const glm::vec3 &velocity, bool pushing,
         float seconds, float dt = 1.0F / 120.0F) {
  const int steps = static_cast<int>(seconds / dt + 0.5F);
  for (int i = 0; i < steps; ++i) {
    animator.update(velocity, kFacingNorth, pushing, dt);
  }
}

} // namespace

TEST_CASE("Standing still: no stride, upright, legs where they were") {
  RobotAnimator animator;
  run(animator, {0, 0, 0}, false, 1.0F);
  CHECK(animator.pose().stride == 0.0F);
  CHECK(animator.pose().lean == 0.0F);
  CHECK(animator.pose().walkPhase == 0.0F);
}

TEST_CASE("Walking: the legs step in time with the speed") {
  RobotAnimator animator;
  // 0.7 m forwards in 1 s: two 0.35 m steps, a whole turn of the phase.
  run(animator, {0.0F, 0.0F, -0.7F}, false, 1.0F);
  const float phase = animator.pose().walkPhase;
  const float turn = 2.0F * glm::pi<float>();
  const float fromWhole = std::min(phase, turn - phase); // wrapped to [0, 2pi)
  CHECK(fromWhole < 0.02F);
  // Stride eases towards 0.7 (of a full stride at 1 m/s): there by now.
  CHECK(animator.pose().stride == doctest::Approx(0.7F).epsilon(0.01));
  CHECK(animator.pose().lean == doctest::Approx(0.0F)); // not pushing
  // Faster than 1 m/s: a full stride, no more.
  run(animator, {0.0F, 0.0F, -2.0F}, false, 1.0F);
  CHECK(animator.pose().stride == doctest::Approx(1.0F).epsilon(0.01));
  // Sideways counts too: the legs walk whichever way it moves.
  RobotAnimator sideways;
  run(sideways, {0.5F, 0.0F, 0.0F}, false, 1.0F);
  CHECK(sideways.pose().stride == doctest::Approx(0.5F).epsilon(0.01));
}

TEST_CASE("Pushing leans forwards; reversing leans back; easing between") {
  RobotAnimator animator;
  run(animator, {0.0F, 0.0F, -0.5F}, true, 0.1F);
  const float early = animator.pose().lean;
  CHECK(early > 0.0F);
  CHECK(early < RobotAnimator::kPushLean); // still easing in
  run(animator, {0.0F, 0.0F, -0.5F}, true, 1.0F);
  CHECK(animator.pose().lean ==
        doctest::Approx(RobotAnimator::kPushLean).epsilon(0.01));
  // Stuck against something it can't move: still leaning in, even standing.
  run(animator, {0.0F, 0.0F, 0.0F}, true, 1.0F);
  CHECK(animator.pose().lean ==
        doctest::Approx(RobotAnimator::kPushLean).epsilon(0.01));
  // Reversing (moving +z, away from the blade's front): leaning back.
  run(animator, {0.0F, 0.0F, 0.5F}, false, 1.0F);
  CHECK(animator.pose().lean ==
        doctest::Approx(RobotAnimator::kReverseLean).epsilon(0.01));
  // Turned round, the same velocity is forwards: no lean back.
  RobotAnimator turned;
  const glm::quat facingSouth =
      glm::angleAxis(glm::pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F));
  for (int i = 0; i < 120; ++i) {
    turned.update({0.0F, 0.0F, 0.5F}, facingSouth, false, 1.0F / 120.0F);
  }
  CHECK(turned.pose().lean == doctest::Approx(0.0F));
}

TEST_CASE("The pose is the same at any frame rate") {
  RobotAnimator fast;
  RobotAnimator slow;
  run(fast, {0.0F, 0.0F, -0.5F}, true, 0.5F, 1.0F / 240.0F);
  run(slow, {0.0F, 0.0F, -0.5F}, true, 0.5F, 1.0F / 30.0F);
  CHECK(fast.pose().lean == doctest::Approx(slow.pose().lean).epsilon(1e-4));
  CHECK(fast.pose().stride ==
        doctest::Approx(slow.pose().stride).epsilon(1e-4));
  CHECK(fast.pose().walkPhase ==
        doctest::Approx(slow.pose().walkPhase).epsilon(1e-3));
  fast.reset();
  CHECK(fast.pose().lean == 0.0F);
}

TEST_CASE("Pushing means the blade touches something that can move") {
  std::vector<rubblesim::Object> objects(3);
  objects[1].isStatic = true; // a wall
  rubblesim::FrameSnapshot frame;
  frame.objects = objects;
  frame.pusherId = 0;
  CHECK_FALSE(rubblesim::isPushing(frame)); // no contacts

  std::vector<rubblesim::Contact> wall(1);
  wall[0].first = 0;
  wall[0].second = 1;
  frame.contacts = wall;
  CHECK_FALSE(rubblesim::isPushing(frame)); // a wall isn't pushed

  std::vector<rubblesim::Contact> crate(1);
  crate[0].first = 0;
  crate[0].second = 2;
  frame.contacts = crate;
  CHECK(rubblesim::isPushing(frame));

  std::vector<rubblesim::Contact> others(1);
  others[0].first = 1;
  others[0].second = 2; // not the blade's
  frame.contacts = others;
  CHECK_FALSE(rubblesim::isPushing(frame));
}

TEST_CASE("A stride swings the legs opposite ways") {
  rubblesim::Transform blade;
  blade.position = {0.0F, 0.25F, 0.0F};
  blade.scale = {1.4F, 0.5F, 0.15F};
  rubblesim::RobotPose pose;
  pose.walkPhase = glm::half_pi<float>(); // the middle of a step
  pose.stride = 1.0F;
  const auto parts = rubblesim::robotModel(blade, pose);
  // Parts 0 and 2 are the legs (left, right), 1 and 3 their feet.
  const float left = parts[1].transform.position.z;
  const float right = parts[3].transform.position.z;
  CHECK(std::abs(left - right) > 0.2F); // one foot forward, one back
  const auto still = rubblesim::robotModel(blade);
  CHECK(still[1].transform.position.z ==
        doctest::Approx(still[3].transform.position.z));
}
