#pragma once

#include "rubblesim/sim/World.h"

#include <cstddef>
#include <cstdint>
#include <map>

namespace rubblesim {

// Snapshots of a whole world taken every `interval` ticks during a replay,
// kept in memory (P6.6), so playback can jump to any tick without starting
// from tick 0: restore the nearest keyframe at or before it and simulate
// forwards from there (P6.7). At most interval - 1 ticks to re-simulate.
//
// A keyframe is a copy of the World, not just its WorldState: the physics
// engine keeps state of its own that shapes the next step (MuJoCo's mjData
// carries warm-start accelerations and its solver's state), and a World copy
// clones the engine with it. Restoring only the WorldState into a MuJoCo
// world gives a close but not bit-identical continuation.
class KeyframeStore {
public:
  // 120 ticks: one keyframe a second at 120 ticks a second.
  static constexpr std::uint64_t kDefaultInterval = 120;

  // Throws std::invalid_argument for an interval of 0.
  explicit KeyframeStore(std::uint64_t interval = kDefaultInterval);

  // Keeps a copy of `world` if its tick is a multiple of the interval (tick
  // 0 included) and that tick isn't kept yet. Returns whether it kept one.
  bool capture(const World &world);

  // The keyframe with the highest tick at or before `tick`, or nullptr if
  // there is none.
  const World *latestAtOrBefore(std::uint64_t tick) const;

  void clear() { frames.clear(); }
  std::size_t count() const { return frames.size(); }
  std::uint64_t interval() const { return every; }

private:
  std::uint64_t every;
  // Ordered by tick: finding the one at or before a tick is a search, and
  // keyframes can be captured in any order (after a jump backwards).
  std::map<std::uint64_t, World> frames;
};

} // namespace rubblesim
