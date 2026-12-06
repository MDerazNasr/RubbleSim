#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/SpatialHash.h"

#include <cstddef>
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
  // The contacts found in the step that ended at this tick (empty before the
  // first step): where things touch, which way and how hard. Also a view into
  // the world, with the same lifetime as `objects`.
  std::span<const Contact> contacts;
  // The broadphase grid's occupied cells in the last step, and the cells'
  // size in metres (P5.5). Only the box engine has one: on MuJoCo, no cells
  // and a size of 0. Also a view into the world's engine.
  std::span<const SpatialHash::Cell> gridCells;
  float gridCellSize = 0.0F;
  // How many pair checks the grid handed on in the last step (P5.10): the
  // broadphase's candidates. A pair sharing several cells is checked in each,
  // so counted in each. 0 on MuJoCo.
  std::size_t candidatePairs = 0;
};

} // namespace rubblesim
