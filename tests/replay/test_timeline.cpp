#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/replay/Timeline.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

using rubblesim::KeyframeStore;
using rubblesim::ReplayInput;
using rubblesim::SeekResult;
using rubblesim::seekTo;
using rubblesim::World;

namespace {

// A replay of the doorway: its start, its commands, and the hash a straight
// play reaches at every tick, to compare jumps against.
struct Replay {
  World start;
  ReplayInput commands;
  std::vector<std::uint64_t> straight; // straight[t]: the hash at tick t

  explicit Replay(rubblesim::PhysicsEngine engine, std::uint64_t length)
      : start(build(engine)), commands({{{{0.0F, -1.0F}}, 200},
                                        {{{0.7F, -0.7F}}, 150},
                                        {{{-0.5F, 0.5F}}, length - 350}}) {
    World world = start;
    straight.push_back(rubblesim::hashState(world.state()));
    while (world.tick() < length) {
      world.step(commands.commandFor(world.tick()));
      straight.push_back(rubblesim::hashState(world.state()));
    }
  }

  static World build(rubblesim::PhysicsEngine engine) {
    rubblesim::Scenario scenario =
        rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
    scenario.engine = engine;
    return rubblesim::buildScene(scenario).world;
  }
};

} // namespace

TEST_CASE("Seeking forwards from the start plays through, keeping keyframes") {
  Replay replay(rubblesim::PhysicsEngine::Box, 600);
  World world = replay.start;
  KeyframeStore keyframes(120);
  keyframes.capture(world);

  const SeekResult result = seekTo(world, 310, keyframes, replay.commands);
  CHECK(world.tick() == 310);
  CHECK(rubblesim::hashState(world.state()) == replay.straight[310]);
  CHECK_FALSE(result.fromKeyframe); // carried on from tick 0 itself
  CHECK(result.startTick == 0);
  CHECK(result.ticksSimulated == 310);
  CHECK(keyframes.count() == 3); // 0, and 120 and 240 passed on the way
}

TEST_CASE("Seeking backwards restores the keyframe before the target") {
  Replay replay(rubblesim::PhysicsEngine::Box, 600);
  World world = replay.start;
  KeyframeStore keyframes(120);
  keyframes.capture(world);
  seekTo(world, 500, keyframes, replay.commands);

  const SeekResult back = seekTo(world, 130, keyframes, replay.commands);
  CHECK(world.tick() == 130);
  CHECK(rubblesim::hashState(world.state()) == replay.straight[130]);
  CHECK(back.fromKeyframe);
  CHECK(back.startTick == 120);
  CHECK(back.ticksSimulated == 10);

  // Exactly onto a keyframe: nothing to simulate.
  const SeekResult onto = seekTo(world, 480, keyframes, replay.commands);
  CHECK(rubblesim::hashState(world.state()) == replay.straight[480]);
  CHECK(onto.startTick == 480);
  CHECK(onto.ticksSimulated == 0);
}

TEST_CASE("A short step forwards carries on instead of restoring") {
  Replay replay(rubblesim::PhysicsEngine::Box, 600);
  World world = replay.start;
  KeyframeStore keyframes(120);
  keyframes.capture(world);
  seekTo(world, 130, keyframes, replay.commands);

  const SeekResult ahead = seekTo(world, 135, keyframes, replay.commands);
  CHECK_FALSE(ahead.fromKeyframe); // not back to 120 and 15 ticks
  CHECK(ahead.startTick == 130);
  CHECK(ahead.ticksSimulated == 5);
  CHECK(rubblesim::hashState(world.state()) == replay.straight[135]);

  // To where it already is: nothing at all.
  const SeekResult stay = seekTo(world, 135, keyframes, replay.commands);
  CHECK(stay.ticksSimulated == 0);
  CHECK_FALSE(stay.fromKeyframe);

  // Far forwards past the last keyframe kept: carries on, keeping new ones.
  const SeekResult far = seekTo(world, 590, keyframes, replay.commands);
  CHECK(far.startTick == 135);
  CHECK(rubblesim::hashState(world.state()) == replay.straight[590]);
  CHECK(keyframes.count() == 5); // 0, 120, 240, 360, 480
}

TEST_CASE("A keyframe is restored by copy, so it serves every later jump") {
  Replay replay(rubblesim::PhysicsEngine::Box, 600);
  World world = replay.start;
  KeyframeStore keyframes(120);
  keyframes.capture(world);
  seekTo(world, 400, keyframes, replay.commands);
  for (const std::uint64_t target : {250, 300, 245, 359}) {
    seekTo(world, target, keyframes, replay.commands);
    CHECK(rubblesim::hashState(world.state()) == replay.straight[target]);
  }
  CHECK(keyframes.latestAtOrBefore(359)->tick() == 240);
  CHECK(rubblesim::hashState(keyframes.latestAtOrBefore(359)->state()) ==
        replay.straight[240]);
}

TEST_CASE("Seeking works the same on MuJoCo") {
  Replay replay(rubblesim::PhysicsEngine::Mujoco, 400);
  World world = replay.start;
  KeyframeStore keyframes(120);
  keyframes.capture(world);
  for (const std::uint64_t target : {390, 125, 250, 7, 241, 400}) {
    CAPTURE(target);
    seekTo(world, target, keyframes, replay.commands);
    CHECK(rubblesim::hashState(world.state()) == replay.straight[target]);
  }
}

TEST_CASE("Seeking needs a keyframe to start from") {
  Replay replay(rubblesim::PhysicsEngine::Box, 360);
  World world = replay.start;
  KeyframeStore empty(120);
  CHECK_THROWS_AS(seekTo(world, 50, empty, replay.commands), std::logic_error);
}

TEST_CASE("Jumping back passes checkpoints again without counting them twice") {
  rubblesim::Recording recording = rubblesim::beginRecording(
      Replay::build(rubblesim::PhysicsEngine::Box), std::nullopt, 0);
  Replay replay(rubblesim::PhysicsEngine::Box, 300);
  recording.checkpoints = {{60, replay.straight[60]},
                           {120, replay.straight[120]},
                           {180, replay.straight[180]}};
  rubblesim::ReplayVerifier verifier(recording.checkpoints);
  World world = replay.start;
  for (int pass = 0; pass < 2; ++pass) { // play to 200, jump back, again
    world = replay.start;
    while (world.tick() < 200) {
      world.step(replay.commands.commandFor(world.tick()));
      CHECK_FALSE(verifier.check(world).has_value());
    }
  }
  CHECK(verifier.checkedCount() == 3);
}

TEST_CASE("The replay controls' jumps stay within the recording") {
  using rubblesim::ScrubAction;
  using rubblesim::scrubTarget;
  // 600 recorded ticks, 120 a second, from tick 130.
  CHECK(scrubTarget(130, 600, 120, ScrubAction::Start) == 0);
  CHECK(scrubTarget(130, 600, 120, ScrubAction::BackSecond) == 10);
  CHECK(scrubTarget(130, 600, 120, ScrubAction::BackTick) == 129);
  CHECK(scrubTarget(130, 600, 120, ScrubAction::ForwardTick) == 131);
  CHECK(scrubTarget(130, 600, 120, ScrubAction::ForwardSecond) == 250);
  CHECK(scrubTarget(130, 600, 120, ScrubAction::End) == 600);
  // At the edges: never below 0 (an unsigned 0 - 1 would wrap round to
  // 18 billion billion) and never past the end.
  CHECK(scrubTarget(50, 600, 120, ScrubAction::BackSecond) == 0);
  CHECK(scrubTarget(0, 600, 120, ScrubAction::BackTick) == 0);
  CHECK(scrubTarget(550, 600, 120, ScrubAction::ForwardSecond) == 600);
  CHECK(scrubTarget(600, 600, 120, ScrubAction::ForwardTick) == 600);
}
