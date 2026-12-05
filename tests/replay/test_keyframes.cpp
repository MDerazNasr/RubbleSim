#include "rubblesim/replay/Keyframes.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

using rubblesim::KeyframeStore;
using rubblesim::World;

namespace {

// The doorway on the chosen engine, and a drive into the rubble.
World doorway(rubblesim::PhysicsEngine engine) {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  scenario.engine = engine;
  return rubblesim::buildScene(scenario).world;
}

rubblesim::InputCommand driveAt(std::uint64_t tick) {
  return {tick < 200 ? glm::vec2{0.0F, -1.0F} : glm::vec2{0.7F, -0.7F}};
}

void stepTo(World &world, std::uint64_t tick) {
  while (world.tick() < tick) {
    world.step(driveAt(world.tick()));
  }
}

} // namespace

TEST_CASE("Keyframes are kept every interval ticks, tick 0 included") {
  World world = doorway(rubblesim::PhysicsEngine::Box);
  KeyframeStore keyframes(120);
  CHECK(keyframes.interval() == 120);
  CHECK(keyframes.capture(world));       // tick 0
  CHECK_FALSE(keyframes.capture(world)); // not twice
  std::vector<std::uint64_t> kept;
  while (world.tick() < 400) {
    world.step(driveAt(world.tick()));
    if (keyframes.capture(world)) {
      kept.push_back(world.tick());
    }
  }
  CHECK(kept == std::vector<std::uint64_t>{120, 240, 360});
  CHECK(keyframes.count() == 4);
  keyframes.clear();
  CHECK(keyframes.count() == 0);

  CHECK_THROWS_AS(KeyframeStore(0), std::invalid_argument);
}

TEST_CASE("The nearest keyframe at or before a tick is found") {
  World world = doorway(rubblesim::PhysicsEngine::Box);
  KeyframeStore keyframes(100);
  CHECK(keyframes.latestAtOrBefore(50) == nullptr); // nothing kept yet
  keyframes.capture(world);
  while (world.tick() < 350) {
    world.step(driveAt(world.tick()));
    keyframes.capture(world);
  }
  const auto tickOf = [&](std::uint64_t tick) {
    const World *found = keyframes.latestAtOrBefore(tick);
    REQUIRE(found != nullptr);
    return found->tick();
  };
  CHECK(tickOf(0) == 0);
  CHECK(tickOf(99) == 0);
  CHECK(tickOf(100) == 100); // exactly on one
  CHECK(tickOf(101) == 100);
  CHECK(tickOf(299) == 200);
  CHECK(tickOf(5000) == 300); // after the last
}

TEST_CASE("A keyframe is a copy: the world going on doesn't change it") {
  World world = doorway(rubblesim::PhysicsEngine::Box);
  stepTo(world, 120);
  KeyframeStore keyframes(120);
  REQUIRE(keyframes.capture(world));
  const std::uint64_t atCapture = rubblesim::hashState(world.state());
  stepTo(world, 300);
  const World *kept = keyframes.latestAtOrBefore(300);
  REQUIRE(kept != nullptr);
  CHECK(kept->tick() == 120);
  CHECK(rubblesim::hashState(kept->state()) == atCapture);
}

TEST_CASE("Going on from a keyframe gives exactly the straight run") {
  // The point of a keyframe: restoring it and simulating forwards lands on
  // the very same state as never having stopped. On both engines.
  for (const auto engine :
       {rubblesim::PhysicsEngine::Box, rubblesim::PhysicsEngine::Mujoco}) {
    CAPTURE(static_cast<int>(engine));
    World straight = doorway(engine);
    KeyframeStore keyframes(120);
    keyframes.capture(straight);
    while (straight.tick() < 400) {
      straight.step(driveAt(straight.tick()));
      keyframes.capture(straight);
    }

    // Jump to tick 310: from the keyframe at 240, 70 ticks forwards.
    const World *from = keyframes.latestAtOrBefore(310);
    REQUIRE(from != nullptr);
    CHECK(from->tick() == 240);
    World resumed = *from; // a copy: the keyframe stays for the next jump
    stepTo(resumed, 400);
    CHECK(rubblesim::hashState(resumed.state()) ==
          rubblesim::hashState(straight.state()));
  }
}

TEST_CASE("Why a keyframe is a whole World: MuJoCo keeps state of its own") {
  // Restoring only the WorldState into a MuJoCo world that has run on
  // elsewhere loses MuJoCo's own data (its warm start), so the run drifts.
  World straight = doorway(rubblesim::PhysicsEngine::Mujoco);
  stepTo(straight, 240);
  const rubblesim::WorldState saved = straight.state();
  World other = straight; // a world whose engine has been elsewhere
  stepTo(other, 300);
  other.restore(saved); // the objects are back at tick 240; mjData isn't
  stepTo(straight, 400);
  stepTo(other, 400);
  CHECK(rubblesim::hashState(other.state()) !=
        rubblesim::hashState(straight.state()));

  // The box engine keeps nothing between steps (its grid is scratch space),
  // so for it the WorldState alone would do.
  World box = doorway(rubblesim::PhysicsEngine::Box);
  stepTo(box, 240);
  const rubblesim::WorldState boxSaved = box.state();
  World boxOther = box;
  stepTo(boxOther, 300);
  boxOther.restore(boxSaved);
  stepTo(box, 400);
  stepTo(boxOther, 400);
  CHECK(rubblesim::hashState(boxOther.state()) ==
        rubblesim::hashState(box.state()));
}
