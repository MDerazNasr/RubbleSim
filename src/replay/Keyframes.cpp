#include "rubblesim/replay/Keyframes.h"

#include <stdexcept>

namespace rubblesim {

KeyframeStore::KeyframeStore(std::uint64_t interval) : every(interval) {
  if (interval == 0) {
    throw std::invalid_argument("keyframes need an interval of 1 or more");
  }
}

bool KeyframeStore::capture(const World &world) {
  const std::uint64_t tick = world.tick();
  if (tick % every != 0 || frames.contains(tick)) {
    return false;
  }
  // emplace copies the world: its objects, contacts and its engine (cloned).
  frames.emplace(tick, world);
  return true;
}

const World *KeyframeStore::latestAtOrBefore(std::uint64_t tick) const {
  // upper_bound: the first keyframe after `tick`; the one before it is the
  // latest at or before `tick`.
  auto it = frames.upper_bound(tick);
  if (it == frames.begin()) {
    return nullptr;
  }
  --it;
  return &it->second;
}

} // namespace rubblesim
