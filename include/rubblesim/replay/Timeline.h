#pragma once

#include "rubblesim/replay/Keyframes.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/World.h"

#include <cstdint>

namespace rubblesim {

// What a jump along the timeline did (P6.7).
struct SeekResult {
  std::uint64_t startTick = 0;      // where simulating started from
  bool fromKeyframe = false;        // a keyframe, or the world as it was
  std::uint64_t ticksSimulated = 0; // steps taken to reach the target
};

// Moves a replayed `world` to `tick` (P6.7): forwards or backwards, landing
// on exactly the state a straight play from tick 0 would reach.
//
// It starts from whichever is closer below the target: the latest keyframe
// at or before `tick`, or the world itself if it is already at or before
// `tick` and later than that keyframe (going forwards a little shouldn't
// mean jumping back to a keyframe). Then it steps with `commands` up to
// `tick`, keeping keyframes it passes, so later jumps there are quick.
//
// The caller decides how far the timeline goes (the recording's length);
// `keyframes` must already hold tick 0, so there is always somewhere to
// start.
SeekResult seekTo(World &world, std::uint64_t tick, KeyframeStore &keyframes,
                  InputSource &commands);

} // namespace rubblesim
