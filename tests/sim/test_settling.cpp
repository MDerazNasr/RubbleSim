// P7.12: timing a chain reaction until everything settles.
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/Settling.h"

#include <doctest/doctest.h>

#include <vector>

using rubblesim::Object;
using rubblesim::SettleTimer;

namespace {

// Four objects: two free crates, a wall and the pusher.
std::vector<Object> scene() {
  std::vector<Object> objects(4);
  for (std::uint32_t i = 0; i < objects.size(); ++i) {
    objects[i].id = i;
    objects[i].transform.position = {static_cast<float>(i), 0.25F, 0.0F};
  }
  objects[2].isStatic = true;
  objects[3].isKinematic = true;
  return objects;
}

// Records the objects every 0.1 s from `from` to `to` seconds (inclusive).
void hold(SettleTimer &timer, const std::vector<Object> &objects, double from,
          double to) {
  for (double t = from; t <= to + 1e-9; t += 0.1) {
    timer.record(objects, t);
  }
}

} // namespace

TEST_CASE("Moving means a free object faster than the speed or turn limit") {
  std::vector<Object> objects = scene();
  CHECK_FALSE(rubblesim::isMoving(objects[0]));
  objects[0].velocity = {0.04F, 0.0F, 0.0F}; // under 5 cm/s: jitter
  CHECK_FALSE(rubblesim::isMoving(objects[0]));
  objects[0].velocity = {0.0F, -0.06F, 0.0F};
  CHECK(rubblesim::isMoving(objects[0]));
  objects[1].angularVelocity = {0.0F, 0.0F, 0.6F}; // tipping over in place
  CHECK(rubblesim::isMoving(objects[1]));
  objects[2].velocity = {5.0F, 0.0F, 0.0F}; // static: never counts
  objects[3].velocity = {2.0F, 0.0F, 0.0F}; // the pusher: never counts
  CHECK_FALSE(rubblesim::isMoving(objects[2]));
  CHECK_FALSE(rubblesim::isMoving(objects[3]));
}

TEST_CASE("Settling: from the first motion to the last, after a quiet hold") {
  std::vector<Object> objects = scene();
  SettleTimer timer;
  objects[3].velocity = {2.0F, 0.0F, 0.0F}; // the pusher driving: not counted
  hold(timer, objects, 0.0, 0.9);
  CHECK_FALSE(timer.startSeconds());
  CHECK_FALSE(timer.settled());
  CHECK(timer.describe() == "settling   nothing has moved yet (0.90 s)");
  CHECK(timer.freeCount() == 2);

  objects[0].velocity = {1.0F, 0.0F, 0.0F}; // hit at 1.0 s
  objects[0].transform.position.x += 0.5F;  // and knocked 0.5 m
  hold(timer, objects, 1.0, 2.0);
  objects[0].velocity = {};
  hold(timer, objects, 2.1, 2.4); // quiet for 0.4 s: not yet settled
  REQUIRE(timer.startSeconds());
  CHECK(*timer.startSeconds() == doctest::Approx(1.0));
  CHECK(*timer.lastMotionSeconds() == doctest::Approx(2.0));
  CHECK_FALSE(timer.settled());
  CHECK(timer.describe() == "settling   moved at 1.00 s, still moving at "
                            "2.40 s; 1 of 2 objects moved so far");

  // A crate that paused on an edge tips over at 2.45 s: still the same
  // chain reaction.
  objects[1].angularVelocity = {0.0F, 0.0F, 2.0F};
  timer.record(objects, 2.45);
  objects[1].angularVelocity = {};
  timer.record(objects, 2.9);
  CHECK_FALSE(timer.settled()); // quiet only 0.45 s
  timer.record(objects, 2.95);  // quiet 0.5 s: settled
  CHECK(timer.settled());
  CHECK(timer.settlingSeconds() == doctest::Approx(1.45));
  CHECK(timer.movedCount() == 1); // it tipped but stayed put
  CHECK(timer.describe() == "settling   moved at 1.00 s, settled 1.45 s "
                            "later (at 2.45 s); 1 of 2 objects moved");

  timer.reset();
  timer.record(objects, 3.1); // a new start: where they are now
  CHECK_FALSE(timer.startSeconds());
  CHECK(timer.movedCount() == 0);
}

TEST_CASE("The stack collapse: one push, a chain reaction, then still") {
  const rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/stack_collapse.json");
  REQUIRE_FALSE(scenario.drive.empty());
  rubblesim::Scene scene = rubblesim::buildScene(scenario);
  rubblesim::ScriptedInput drive(
      rubblesim::driveKeys(scenario.drive, scenario.stepsPerSecond));
  SettleTimer timer;
  timer.record(scene.world.objects(), 0.0);
  // 10 s: the push, the dominoes, the towers, and time to be sure.
  for (int i = 0; i < 1200; ++i) {
    scene.world.step(drive.commandFor(scene.world.tick()));
    timer.record(scene.world.objects(), scene.world.frame().timeSeconds);
  }
  CAPTURE(timer.describe());
  REQUIRE(timer.startSeconds());
  // Still until the blade reaches the first domino (about 1 m at 0.6 m/s).
  CHECK(*timer.startSeconds() > 1.3);
  CHECK(*timer.startSeconds() < 1.9);
  CHECK(timer.settled());
  // A chain reaction takes seconds, not a moment.
  CHECK(timer.settlingSeconds() > 2.0);
  CHECK(timer.settlingSeconds() < 8.0);
  // All eight dominoes and all ten crates of the two towers moved.
  CHECK(timer.freeCount() == 18);
  CHECK(timer.movedCount() == 18);
}
