#pragma once

#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <memory>
#include <optional>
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

// A scripted run that a person can take over (P7.14): the script's command
// until the live source asks for any movement, then the live source for the
// rest of the run. Taking over is for good: letting go doesn't hand back to
// a script that has moved on without you.
class TakeoverInput final : public InputSource {
public:
  TakeoverInput(std::unique_ptr<InputSource> script,
                std::unique_ptr<InputSource> live);

  InputCommand commandFor(std::uint64_t tick) override;

  // The tick the person took over at, if they have.
  std::optional<std::uint64_t> takenOverAt() const { return takeover; }

private:
  std::unique_ptr<InputSource> script;
  std::unique_ptr<InputSource> live;
  std::optional<std::uint64_t> takeover;
};

// A scenario's drive (P7.11) as timed keys: each step starts at its time
// rounded to the nearest tick at `stepsPerSecond`.
std::vector<ScriptKey> driveKeys(std::span<const DriveStep> steps,
                                 int stepsPerSecond);

} // namespace rubblesim
