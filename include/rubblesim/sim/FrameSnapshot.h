#pragma once

#include "rubblesim/sim/Object.h"

#include <cstdint>
#include <optional>
#include <span>

namespace rubblesim {

// What the renderer (and later the HUD, recorder and exporters) may see of the
// world for one frame: a read-only view, taken after the frame's steps.
//
// It doesn't copy the objects: `objects` points into the world's own list, so
// it is only valid until the world next changes (the next step, restore or
// added object). Take a fresh snapshot every frame.
struct FrameSnapshot {
  std::uint64_t tick = 0;
  double timeSeconds = 0.0; // tick x timestep: simulated, not wall-clock, time
  std::span<const Object> objects; // const: nothing can change them through it
  std::optional<std::uint32_t> pusherId;
};

} // namespace rubblesim
