#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using rubblesim::CommandRun;
using rubblesim::InputCommand;
using rubblesim::Recording;
using rubblesim::ReplayInput;

namespace {

InputCommand move(float x, float z) { return InputCommand{{x, z}}; }

std::string fileText(const char *path) {
  std::ifstream file(path);
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

// The doorway scenario, recorded at its start, and the world built from it.
struct Doorway {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  rubblesim::Scene scene = rubblesim::buildScene(scenario);
  Recording recording = rubblesim::beginRecording(
      scene.world, fileText(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json"),
      scenario.seed);
};

} // namespace

TEST_CASE("A replay gives each tick its recorded command, then none") {
  ReplayInput input({{move(0.0F, -1.0F), 3},
                     {move(1.0F, 0.0F), 2},
                     {move(0.0F, 0.0F), 1},
                     {move(-1.0F, 1.0F), 4}});
  CHECK(input.length() == 10);
  const std::vector<InputCommand> expected = {
      move(0, -1), move(0, -1), move(0, -1), move(1, 0),  move(1, 0),
      move(0, 0),  move(-1, 1), move(-1, 1), move(-1, 1), move(-1, 1)};
  for (std::uint64_t tick = 0; tick < expected.size(); ++tick) {
    CAPTURE(tick);
    CHECK(input.commandFor(tick) == expected[tick]);
  }
  // After the end: the robot stands still.
  CHECK(input.commandFor(10) == InputCommand{});
  CHECK(input.commandFor(1'000'000) == InputCommand{});
  // In any order: playback will jump around later.
  CHECK(input.commandFor(7) == move(-1, 1));
  CHECK(input.commandFor(0) == move(0, -1));
  CHECK(input.commandFor(4) == move(1, 0));
}

TEST_CASE("An empty replay has no commands") {
  ReplayInput input({});
  CHECK(input.length() == 0);
  CHECK(input.commandFor(0) == InputCommand{});
}

TEST_CASE("A recording's scenario comes back with the seed it used") {
  Doorway doorway;
  doorway.recording.seed = 7; // as if run with --seed 7
  const auto scenario = rubblesim::scenarioOf(doorway.recording);
  REQUIRE(scenario.has_value());
  CHECK(scenario->name == "Blocked doorway");
  CHECK(scenario->seed == 7);

  Recording demo = doorway.recording;
  demo.scenarioJson.reset();
  CHECK_FALSE(rubblesim::scenarioOf(demo).has_value());

  Recording broken = doorway.recording;
  broken.scenarioJson = R"({"name": "x", "physics": "bullet"})";
  CHECK_THROWS_AS(rubblesim::scenarioOf(broken), rubblesim::RecordingError);

  Recording otherEngine = doorway.recording;
  otherEngine.engine = rubblesim::PhysicsEngine::Mujoco;
  CHECK_THROWS_WITH_AS(rubblesim::scenarioOf(otherEngine),
                       "recording: its scenario asks for the box engine but "
                       "it was recorded on mujoco",
                       rubblesim::RecordingError);
}

TEST_CASE("A replay that starts as recorded has nothing to warn about") {
  Doorway doorway;
  const rubblesim::Scene rebuilt =
      rubblesim::buildScene(*rubblesim::scenarioOf(doorway.recording));
  CHECK(rubblesim::checkReplayStart(doorway.recording, rebuilt.world).empty());
}

TEST_CASE("A replay that starts differently says which object") {
  Doorway doorway;
  Recording recording = doorway.recording;
  recording.initialObjects[12].position.x += 0.5F;
  recording.initialHash ^= 1; // as if the scene had been built differently
  const auto problems =
      rubblesim::checkReplayStart(recording, doorway.scene.world);
  REQUIRE(problems.size() == 1);
  CHECK(problems[0].find("the scene builds differently now (object 12 starts "
                         "at (") == 0);
  CHECK(problems[0].find("won't match") != std::string::npos);
}

TEST_CASE("A replay warns about another build, version or timestep") {
  Doorway doorway;
  Recording recording = doorway.recording;
  recording.build = recording.build == "debug" ? "optimised" : "debug";
  recording.program = "RubbleSim 0.0.1";
  recording.timestepSeconds = 1.0F / 60.0F;
  const auto problems =
      rubblesim::checkReplayStart(recording, doorway.scene.world);
  REQUIRE(problems.size() == 3);
  CHECK(problems[0].find("the timestep differs") == 0);
  CHECK(problems[1].find("recorded in a ") == 0);
  CHECK(problems[2].find("recorded by RubbleSim 0.0.1") == 0);
}

TEST_CASE("Replaying a recording reproduces the run exactly") {
  // Record 400 ticks of driving, with standing-still ticks in the middle.
  Doorway doorway;
  rubblesim::World original = doorway.scene.world;
  Recording recording = doorway.recording;
  for (std::uint64_t tick = 0; tick < 400; ++tick) {
    const InputCommand command =
        tick < 150 ? move(0.0F, -1.0F)
                   : (tick < 200 ? InputCommand{} : move(0.6F, -0.8F));
    recording.addCommand(command);
    original.step(command);
  }

  // Play it back into a world built from the recording alone.
  rubblesim::World replayed =
      rubblesim::buildScene(*rubblesim::scenarioOf(recording)).world;
  ReplayInput input(recording.commands);
  while (replayed.tick() < input.length()) {
    replayed.step(input.commandFor(replayed.tick()));
  }
  CHECK(replayed.tick() == 400);
  CHECK(rubblesim::hashState(replayed.state()) ==
        rubblesim::hashState(original.state()));
}

TEST_CASE("A replay is checked against the recording's checkpoints") {
  rubblesim::World world;
  rubblesim::Object crate;
  crate.transform.position = {0.0F, 2.0F, 0.0F};
  world.addObject(crate);
  rubblesim::World replayed = world;

  Recording recording = rubblesim::beginRecording(world, std::nullopt, 0);
  recording.checkEvery = 10;
  for (int i = 0; i < 35; ++i) {
    world.step({});
    recording.addCheckpoint(world);
  }
  recording.addCheckpoint(world, true);
  REQUIRE(recording.checkpoints.size() == 4); // 10, 20, 30 and 35

  // A faithful replay: every checkpoint reached and matching.
  rubblesim::ReplayVerifier verifier(recording.checkpoints);
  for (int i = 0; i < 35; ++i) {
    replayed.step({});
    CHECK_FALSE(verifier.check(replayed).has_value());
  }
  CHECK(verifier.checkedCount() == 4);
  CHECK(verifier.total() == 4);
  CHECK_FALSE(verifier.firstMismatch().has_value());
}

TEST_CASE("A replay that drifts is reported once, at the first checkpoint") {
  rubblesim::World world;
  rubblesim::Object crate;
  crate.transform.position = {0.0F, 2.0F, 0.0F};
  world.addObject(crate);
  rubblesim::World drifting = world;

  Recording recording = rubblesim::beginRecording(world, std::nullopt, 0);
  recording.checkEvery = 10;
  for (int i = 0; i < 40; ++i) {
    world.step({});
    recording.addCheckpoint(world);
  }

  rubblesim::ReplayVerifier verifier(recording.checkpoints);
  std::vector<std::uint64_t> reported;
  for (int i = 0; i < 40; ++i) {
    if (i == 14) { // something goes wrong after tick 14
      rubblesim::WorldState state = drifting.state();
      state.objects[0].velocity.x += 1e-6F;
      drifting.restore(state);
    }
    drifting.step({});
    if (const auto mismatch = verifier.check(drifting)) {
      reported.push_back(mismatch->tick);
      CHECK(mismatch->expected == recording.checkpoints[1].hash);
      CHECK(mismatch->actual == rubblesim::hashState(drifting.state()));
    }
  }
  // Found at the next checkpoint after the change, and only once.
  CHECK(reported == std::vector<std::uint64_t>{20});
  CHECK(verifier.firstMismatch()->tick == 20);
  CHECK(verifier.checkedCount() == 4);
}

TEST_CASE("A replay makes its kinds from the recording's own catalogue") {
  // The catalogue changed since: the recording's crate weighs 99 kg.
  Recording recording;
  recording.engine = rubblesim::PhysicsEngine::Box;
  recording.scenarioJson =
      R"({"name": "x", "objects": [{"kind": "crate", "position": [0, 0]}]})";
  recording.catalogueJson = R"({"kinds": [{"name": "crate", "shape": "box",
      "size": [0.5, 0.5, 0.5], "mass": 99, "texture": "objects/crate.png"}]})";
  const auto scenario = rubblesim::scenarioOf(recording);
  REQUIRE(scenario.has_value());
  CHECK(scenario->objects.at(0).mass == 99.0F);
  // Without one (an older file): today's catalogue.
  recording.catalogueJson.reset();
  CHECK(rubblesim::scenarioOf(recording)->objects.at(0).mass ==
        rubblesim::defaultCatalogue().find("crate")->mass);
}
