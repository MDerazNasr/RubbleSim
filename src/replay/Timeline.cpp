#include "rubblesim/replay/Timeline.h"

#include <algorithm>
#include <stdexcept>

namespace rubblesim {

SeekResult seekTo(World &world, std::uint64_t tick, KeyframeStore &keyframes,
                  InputSource &commands) {
  const World *keyframe = keyframes.latestAtOrBefore(tick);
  if (keyframe == nullptr) {
    throw std::logic_error("seekTo: no keyframe at or before the target "
                           "(capture tick 0 first)");
  }

  SeekResult result;
  // Already at or before the target, and past the keyframe: carry on from
  // here. Otherwise (behind the keyframe, or past the target) restore it.
  const bool carryOn = world.tick() <= tick && world.tick() >= keyframe->tick();
  if (!carryOn) {
    world = *keyframe; // a copy: the keyframe stays for the next jump
  }
  result.fromKeyframe = !carryOn;
  result.startTick = world.tick();

  while (world.tick() < tick) {
    world.step(commands.commandFor(world.tick()));
    keyframes.capture(world);
    ++result.ticksSimulated;
  }
  return result;
}

std::uint64_t scrubTarget(std::uint64_t tick, std::uint64_t length,
                          std::uint64_t ticksPerSecond, ScrubAction action) {
  const auto back = [tick](std::uint64_t by) {
    return tick > by ? tick - by : 0; // never wraps round below 0
  };
  const auto forward = [tick, length](std::uint64_t by) {
    return std::min(tick + by, length);
  };
  switch (action) {
  case ScrubAction::Start:
    return 0;
  case ScrubAction::BackSecond:
    return back(ticksPerSecond);
  case ScrubAction::BackTick:
    return back(1);
  case ScrubAction::ForwardTick:
    return forward(1);
  case ScrubAction::ForwardSecond:
    return forward(ticksPerSecond);
  case ScrubAction::End:
    return length;
  }
  return tick;
}

} // namespace rubblesim
