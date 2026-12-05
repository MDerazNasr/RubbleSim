#pragma once

#include "rubblesim/replay/Recording.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/World.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rubblesim {

// The recorded commands as an input source (P6.4): the world asks for tick
// t's command and gets exactly the one recorded for tick t. After the last
// recorded tick, no command (the robot stands still).
//
// Any tick can be asked for in any order (a binary search over where each
// run ends), so playback can later jump around the timeline (P6.7).
class ReplayInput final : public InputSource {
public:
  explicit ReplayInput(std::vector<CommandRun> runs);

  InputCommand commandFor(std::uint64_t tick) override;

  // How many ticks were recorded: commands exist for ticks 0 to length - 1.
  std::uint64_t length() const { return ends.empty() ? 0 : ends.back(); }

private:
  std::vector<CommandRun> runs;
  // ends[i]: the first tick after run i (the runs' ticks added up so far).
  std::vector<std::uint64_t> ends;
};

// Where a replay first stopped matching its recording (P6.5).
struct ReplayMismatch {
  std::uint64_t tick = 0;
  std::uint64_t expected = 0; // the recorded hash
  std::uint64_t actual = 0;   // the replay's
};

// Checks a replay against the recording's checkpoints as it plays (P6.5).
// Call check() after every step; it compares the state hash on checkpoint
// ticks only (hashing every tick would cost more and say no more).
class ReplayVerifier {
public:
  explicit ReplayVerifier(std::vector<Checkpoint> checkpoints);

  // If the world's tick has a checkpoint, compares the hashes. Returns the
  // mismatch the first time there is one; afterwards everything differs, so
  // later mismatches aren't reported again.
  std::optional<ReplayMismatch> check(const World &world);

  // How many different checkpoints have been reached (passing one again
  // after jumping back doesn't count twice).
  std::size_t checkedCount() const { return checked; }
  std::size_t total() const { return checkpoints.size(); }
  const std::optional<ReplayMismatch> &firstMismatch() const {
    return mismatch;
  }

private:
  std::vector<Checkpoint> checkpoints; // in tick order
  std::vector<bool> reached;           // one per checkpoint
  std::size_t checked = 0;
  std::optional<ReplayMismatch> mismatch;
};

// The scenario a recording was made from, with the seed it used; nothing for
// the built-in demo scene. Throws RecordingError if the stored scenario is
// broken or doesn't match the recording's engine.
std::optional<Scenario> scenarioOf(const Recording &recording);

// Checks a freshly built world against the recording before playback starts.
// Returns problems to warn about, most serious first; empty if it starts
// exactly as recorded and in the same kind of build:
// - a different timestep (the replay can't be right);
// - a different start: the first object that differs, or the hash;
// - another build kind or program version (it may drift later).
std::vector<std::string> checkReplayStart(const Recording &recording,
                                          const World &world);

} // namespace rubblesim
