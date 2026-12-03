// Phase 2 as a whole: a scenario file, the fixed-step loop, pause, commands
// and reset, used together the way the app uses them.
#include "rubblesim/sim/FixedStepClock.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/PauseControl.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <cstring>

using rubblesim::FixedStepClock;
using rubblesim::InputCommand;
using rubblesim::PauseControl;
using rubblesim::Scenario;
using rubblesim::ScriptedInput;
using rubblesim::World;

namespace {

const char *const kDoorway = RUBBLESIM_CONFIG_DIR "/blocked_doorway.json";

ScriptedInput drive() {
  InputCommand forward;
  forward.pusherMove = {0.0F, -1.0F};
  InputCommand right;
  right.pusherMove = {1.0F, 0.0F};
  return ScriptedInput({{0, forward}, {90, right}, {200, InputCommand{}}});
}

bool sameObjects(const World &a, const World &b) {
  return a.objects().size() == b.objects().size() &&
         std::memcmp(a.objects().data(), b.objects().data(),
                     a.objects().size() * sizeof(rubblesim::Object)) == 0;
}

// Runs the app's frame loop at a given display rate until `ticks` ticks have
// run: real time in, whole fixed steps out, commands from a script.
void runFrames(World &world, double frameSeconds, std::uint64_t ticks) {
  FixedStepClock clock(world.timestepSeconds());
  PauseControl pause;
  ScriptedInput script = drive();
  while (world.tick() < ticks) {
    const int steps = pause.stepsToRun(clock.advance(frameSeconds));
    for (int i = 0; i < steps && world.tick() < ticks; ++i) {
      world.step(script.commandFor(world.tick()));
    }
  }
}

} // namespace

TEST_CASE("The same run gives the same world at any frame rate") {
  // A slow 30 Hz display, a 60 Hz one and a fast 144 Hz one run different
  // numbers of steps per frame, but the same ticks with the same commands.
  const Scenario scenario = rubblesim::loadScenario(kDoorway);
  World at30 = rubblesim::buildScene(scenario).world;
  World at60 = rubblesim::buildScene(scenario).world;
  World at144 = rubblesim::buildScene(scenario).world;

  runFrames(at30, 1.0 / 30.0, 300);
  runFrames(at60, 1.0 / 60.0, 300);
  runFrames(at144, 1.0 / 144.0, 300);

  CHECK(at30.tick() == 300);
  CHECK(sameObjects(at30, at60));
  CHECK(sameObjects(at60, at144));
}

TEST_CASE("The keyboard-style script drives the doorway's pusher") {
  const Scenario scenario = rubblesim::loadScenario(kDoorway);
  World world = rubblesim::buildScene(scenario).world;
  REQUIRE(world.pusher().has_value());
  const glm::vec3 start =
      world.objects()[world.pusher()->objectId].transform.position;

  runFrames(world, 1.0 / 60.0, 300);

  // 90 ticks forward then 110 right, at 2 m/s, then stopped.
  const glm::vec3 end =
      world.objects()[world.pusher()->objectId].transform.position;
  CHECK(end.z - start.z == doctest::Approx(-1.5F).epsilon(1e-3));
  CHECK(end.x - start.x == doctest::Approx(110.0F / 60.0F).epsilon(1e-3));
}

TEST_CASE("Reset restores the exact starting state") {
  const Scenario scenario = rubblesim::loadScenario(kDoorway);
  const World start = rubblesim::buildScene(scenario).world;
  World world = start;
  runFrames(world, 1.0 / 60.0, 500);
  REQUIRE_FALSE(sameObjects(world, start));

  // What the app's Reset does: rebuild from the scenario.
  world = rubblesim::buildScene(scenario).world;

  CHECK(world.tick() == 0);
  CHECK(sameObjects(world, start));
}

TEST_CASE("Pausing in the middle doesn't change where a run ends up") {
  const Scenario scenario = rubblesim::loadScenario(kDoorway);
  World straight = rubblesim::buildScene(scenario).world;
  runFrames(straight, 1.0 / 60.0, 240);

  // The same ticks, but paused for a second after tick 100 and single-stepped
  // through ticks 100 to 103.
  World paused = rubblesim::buildScene(scenario).world;
  FixedStepClock clock(paused.timestepSeconds());
  PauseControl pause;
  ScriptedInput script = drive();
  int frame = 0;
  while (paused.tick() < 240) {
    if (paused.tick() >= 100 && frame < 1000 && !pause.isPaused()) {
      pause.togglePause();
      frame = 1000;
    }
    if (pause.isPaused()) {
      ++frame;
      if (frame <= 1003) {
        pause.requestSingleStep();
      } else if (frame >= 1060) {
        pause.togglePause();
      }
    }
    const int steps = pause.stepsToRun(clock.advance(1.0 / 60.0));
    for (int i = 0; i < steps && paused.tick() < 240; ++i) {
      paused.step(script.commandFor(paused.tick()));
    }
  }

  CHECK(sameObjects(straight, paused));
}

TEST_CASE("Every setting in the doorway file is read") {
  const Scenario scenario = rubblesim::loadScenario(kDoorway);

  CHECK(scenario.stepsPerSecond == 120);
  CHECK(scenario.gravity.y == doctest::Approx(-9.81F));
  CHECK(scenario.linearDamping == doctest::Approx(0.05F));
  CHECK(scenario.angularDamping == doctest::Approx(0.05F));
  CHECK(scenario.cellSize == doctest::Approx(1.0F));
  CHECK(scenario.arena.wallThickness == doctest::Approx(0.2F));
  CHECK(scenario.pusher->maxSpeed == doctest::Approx(2.0F));
  CHECK(scenario.objects.size() == 8);
  CHECK(scenario.objects[0].isStatic);
  CHECK(scenario.generate[0].kind == "crate");
  CHECK(scenario.cameras[1].name == "doorway");
  CHECK(scenario.outputDirectory == "out/blocked_doorway");
}

TEST_CASE("Every kind of generated object is the same for the same seed") {
  Scenario scenario;
  scenario.seed = 2026;
  for (const char *kind :
       {"box", "plank", "pipe", "rubble", "crate", "barrier"}) {
    rubblesim::GenerationRule rule;
    rule.kind = kind;
    rule.count = 3;
    rule.areaMin = {-4.5F, -4.5F};
    rule.areaMax = {4.5F, 4.5F};
    scenario.generate.push_back(rule);
  }
  const rubblesim::Scene first = rubblesim::buildScene(scenario);
  const rubblesim::Scene second = rubblesim::buildScene(scenario);

  CHECK(first.warnings.empty());
  CHECK(first.world.objects().size() == 5 + 18);
  CHECK(sameObjects(first.world, second.world));
}
