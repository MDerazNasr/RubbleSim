#include "rubblesim/replay/Determinism.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <vector>

using rubblesim::compareRuns;
using rubblesim::DeterminismReport;
using rubblesim::firstDifference;
using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::World;
using rubblesim::WorldState;

namespace {

// A falling crate landing on another, beside a third: contacts and sleep.
World smallPile(float topMass = 1.0F) {
  World world;
  Object crate;
  crate.transform.scale = glm::vec3(0.5F);
  crate.transform.position = {0.0F, 0.25F, 0.0F};
  world.addObject(crate);
  crate.transform.position = {0.6F, 0.25F, 0.0F};
  world.addObject(crate);
  crate.transform.position = {0.1F, 1.5F, 0.0F};
  crate.mass = topMass;
  world.addObject(crate);
  return world;
}

std::vector<InputCommand> idle(std::size_t ticks) {
  return std::vector<InputCommand>(ticks);
}

float oneStepUp(float value) {
  return std::nextafter(value, std::numeric_limits<float>::infinity());
}

} // namespace

TEST_CASE("The same world run twice never diverges") {
  const DeterminismReport report =
      compareRuns(smallPile(), smallPile(), idle(240));
  CHECK_FALSE(report.divergence.has_value());
  CHECK(report.ticksCompared == 241); // before the first step, then each step
  World alone = smallPile();
  for (int i = 0; i < 240; ++i) {
    alone.step({});
  }
  CHECK(report.finalHash == rubblesim::hashState(alone.state()));
}

TEST_CASE("A difference at the start is found before the first step") {
  World nudged = smallPile();
  WorldState state = nudged.state();
  state.objects[2].velocity.x = 1e-7F;
  nudged.restore(state);

  const DeterminismReport report = compareRuns(smallPile(), nudged, idle(100));
  REQUIRE(report.divergence.has_value());
  CHECK(report.divergence->tick == 0);
  CHECK(report.ticksCompared == 1);
  REQUIRE(report.divergence->objectId.has_value());
  CHECK(*report.divergence->objectId == 2);
  CHECK(report.divergence->detail.find("object 2 velocity") == 0);
}

TEST_CASE("A hidden difference shows up on the tick it first matters") {
  // The top crate is heavier in one world. Mass isn't state, so the two
  // match while it falls, and part when it lands.
  const DeterminismReport report =
      compareRuns(smallPile(1.0F), smallPile(5.0F), idle(240));
  REQUIRE(report.divergence.has_value());
  CHECK(report.divergence->tick > 10);  // after a while in free fall
  CHECK(report.divergence->tick < 120); // but as soon as it lands
  CHECK(report.ticksCompared == report.divergence->tick + 1);
  // It lands on crate 0, which the heavier crate pushes harder.
  REQUIRE(report.divergence->objectId.has_value());
  CHECK(
      (*report.divergence->objectId == 0 || *report.divergence->objectId == 2));
}

TEST_CASE("Different commands diverge on the tick they differ") {
  World first;
  Object blade;
  blade.transform.position = {0.0F, 0.25F, 0.0F};
  blade.transform.scale = {0.2F, 0.5F, 1.0F};
  first.addObject(blade);
  first.setPusher(0, 2.0F);
  World second = first;

  // compareRuns gives both the same commands; drive one by hand instead, so
  // the command differs at tick 5.
  for (int i = 0; i < 5; ++i) {
    first.step({});
    second.step({});
  }
  first.step({{1.0F, 0.0F}});
  second.step({});
  const auto divergence = firstDifference(first.state(), second.state());
  REQUIRE(divergence.has_value());
  CHECK(divergence->tick == 6);
  CHECK(divergence->detail.find("last command") == 0);
  CHECK_FALSE(divergence->objectId.has_value());
}

TEST_CASE("The first difference is the lowest field in hash order") {
  const WorldState base = smallPile().state();
  CHECK_FALSE(firstDifference(base, base).has_value());

  WorldState other = base;
  other.objects[1].transform.position.y =
      oneStepUp(other.objects[1].transform.position.y);
  other.objects[2].isSleeping = true;
  const auto divergence = firstDifference(base, other);
  REQUIRE(divergence.has_value());
  CHECK(*divergence->objectId == 1); // object 1 before object 2
  // Both values are shown, with enough digits to tell them apart.
  CHECK(divergence->detail == "object 1 position: (0.600000024, 0.25, 0) vs "
                              "(0.600000024, 0.25000003, 0)");

  WorldState sleepy = base;
  sleepy.objects[2].isSleeping = true;
  CHECK(firstDifference(base, sleepy)->detail ==
        "object 2 sleeping: false vs true");

  WorldState later = base;
  ++later.tick;
  CHECK(firstDifference(base, later)->detail == "tick: 0 vs 1");

  // Mass isn't state: not a difference.
  WorldState heavier = base;
  heavier.objects[0].mass = 9.0F;
  CHECK_FALSE(firstDifference(base, heavier).has_value());
}

TEST_CASE("A scenario built twice runs identically, on both engines") {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  // A drive into the rubble and a turn, so the pusher's contacts are in it.
  std::vector<InputCommand> commands(360);
  for (std::size_t i = 0; i < commands.size(); ++i) {
    commands[i].pusherMove =
        i < 200 ? glm::vec2{0.0F, -1.0F} : glm::vec2{0.7F, -0.7F};
  }
  for (const auto engine :
       {rubblesim::PhysicsEngine::Box, rubblesim::PhysicsEngine::Mujoco}) {
    CAPTURE(static_cast<int>(engine));
    scenario.engine = engine;
    const DeterminismReport report =
        compareRuns(rubblesim::buildScene(scenario).world,
                    rubblesim::buildScene(scenario).world, commands);
    CHECK_FALSE(report.divergence.has_value());
    CHECK(report.ticksCompared == 361);
  }
}
