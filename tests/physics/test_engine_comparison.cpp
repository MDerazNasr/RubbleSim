// P4.11: the same box scene through both engines. Both must bring the tower
// down and settle; they differ in how (docs/study/lessons/P4.11): the box
// engine's crates can't tip, so they drop straight and can land on each other
// again; MuJoCo's tumble and all end on the floor.
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <string>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsEngine;
using rubblesim::World;

namespace {

constexpr int kTicksPerSecond = 120;

// The first three legs of the app's demo drive (src/app/DemoScene.cpp):
// forward 0.5 s, right 0.75 s, forward 0.75 s, then stop. (The demo goes on
// back and left into a corner; MuJoCo's motor-driven blade keeps pressing
// there and stirs the crates again, so settling would time the drive.)
InputCommand demoDrive(int tick) {
  InputCommand command;
  command.pusherMove = tick < 60    ? glm::vec2(0.0F, -1.0F)
                       : tick < 150 ? glm::vec2(1.0F, 0.0F)
                       : tick < 240 ? glm::vec2(0.0F, -1.0F)
                                    : glm::vec2(0.0F, 0.0F);
  return command;
}

struct Outcome {
  float settledSeconds = -1.0F; // from the first hit; -1 if never
  float pileTop = 0.0F;         // the highest crate top at the end
  float bottomMoved = 0.0F;     // how far the bottom crate went, sideways
  bool insideArena = true;
};

Outcome runStack(PhysicsEngine engine) {
  rubblesim::Scenario scenario = rubblesim::loadScenario(
      std::string(RUBBLESIM_CONFIG_DIR "/") + "stack_test.json");
  scenario.engine = engine;
  World world = rubblesim::buildScene(scenario).world;
  const std::uint32_t pusher = world.state().pusher->objectId;
  std::vector<glm::vec3> start;
  for (const Object &object : world.objects()) {
    start.push_back(object.transform.position);
  }
  int firstHit = -1;
  int settled = -1;
  for (int tick = 0; tick < 15 * kTicksPerSecond; ++tick) {
    world.step(demoDrive(tick));
    for (const rubblesim::ContactRecord &record : world.contactRecords()) {
      if (firstHit < 0 && (record.first == pusher || record.second == pusher)) {
        firstHit = tick;
      }
    }
    bool allAsleep = true;
    for (const Object &object : world.objects()) {
      allAsleep = allAsleep &&
                  (object.isStatic || object.isKinematic || object.isSleeping);
    }
    if (firstHit >= 0 && allAsleep && settled < 0) {
      settled = tick;
    } else if (!allAsleep) {
      settled = -1;
    }
  }
  Outcome outcome;
  if (settled >= 0) {
    outcome.settledSeconds =
        static_cast<float>(settled - firstHit) / kTicksPerSecond;
  }
  bool bottom = true; // the first loose object is the bottom crate
  for (const Object &object : world.objects()) {
    if (object.isStatic || object.isKinematic) {
      continue;
    }
    outcome.pileTop = std::max(outcome.pileTop, object.bounds.max.y);
    const glm::vec3 position = object.transform.position;
    outcome.insideArena = outcome.insideArena && std::abs(position.x) < 3.0F &&
                          std::abs(position.z) < 3.0F && position.y > 0.0F;
    if (bottom) {
      glm::vec3 moved = position - start[object.id];
      moved.y = 0.0F;
      outcome.bottomMoved = glm::length(moved);
      bottom = false;
    }
  }
  return outcome;
}

} // namespace

TEST_CASE("Both engines knock the tower down and settle") {
  for (const PhysicsEngine engine :
       {PhysicsEngine::Box, PhysicsEngine::Mujoco}) {
    const std::string name = engine == PhysicsEngine::Box ? "box" : "mujoco";
    CAPTURE(name);
    const Outcome outcome = runStack(engine);
    CHECK(outcome.bottomMoved > 0.6F);    // knocked out from under the rest
    CHECK(outcome.pileTop < 3.0F - 0.5F); // the 3 m tower is lower
    CHECK(outcome.insideArena);
    // Settled, and within 6 s of the hit.
    REQUIRE(outcome.settledSeconds >= 0.0F);
    CHECK(outcome.settledSeconds < 6.0F);
  }
}

// The difference that matters: without rotation the box engine's crates drop
// straight down and land on each other again; MuJoCo's tip and tumble, and
// end up one crate high.
TEST_CASE("Only MuJoCo's crates tumble all the way down") {
  CHECK(runStack(PhysicsEngine::Box).pileTop > 1.2F + 0.5F);
  CHECK(runStack(PhysicsEngine::Mujoco).pileTop ==
        doctest::Approx(0.6F).epsilon(0.05));
}
