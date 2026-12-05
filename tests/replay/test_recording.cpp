#include "rubblesim/replay/Recording.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <bit>
#include <filesystem>
#include <fstream>
#include <string>

using rubblesim::InputCommand;
using rubblesim::Recording;
using rubblesim::RecordingError;
using rubblesim::recordingFromJson;
using rubblesim::recordingToJson;

namespace {

InputCommand move(float x, float z) { return InputCommand{{x, z}}; }

bool sameBits(float a, float b) {
  return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

// A small recording with something in every field.
Recording sample() {
  rubblesim::World world;
  rubblesim::Object crate;
  crate.transform.position = {0.1F, 0.3F, -2.7F};
  crate.transform.rotation = glm::quat(0.9238795F, 0.0F, 0.38268343F, 0.0F);
  crate.velocity = {1.0F / 3.0F, 0.0F, -0.2F};
  world.addObject(crate);
  Recording recording = rubblesim::beginRecording(
      world, std::string(R"({"name": "Tiny", "seed": 3})"), 7);
  recording.addCommand(move(0.0F, -1.0F));
  recording.addCommand(move(0.70710677F, -0.70710677F));
  recording.addCommand(move(0.70710677F, -0.70710677F));
  recording.checkEvery = 2;
  recording.checkpoints = {{2, 0x0123456789abcdefULL},
                           {3, 0xfedcba9876543210ULL}};
  return recording;
}

} // namespace

TEST_CASE("Commands held for several ticks are stored once with a count") {
  Recording recording;
  CHECK(recording.tickCount() == 0);
  recording.addCommand(move(0.0F, -1.0F));
  recording.addCommand(move(0.0F, -1.0F));
  recording.addCommand(move(0.0F, -1.0F));
  recording.addCommand(move(1.0F, 0.0F));
  recording.addCommand(move(0.0F, -1.0F)); // the same as earlier: a new run
  REQUIRE(recording.commands.size() == 3);
  CHECK(recording.commands[0].ticks == 3);
  CHECK(recording.commands[1].command == move(1.0F, 0.0F));
  CHECK(recording.commands[1].ticks == 1);
  CHECK(recording.commands[2].ticks == 1);
  CHECK(recording.tickCount() == 5);
}

TEST_CASE("A recording starts from the world as it is") {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  const Recording recording =
      rubblesim::beginRecording(scene.world, "{}", scenario.seed);

  CHECK(recording.program.find("RubbleSim ") == 0);
  CHECK((recording.build == "debug" || recording.build == "optimised"));
  CHECK(recording.seed == 42);
  CHECK(recording.engine == rubblesim::PhysicsEngine::Box);
  CHECK(recording.timestepSeconds == scene.world.timestepSeconds());
  CHECK(recording.initialHash == rubblesim::hashState(scene.world.state()));
  REQUIRE(recording.initialObjects.size() == scene.world.objects().size());
  const rubblesim::Object &last = scene.world.objects().back();
  CHECK(recording.initialObjects.back().id == last.id);
  CHECK(recording.initialObjects.back().position == last.transform.position);
  CHECK(recording.tickCount() == 0);
}

TEST_CASE("A recording reads back exactly as it was written") {
  const Recording original = sample();
  const Recording copy = recordingFromJson(recordingToJson(original));

  CHECK(copy.program == original.program);
  CHECK(copy.build == original.build);
  REQUIRE(copy.scenarioJson.has_value());
  // The scenario comes back as the same JSON, written compactly.
  CHECK(*copy.scenarioJson == R"({"name":"Tiny","seed":3})");
  CHECK(copy.seed == 7);
  CHECK(copy.engine == original.engine);
  CHECK(sameBits(copy.timestepSeconds, original.timestepSeconds));
  CHECK(copy.initialHash == original.initialHash);
  REQUIRE(copy.initialObjects.size() == 1);
  const auto &a = original.initialObjects[0];
  const auto &b = copy.initialObjects[0];
  // Every float bit for bit, including 1/3 and the rotation's irrational
  // parts, which no short decimal writes exactly.
  CHECK(sameBits(b.position.x, a.position.x));
  CHECK(sameBits(b.position.z, a.position.z));
  CHECK(sameBits(b.rotation.w, a.rotation.w));
  CHECK(sameBits(b.rotation.y, a.rotation.y));
  CHECK(sameBits(b.velocity.x, a.velocity.x));
  REQUIRE(copy.commands.size() == 2);
  CHECK(copy.commands[1].ticks == 2);
  CHECK(sameBits(copy.commands[1].command.pusherMove.x, 0.70710677F));
  CHECK(copy.tickCount() == 3);
  CHECK(copy.checkEvery == 2);
  REQUIRE(copy.checkpoints.size() == 2);
  CHECK(copy.checkpoints[0].tick == 2);
  CHECK(copy.checkpoints[0].hash == 0x0123456789abcdefULL);
  CHECK(copy.checkpoints[1].hash == 0xfedcba9876543210ULL);
}

TEST_CASE("A version 1 file still loads, with nothing to check") {
  std::string text = recordingToJson(sample());
  // A version 1 file: the version, and no checks.
  text.replace(text.find("\"version\": 3"), 12, "\"version\": 1");
  text = text.substr(0, text.find(",\n \"check_every\"")) + "\n}\n";
  const Recording old = recordingFromJson(text);
  CHECK(old.checkEvery == 0);
  CHECK(old.checkpoints.empty());
  CHECK(old.tickCount() == 3);
}

TEST_CASE("Checkpoints are kept every N ticks and at the end") {
  rubblesim::World world;
  rubblesim::Object crate;
  crate.transform.position = {0.0F, 2.0F, 0.0F};
  world.addObject(crate);
  Recording recording = rubblesim::beginRecording(world, std::nullopt, 0);
  recording.checkEvery = 60;
  recording.addCheckpoint(world); // tick 0: the initial hash covers it
  CHECK(recording.checkpoints.empty());
  for (int i = 0; i < 150; ++i) {
    recording.addCommand({});
    world.step({});
    recording.addCheckpoint(world);
  }
  REQUIRE(recording.checkpoints.size() == 2);
  CHECK(recording.checkpoints[0].tick == 60);
  CHECK(recording.checkpoints[1].tick == 120);
  CHECK(recording.checkpoints[1].hash != recording.checkpoints[0].hash);

  recording.addCheckpoint(world, true); // the end of the run: tick 150
  recording.addCheckpoint(world, true); // not twice
  REQUIRE(recording.checkpoints.size() == 3);
  CHECK(recording.checkpoints[2].tick == 150);
  CHECK(recording.checkpoints[2].hash == rubblesim::hashState(world.state()));
}

TEST_CASE("The demo scene records no scenario") {
  rubblesim::World world;
  Recording recording = rubblesim::beginRecording(world, std::nullopt, 0);
  const std::string text = recordingToJson(recording);
  CHECK(text.find("\"scenario\": null") != std::string::npos);
  CHECK_FALSE(recordingFromJson(text).scenarioJson.has_value());
}

TEST_CASE("The file says what it is, and stores commands as [x, z, ticks]") {
  const std::string text = recordingToJson(sample());
  CHECK(text.find("\"format\": \"rubblesim-recording\"") != std::string::npos);
  CHECK(text.find("\"version\": 3") != std::string::npos);
  CHECK(text.find("\"check_every\": 2") != std::string::npos);
  CHECK(text.find("[2,\"0123456789abcdef\"]") != std::string::npos);
  CHECK(text.find("\"ticks\": 3") != std::string::npos);
  CHECK(text.find("\"physics\": \"box\"") != std::string::npos);
  CHECK(text.find("\"hash\": \"" + rubblesim::hashText(sample().initialHash) +
                  "\"") != std::string::npos);
  CHECK(text.back() == '\n');
}

TEST_CASE("Anything that isn't a recording this program reads is refused") {
  const auto error = [](const std::string &text) {
    try {
      recordingFromJson(text);
    } catch (const RecordingError &e) {
      return std::string(e.what());
    }
    return std::string("no error");
  };
  CHECK(error("not json").find("not valid JSON") != std::string::npos);
  CHECK(error(R"({"name": "a scenario"})").find("not a RubbleSim recording") !=
        std::string::npos);

  // A real recording with one thing changed.
  const std::string good = recordingToJson(sample());
  const auto changed = [&](const std::string &from, const std::string &to) {
    std::string text = good;
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
  };
  CHECK(error(good) == "no error");
  CHECK(error(changed("\"version\": 3", "\"version\": 4")) ==
        "recording: format version 4, this program reads versions 1 to 3");
  CHECK(
      error(changed("[2,\"0123456789abcdef\"]", "[4,\"0123456789abcdef\"]")) ==
      "recording: checks must be in tick order, within the recorded ticks");
  CHECK(error(changed("\"0123456789abcdef\"", "\"0123\"")) ==
        "recording: a check's hash must be 16 hex digits");
  CHECK(error(changed("\"seed\": 7", "\"seeds\": 7")) ==
        "recording: missing \"seed\"");
  CHECK(error(changed("\"ticks\": 3", "\"ticks\": 4")) ==
        "recording: \"ticks\" doesn't match the commands");
  CHECK(error(changed("\"physics\": \"box\"", "\"physics\": \"bullet\"")) ==
        "recording: physics must be \"box\" or \"mujoco\"");
  CHECK(error(changed("\"seed\": 7", "\"seed\": -7")) ==
        "recording: seed must be a whole number of 0 or more");
  const std::string hash = rubblesim::hashText(sample().initialHash);
  CHECK(error(changed(hash, "zz" + hash.substr(2))) ==
        "recording: initial hash must be 16 hex digits");
  // A field of the wrong type is still a RecordingError, not a crash.
  CHECK(error(changed("\"build\": \"", "\"build\": 5, \"x\": \""))
            .find("recording: ") == 0);
}

TEST_CASE("A recording survives a trip through a file") {
  const auto path =
      std::filesystem::temp_directory_path() / "rubblesim_test_recording.json";
  const Recording original = sample();
  rubblesim::saveRecording(original, path);
  const Recording loaded = rubblesim::loadRecording(path);
  CHECK(loaded.tickCount() == 3);
  CHECK(loaded.initialHash == original.initialHash);
  std::filesystem::remove(path);

  CHECK_THROWS_AS(rubblesim::loadRecording(path), RecordingError);
}

TEST_CASE("A recording carries the object catalogue (version 3)") {
  rubblesim::World world;
  const std::string catalogue =
      R"({"kinds": [{"name": "ball", "shape": "sphere", "size": [0.2, 0.2, 0.2], "mass": 1, "texture": "b.png"}]})";
  const Recording recording =
      rubblesim::beginRecording(world, std::nullopt, 0, catalogue);
  const std::string text = recordingToJson(recording);
  CHECK(text.find("\"catalogue\": {\"kinds\"") != std::string::npos);
  const Recording copy = recordingFromJson(text);
  REQUIRE(copy.catalogueJson.has_value());
  // The same kinds come back (written compactly).
  CHECK(rubblesim::parseCatalogue(*copy.catalogueJson, "x").kinds.at(0).name ==
        "ball");
  // None: null.
  const Recording without = rubblesim::beginRecording(world, std::nullopt, 0);
  CHECK(recordingToJson(without).find("\"catalogue\": null") !=
        std::string::npos);
  CHECK_FALSE(
      recordingFromJson(recordingToJson(without)).catalogueJson.has_value());
}
