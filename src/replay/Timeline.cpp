#include "rubblesim/replay/Timeline.h"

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

} // namespace rubblesim
