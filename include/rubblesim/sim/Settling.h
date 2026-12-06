#pragma once

#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// Times a chain reaction (P7.12): when something first starts moving, when
// the last thing stops, and how many objects ended up somewhere else.
//
// "Moving" is measured from velocities, not from the engines' sleep flags,
// so it means the same on both engines: a free object (not static, not the
// pusher) moving faster than `speedLimit` or turning faster than
// `turnLimit`. The scene has settled once nothing has moved for
// `holdSeconds`, so a crate that pauses on an edge and then falls doesn't
// end the count early.
class SettleTimer {
public:
  static constexpr float kSpeedLimit = 0.05F; // metres per second
  static constexpr float kTurnLimit = 0.5F;   // radians per second
  static constexpr double kHoldSeconds = 0.5;
  static constexpr float kMovedDistance = 0.05F; // metres: "moved"

  // After each step, with the world's time. The first call remembers where
  // everything starts.
  void record(std::span<const Object> objects, double timeSeconds);
  // Forgets everything: the next record is a new start.
  void reset() { *this = SettleTimer(); }

  // When something first moved, and last moved; empty until something has.
  std::optional<double> startSeconds() const { return firstMotion; }
  std::optional<double> lastMotionSeconds() const { return lastMotion; }
  // Whether it has settled: something moved, and nothing has for the hold.
  bool settled() const;
  // From the first motion to the last: the settling time.
  double settlingSeconds() const;
  // Free objects now more than kMovedDistance from where they started, and
  // how many free objects there are.
  std::size_t movedCount() const { return moved; }
  std::size_t freeCount() const { return start.size(); }

  // One line for the headless report and the panel, e.g. "settling   moved
  // at 1.62 s, settled 5.31 s later (at 6.93 s); 18 of 18 objects moved".
  std::string describe() const;

private:
  // Where each free object started, by id.
  struct Start {
    std::uint32_t id;
    glm::vec3 position;
  };
  std::vector<Start> start;
  bool started = false;
  double now = 0.0;
  std::optional<double> firstMotion;
  std::optional<double> lastMotion;
  std::size_t moved = 0;
};

// Whether a free object counts as moving (SettleTimer's rule).
bool isMoving(const Object &object);

} // namespace rubblesim
