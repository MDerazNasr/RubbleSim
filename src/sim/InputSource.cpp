#include "rubblesim/sim/InputSource.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace rubblesim {

glm::vec2 moveFromKeys(bool forward, bool back, bool left, bool right) {
  glm::vec2 move{0.0F, 0.0F};
  move.x = (right ? 1.0F : 0.0F) - (left ? 1.0F : 0.0F);
  move.y = (back ? 1.0F : 0.0F) - (forward ? 1.0F : 0.0F);
  const float length = glm::length(move);
  return length > 1.0F ? move / length : move;
}

ScriptedInput::ScriptedInput(std::vector<ScriptKey> newKeys)
    : keys(std::move(newKeys)) {
  // Stable: two keys at the same tick keep their order, and the later wins.
  std::stable_sort(
      keys.begin(), keys.end(),
      [](const ScriptKey &a, const ScriptKey &b) { return a.tick < b.tick; });
}

InputCommand ScriptedInput::commandFor(std::uint64_t tick) {
  // The first key that starts after this tick; the one before it is in force.
  const auto after =
      std::upper_bound(keys.begin(), keys.end(), tick,
                       [](std::uint64_t value, const ScriptKey &key) {
                         return value < key.tick;
                       });
  if (after == keys.begin()) {
    return InputCommand{};
  }
  return std::prev(after)->command;
}

std::vector<ScriptKey> driveKeys(std::span<const DriveStep> steps,
                                 int stepsPerSecond) {
  std::vector<ScriptKey> keys;
  keys.reserve(steps.size());
  for (const DriveStep &step : steps) {
    ScriptKey key;
    key.tick = static_cast<std::uint64_t>(
        std::llround(static_cast<double>(step.seconds) * stepsPerSecond));
    key.command.pusherMove = step.move;
    keys.push_back(key);
  }
  return keys;
}

TakeoverInput::TakeoverInput(std::unique_ptr<InputSource> newScript,
                             std::unique_ptr<InputSource> newLive)
    : script(std::move(newScript)), live(std::move(newLive)) {}

InputCommand TakeoverInput::commandFor(std::uint64_t tick) {
  // The live source is read every tick, so the first movement is noticed on
  // the tick it happens.
  const InputCommand mine = live->commandFor(tick);
  if (!takeover && mine.pusherMove != glm::vec2(0.0F)) {
    takeover = tick;
  }
  return takeover ? mine : script->commandFor(tick);
}

} // namespace rubblesim
