#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rubblesim {

// The contact graph (P5.6): objects are the nodes, contacts the edges. A
// "touching group" (an island, in physics-engine terms) is a set of loose
// objects joined by chains of contacts: push one and the push can travel to
// all of them, and they can only come to rest together.
//
// Static scenery and the pusher don't join groups: two crates both resting on
// the floor, or both touching the blade, aren't pushing on each other. (They
// can't be moved by the crates, so nothing travels through them.)
struct ContactGroups {
  // For each object, by id: its group's number (0, 1, ...), or kNoGroup for
  // scenery, the pusher, and loose objects touching no other loose object.
  std::vector<std::uint32_t> groupOf;
  std::size_t groupCount = 0;
  std::size_t largestGroup = 0; // objects in the biggest group; 0 if none

  static constexpr std::uint32_t kNoGroup = 0xFFFFFFFFU;
};

// Finds the touching groups with union-find. Groups are numbered in order of
// their lowest object id, so the result depends only on the input.
ContactGroups findContactGroups(std::span<const Object> objects,
                                std::span<const Contact> contacts);

} // namespace rubblesim
