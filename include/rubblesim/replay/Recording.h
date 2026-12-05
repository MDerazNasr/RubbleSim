#pragma once

#include "rubblesim/physics/PhysicsEngine.h"
#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/World.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace rubblesim {

// One command held for a number of ticks in a row. Keys are held down for
// many ticks, so storing each command once with a count keeps files small
// (run-length encoding).
struct CommandRun {
  InputCommand command;
  std::uint64_t ticks = 0;
};

// Where an object started: enough to check a rebuilt world starts in the same
// place, object by object.
struct InitialObject {
  std::uint32_t id = 0;
  glm::vec3 position{0.0F};
  glm::quat rotation{1.0F, 0.0F, 0.0F, 0.0F};
  glm::vec3 velocity{0.0F};
};

// The state hash after a tick, kept so a replay can check it got there too
// (P6.5).
struct Checkpoint {
  std::uint64_t tick = 0;
  std::uint64_t hash = 0;
};

// Everything needed to run a session again (P6.3): what to build, how to step
// it, and the command of every tick. Saved as JSON.
struct Recording {
  // Version 2 added the checkpoints (P6.5), version 3 the object catalogue
  // (P7.5). Older files still load, without them.
  static constexpr int kFormatVersion = 3;
  static constexpr int kOldestReadableVersion = 1;
  // A checkpoint every half second at 120 ticks a second.
  static constexpr std::uint64_t kDefaultCheckEvery = 60;

  std::string program; // "RubbleSim 0.1.0": what wrote it
  // "debug" or "optimised": the two round floats differently (P4.8), so a
  // replay is only exact in the same kind of build.
  std::string build;
  // The scenario file's JSON as it was loaded, or empty for the built-in
  // demo scene. Kept whole, so the file replays even if the scenario file
  // changes or is deleted later.
  std::optional<std::string> scenarioJson;
  // The object catalogue's JSON the scenario's kinds came from (P7.5), or
  // empty (the demo scene, or a file older than version 3).
  std::optional<std::string> catalogueJson;
  std::uint64_t seed = 0; // the seed used (the file's, or --seed's)
  PhysicsEngine engine = PhysicsEngine::Box;
  float timestepSeconds = 0.0F;
  // The world before the first step: its state hash, and each object's
  // starting position, rotation and velocity.
  std::uint64_t initialHash = 0;
  std::vector<InitialObject> initialObjects;
  std::vector<CommandRun> commands; // in tick order
  // The state hash after every `checkEvery`-th tick, and after the last one
  // (P6.5); in tick order. checkEvery is 0 in version 1 files: none kept.
  std::uint64_t checkEvery = kDefaultCheckEvery;
  std::vector<Checkpoint> checkpoints;

  // Adds the next tick's command: one more tick of the last run if it is the
  // same command, else a new run.
  void addCommand(const InputCommand &command);
  // Call after each step: keeps the world's hash if its tick is a multiple
  // of checkEvery, or if `last` (the end of the run, so every recording ends
  // on a checkpoint). Never keeps the same tick twice.
  void addCheckpoint(const World &world, bool last = false);
  // How many ticks have been recorded (the runs' ticks added up).
  std::uint64_t tickCount() const;
};

// The kind of build this program is: "debug" or "optimised".
std::string_view buildKind();

// Starts a recording of `world` as it is now, before its first step.
Recording beginRecording(const World &world,
                         std::optional<std::string> scenarioJson,
                         std::uint64_t seed,
                         std::optional<std::string> catalogueJson = {});

// A recording file's problem: what is wrong and where.
class RecordingError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

// To and from JSON text. Floats are written so they read back to exactly the
// same bits. Reading throws RecordingError for anything that isn't a
// recording this program understands.
std::string recordingToJson(const Recording &recording);
Recording recordingFromJson(std::string_view json);

// The same, to and from a file. Throw RecordingError if the file can't be
// written or read.
void saveRecording(const Recording &recording,
                   const std::filesystem::path &path);
Recording loadRecording(const std::filesystem::path &path);

} // namespace rubblesim
