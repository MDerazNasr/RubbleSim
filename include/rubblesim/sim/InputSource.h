#pragma once

#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <span>
#include <vector>

namespace rubblesim {

// Anything that can say what the controls ask for at a given tick: the keyboard
// (in the app), a script (below), and a replay file (Phase 6). The frame loop
// only sees this interface, so sources can be swapped without changing it.
class InputSource {
public:
  // Deleting a source through an InputSource pointer must run the right
  // destructor, so the destructor is virtual.
  virtual ~InputSource() = default;

  virtual InputCommand commandFor(std::uint64_t tick) = 0;
};

// One change in a script: from `tick` on, use `command`.
struct ScriptKey {
  std::uint64_t tick = 0;
  InputCommand command;
};

// A fixed list of timed commands, for tests and headless runs. Each command
// holds until the next key; before the first key the command is empty.
class ScriptedInput final : public InputSource {
public:
  explicit ScriptedInput(std::vector<ScriptKey> keys);

  InputCommand commandFor(std::uint64_t tick) override;

private:
  std::vector<ScriptKey> keys; // sorted by tick
};

// A scenario's drive (P7.11) as timed keys: each step starts at its time
// rounded to the nearest tick at `stepsPerSecond`.
std::vector<ScriptKey> driveKeys(std::span<const DriveStep> steps,
                                 int stepsPerSecond);

} // namespace rubblesim
