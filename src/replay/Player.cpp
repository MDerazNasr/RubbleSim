#include "rubblesim/replay/Player.h"

#include "rubblesim/Version.h"
#include "rubblesim/replay/StateHash.h"

#include <algorithm>
#include <bit>
#include <cstdio>

namespace rubblesim {

ReplayInput::ReplayInput(std::vector<CommandRun> commandRuns)
    : runs(std::move(commandRuns)) {
  std::uint64_t end = 0;
  for (const CommandRun &run : runs) {
    end += run.ticks;
    ends.push_back(end);
  }
}

InputCommand ReplayInput::commandFor(std::uint64_t tick) {
  // The first run that ends after `tick` is the one holding it.
  const auto it = std::upper_bound(ends.begin(), ends.end(), tick);
  if (it == ends.end()) {
    return {}; // past the end of the recording
  }
  return runs[static_cast<std::size_t>(it - ends.begin())].command;
}

ReplayVerifier::ReplayVerifier(std::vector<Checkpoint> points)
    : checkpoints(std::move(points)), reached(checkpoints.size(), false) {}

std::optional<ReplayMismatch> ReplayVerifier::check(const World &world) {
  const std::uint64_t tick = world.tick();
  // Binary search by tick: the replay may have been reset or (later) jumped.
  const auto it = std::lower_bound(
      checkpoints.begin(), checkpoints.end(), tick,
      [](const Checkpoint &c, std::uint64_t t) { return c.tick < t; });
  if (it == checkpoints.end() || it->tick != tick) {
    return std::nullopt;
  }
  const auto index = static_cast<std::size_t>(it - checkpoints.begin());
  if (!reached[index]) {
    reached[index] = true;
    ++checked;
  }
  const std::uint64_t actual = hashState(world.state());
  if (actual == it->hash || mismatch) {
    return std::nullopt;
  }
  mismatch = ReplayMismatch{tick, it->hash, actual};
  return mismatch;
}

std::optional<Scenario> scenarioOf(const Recording &recording) {
  if (!recording.scenarioJson) {
    return std::nullopt;
  }
  Scenario scenario;
  try {
    // The recording's own catalogue, if it has one (P7.5), so its kinds are
    // the ones it was made with.
    std::optional<ObjectCatalogue> catalogue;
    if (recording.catalogueJson) {
      catalogue =
          parseCatalogue(*recording.catalogueJson, "recording's catalogue");
    }
    scenario = parseScenario(*recording.scenarioJson, "recording's scenario",
                             catalogue ? &*catalogue : nullptr);
  } catch (const ScenarioError &error) {
    throw RecordingError(error.what());
  }
  if (scenario.engine != recording.engine) {
    throw RecordingError("recording: its scenario asks for the " +
                         std::string(engineName(scenario.engine)) +
                         " engine but it was recorded on " +
                         std::string(engineName(recording.engine)));
  }
  scenario.seed = recording.seed; // the seed used, which --seed may have set
  return scenario;
}

namespace {

bool sameBits(float a, float b) {
  return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

bool sameStart(const InitialObject &recorded, const Object &object) {
  const glm::vec3 &p = object.transform.position;
  const glm::quat &r = object.transform.rotation;
  const glm::vec3 &v = object.velocity;
  return recorded.id == object.id && sameBits(recorded.position.x, p.x) &&
         sameBits(recorded.position.y, p.y) &&
         sameBits(recorded.position.z, p.z) &&
         sameBits(recorded.rotation.w, r.w) &&
         sameBits(recorded.rotation.x, r.x) &&
         sameBits(recorded.rotation.y, r.y) &&
         sameBits(recorded.rotation.z, r.z) &&
         sameBits(recorded.velocity.x, v.x) &&
         sameBits(recorded.velocity.y, v.y) &&
         sameBits(recorded.velocity.z, v.z);
}

std::string at(const glm::vec3 &p) {
  char text[96];
  std::snprintf(text, sizeof(text), "(%.9g, %.9g, %.9g)",
                static_cast<double>(p.x), static_cast<double>(p.y),
                static_cast<double>(p.z));
  return text;
}

} // namespace

std::vector<std::string> checkReplayStart(const Recording &recording,
                                          const World &world) {
  std::vector<std::string> problems;
  if (!sameBits(recording.timestepSeconds, world.timestepSeconds())) {
    problems.push_back("the timestep differs from the recording's: the "
                       "replay can't match");
  }

  if (hashState(world.state()) != recording.initialHash) {
    const auto &objects = world.objects();
    const auto &recorded = recording.initialObjects;
    std::string where = "its state hash differs";
    if (objects.size() != recorded.size()) {
      where = std::to_string(objects.size()) + " objects, recorded " +
              std::to_string(recorded.size());
    } else {
      for (std::size_t i = 0; i < objects.size(); ++i) {
        if (!sameStart(recorded[i], objects[i])) {
          where = "object " + std::to_string(objects[i].id) + " starts at " +
                  at(objects[i].transform.position) + ", recorded at " +
                  at(recorded[i].position);
          break;
        }
      }
    }
    problems.push_back("the scene builds differently now (" + where +
                       "): the replay won't match the recording");
  }

  if (recording.build != buildKind()) {
    problems.push_back("recorded in a " + recording.build +
                       " build, playing in a " + std::string(buildKind()) +
                       " one: results may drift apart");
  }
  const std::string program = "RubbleSim " + std::string(versionString());
  if (recording.program != program) {
    problems.push_back("recorded by " + recording.program + ", playing in " +
                       program);
  }
  return problems;
}

} // namespace rubblesim
