#pragma once

#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/World.h"
#include "rubblesim/sim/WorldState.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace rubblesim {

// Where two runs first stopped matching (P6.2).
struct Divergence {
  std::uint64_t tick = 0; // the tick both worlds had reached
  // The first object (lowest id) whose state differs, if it is an object
  // that differs; otherwise empty (the pusher, the contacts...).
  std::optional<std::uint32_t> objectId;
  // What differs, in words, with both values: for example
  // "object 7 velocity: (0.1, -2.3, 0) vs (0.1, -2.30000019, 0)".
  std::string detail;
};

// The first difference between two world states, in hashState's order (tick,
// command, objects by id, pusher, contacts), or nothing if they hash the same.
// Only the fields hashState covers are compared.
std::optional<Divergence> firstDifference(const WorldState &first,
                                          const WorldState &second);

// What running the same thing twice showed.
struct DeterminismReport {
  std::uint64_t ticksCompared = 0; // states compared: before the first step
                                   // and after each step, until a difference
  std::optional<Divergence> divergence; // empty: identical throughout
  std::uint64_t finalHash = 0;          // the first world's last hash
};

// Steps two worlds side by side with the same commands, one per tick,
// comparing their state hashes before the first step and after every step;
// stops at the first difference and says where it is. The worlds are taken
// by value: the caller's are untouched.
//
// Two worlds built separately from the same scenario and seed must never
// diverge. (Two runs in one process share the memory allocator and the
// program's addresses; the cross-process check in check_determinism.py
// covers what that can hide.)
DeterminismReport compareRuns(World first, World second,
                              std::span<const InputCommand> commands);

} // namespace rubblesim
