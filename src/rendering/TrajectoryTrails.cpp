#include "rubblesim/rendering/TrajectoryTrails.h"

#include "rubblesim/rendering/DebugOverlays.h"

#include <glm/common.hpp>

#include <algorithm>

namespace rubblesim {

void TrajectoryTrails::record(const FrameSnapshot &frame) {
  if (sampled && frame.tick < lastTick) {
    clear(); // time went backwards: a reset
  }
  lastTick = frame.tick;
  if (sampled && frame.tick < lastSample + kSampleTicks) {
    return;
  }
  sampled = true;
  lastSample = frame.tick;

  if (trails.size() < frame.objects.size()) {
    trails.resize(frame.objects.size());
  }
  for (const Object &object : frame.objects) {
    if (object.isStatic || object.isSleeping) {
      continue; // not moving: its trail just ages away
    }
    trails[object.id].push_back({frame.tick, object.transform.position});
  }
  // Forget what is too old. Samples are in tick order, so from the front.
  for (std::deque<Sample> &trail : trails) {
    while (!trail.empty() && trail.front().tick + kWindowTicks < frame.tick) {
      trail.pop_front();
    }
  }
}

void TrajectoryTrails::clear() {
  trails.clear();
  lastTick = 0;
  lastSample = 0;
  sampled = false;
}

const std::deque<TrajectoryTrails::Sample> &
TrajectoryTrails::trailOf(std::uint32_t id) const {
  static const std::deque<Sample> kNone;
  return id < trails.size() ? trails[id] : kNone;
}

void addTrails(DebugLines &lines, const TrajectoryTrails &trails,
               std::size_t objectCount) {
  const auto window = static_cast<float>(TrajectoryTrails::kWindowTicks);
  for (std::uint32_t id = 0; id < objectCount; ++id) {
    const auto &trail = trails.trailOf(id);
    for (std::size_t i = 1; i < trail.size(); ++i) {
      // 0 for a segment ending now, 1 for one ending a whole window ago.
      const float age =
          static_cast<float>(trails.latestTick() - trail[i].tick) / window;
      const glm::vec3 color =
          glm::mix(debugColor::kTrail, debugColor::kTrailOld,
                   std::clamp(age, 0.0F, 1.0F));
      lines.line(trail[i - 1].position, trail[i].position, color);
    }
  }
}

} // namespace rubblesim
