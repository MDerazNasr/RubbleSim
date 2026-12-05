// P6.9: the state reached by scrubbing equals the state reached by playing
// straight through, for long random sequences of jumps, on both engines,
// with any keyframe spacing; and a replay scrubbed backwards still verifies
// against its recording's checkpoints.
#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/Recording.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/replay/Timeline.h"
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using rubblesim::KeyframeStore;
using rubblesim::Recording;
using rubblesim::ReplayInput;
using rubblesim::World;

namespace {

// A recorded run: the scene, a drive with turns and standing still, its
// recording (with checkpoints every 60 ticks), and the hash a straight play
// reaches at every tick.
struct RecordedRun {
  World start;
  Recording recording;
  std::vector<std::uint64_t> straight;

  RecordedRun(const std::string &file, rubblesim::PhysicsEngine engine,
              std::uint64_t length)
      : start(build(file, engine)),
        recording(rubblesim::beginRecording(start, std::nullopt, 0)) {
    World world = start;
    straight.push_back(rubblesim::hashState(world.state()));
    for (std::uint64_t tick = 0; tick < length; ++tick) {
      const glm::vec2 move = tick < 150   ? glm::vec2{0.0F, -1.0F}
                             : tick < 210 ? glm::vec2{0.0F, 0.0F}
                             : tick < 330 ? glm::vec2{0.8F, -0.6F}
                                          : glm::vec2{-1.0F, 0.0F};
      recording.addCommand({move});
      world.step({move});
      recording.addCheckpoint(world);
      straight.push_back(rubblesim::hashState(world.state()));
    }
    recording.addCheckpoint(world, true);
  }

  static World build(const std::string &file, rubblesim::PhysicsEngine engine) {
    rubblesim::Scenario scenario =
        rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/" + file);
    scenario.engine = engine;
    return rubblesim::buildScene(scenario).world;
  }

  std::uint64_t length() const { return straight.size() - 1; }
};

// Jumps to `count` random ticks (seeded, so the same every run), checking
// each lands exactly on the straight play's state. Returns how many jumps
// went backwards, to make sure the test exercised them.
int scrubRandomly(const RecordedRun &run, std::uint64_t interval, int count,
                  std::uint64_t seed) {
  World world = run.start;
  KeyframeStore keyframes(interval);
  keyframes.capture(world);
  ReplayInput commands(run.recording.commands);
  rubblesim::Random random(seed);
  int backwards = 0;
  for (int i = 0; i < count; ++i) {
    const auto target = static_cast<std::uint64_t>(
        random.below(static_cast<int>(run.length()) + 1));
    backwards += target < world.tick() ? 1 : 0;
    rubblesim::seekTo(world, target, keyframes, commands);
    CAPTURE(i);
    CAPTURE(target);
    REQUIRE(world.tick() == target);
    REQUIRE(rubblesim::hashState(world.state()) == run.straight[target]);
  }
  return backwards;
}

} // namespace

TEST_CASE("Scrubbing lands where playing straight through does: box engine") {
  const RecordedRun run("blocked_doorway.json", rubblesim::PhysicsEngine::Box,
                        600);
  CHECK(scrubRandomly(run, 120, 300, 1) > 100);
}

TEST_CASE("Scrubbing lands where playing straight through does: MuJoCo") {
  const RecordedRun doorway("blocked_doorway.json",
                            rubblesim::PhysicsEngine::Mujoco, 400);
  CHECK(scrubRandomly(doorway, 120, 60, 2) > 15);
  // Rolling and tipping shapes: rotation and spin in the state too.
  const RecordedRun shapes("shapes_test.json", rubblesim::PhysicsEngine::Mujoco,
                           400);
  CHECK(scrubRandomly(shapes, 120, 60, 3) > 15);
}

TEST_CASE("Any keyframe spacing gives the same states") {
  const RecordedRun run("blocked_doorway.json", rubblesim::PhysicsEngine::Box,
                        400);
  // Every tick, an odd spacing, the usual, and one longer than the run
  // (only tick 0: every jump replays from the start).
  for (const std::uint64_t interval : {1, 7, 120, 1000}) {
    CAPTURE(interval);
    scrubRandomly(run, interval, 60, 4 + interval);
  }
}

TEST_CASE("A replay scrubbed backwards still matches its recording") {
  // The phase's "done when": play, scrub back and forth, then play on to
  // the end; every checkpoint passed matches the recorded hash.
  const RecordedRun run("blocked_doorway.json", rubblesim::PhysicsEngine::Box,
                        600);
  REQUIRE(run.recording.checkpoints.size() == 10);
  World world = run.start;
  KeyframeStore keyframes;
  keyframes.capture(world);
  ReplayInput commands(run.recording.commands);
  rubblesim::ReplayVerifier verifier(run.recording.checkpoints);

  const auto playTo = [&](std::uint64_t tick) {
    while (world.tick() < tick) {
      world.step(commands.commandFor(world.tick()));
      keyframes.capture(world);
      verifier.check(world);
    }
  };
  playTo(450);
  for (const std::uint64_t target : {100, 470, 30, 299, 0, 241}) {
    rubblesim::seekTo(world, target, keyframes, commands);
  }
  playTo(600);
  CHECK(verifier.checkedCount() == 10);
  CHECK_FALSE(verifier.firstMismatch().has_value());
  CHECK(rubblesim::hashState(world.state()) == run.straight[600]);
}

TEST_CASE("Scrubbing gives back the same contacts, not just the objects") {
  // The overlays draw contacts; after a jump they must be the straight
  // play's too (the hash covers pairs and impulses; compare points as well).
  const RecordedRun run("blocked_doorway.json", rubblesim::PhysicsEngine::Box,
                        400);
  World straight = run.start;
  ReplayInput commands(run.recording.commands);
  while (straight.tick() < 333) {
    straight.step(commands.commandFor(straight.tick()));
  }
  World world = run.start;
  KeyframeStore keyframes;
  keyframes.capture(world);
  rubblesim::seekTo(world, 400, keyframes, commands);
  rubblesim::seekTo(world, 333, keyframes, commands);
  REQUIRE(world.contacts().size() == straight.contacts().size());
  for (std::size_t i = 0; i < world.contacts().size(); ++i) {
    CHECK(world.contacts()[i].first == straight.contacts()[i].first);
    CHECK(world.contacts()[i].point == straight.contacts()[i].point);
    CHECK(world.contacts()[i].normalImpulse ==
          straight.contacts()[i].normalImpulse);
  }
}
