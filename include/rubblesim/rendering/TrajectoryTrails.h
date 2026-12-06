#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/sim/FrameSnapshot.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <deque>
#include <vector>

namespace rubblesim {

// Where moving objects have been recently (P5.8): a short history of each
// object's centre, drawn as a line that fades with age.
//
// History is not part of the world: the world only knows the present. So the
// app keeps a TrajectoryTrails beside it and feeds it every frame (or every
// step). Samples are taken by simulation tick, not by frame, so trails look
// the same at any frame rate. No OpenGL: unit tested.
class TrajectoryTrails {
public:
  static constexpr std::uint64_t kSampleTicks = 4;   // a sample every 1/30 s
  static constexpr std::uint64_t kWindowTicks = 240; // kept for 2 s

  struct Sample {
    std::uint64_t tick = 0;
    glm::vec3 position{0.0F, 0.0F, 0.0F};
  };

  // Takes a sample of every awake, movable object (and the pusher) if at
  // least kSampleTicks have passed since the last one, and forgets samples
  // older than kWindowTicks. A frame from an earlier tick than the last
  // (the scene was reset) starts every trail again.
  void record(const FrameSnapshot &frame);

  // Forgets everything.
  void clear();

  // One object's samples, oldest first; empty if it has none.
  const std::deque<Sample> &trailOf(std::uint32_t id) const;

  std::uint64_t latestTick() const { return lastTick; }

private:
  std::vector<std::deque<Sample>> trails; // by object id
  std::uint64_t lastTick = 0;
  std::uint64_t lastSample = 0;
  bool sampled = false; // false until the first sample
};

// Each trail as joined line segments, in the scene layer (trails behind an
// object are hidden by it, like its bounds). Colour fades from bright for the
// newest segment to dim for the oldest, so you can tell which way it went.
void addTrails(DebugLines &lines, const TrajectoryTrails &trails,
               std::size_t objectCount);

} // namespace rubblesim
