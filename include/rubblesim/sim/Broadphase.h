#pragma once

#include "rubblesim/sim/Object.h"

#include <compare>
#include <cstdint>
#include <span>
#include <vector>

namespace rubblesim {

// Two objects whose bounding boxes overlap, so they might be in contact. Always
// stored with the lower id first, so each pair has exactly one spelling.
struct ObjectPair {
  std::uint32_t first = 0;
  std::uint32_t second = 0;

  // Compares by first, then second: sorting gives a fixed order the solver can
  // rely on (docs/PLAN.md, determinism rules).
  auto operator<=>(const ObjectPair &) const = default;
};

// True if contact between the two could change anything: at least one of them
// is pushed around by contacts. Two static or kinematic objects (walls, the
// pusher) never respond to each other, so they are never paired.
bool canInteract(const Object &a, const Object &b);

// The broadphase: every pair whose bounds overlap (touching counts) and that
// can interact, sorted. Checks all n(n-1)/2 pairs, so it is slow for big
// scenes. Kept as the simple, obviously correct reference that faster
// broadphases (the spatial hash, P3.11) are tested against.
std::vector<ObjectPair> bruteForcePairs(std::span<const Object> objects);

} // namespace rubblesim
