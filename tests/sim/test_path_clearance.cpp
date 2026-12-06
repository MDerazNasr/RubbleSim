// P7.11: a path to clear, a scenario's drive, and the doorway cleared.
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using rubblesim::OccupancyGrid;
using rubblesim::PathClearance;

namespace {

// A box standing on the floor at (x, z), `size` metres square.
rubblesim::Object crate(std::uint32_t id, float x, float z, float size,
                        bool isStatic = false) {
  rubblesim::Object object;
  object.id = id;
  object.isStatic = isStatic;
  object.transform.position = {x, 0.25F, z};
  object.transform.scale = {size, 0.5F, size};
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

const std::string kBase = R"({"name": "P", "seed": 1,
  "arena": {"width": 6, "depth": 6}, "objects": [])";

rubblesim::Scenario parse(const std::string &extra) {
  return rubblesim::parseScenario(kBase + extra + "}", "p.json");
}

// Runs a scenario's own drive for `ticks` and says how clear its path is.
PathClearance runDrive(const rubblesim::Scenario &scenario, int ticks) {
  rubblesim::Scene scene = rubblesim::buildScene(scenario);
  const glm::vec2 half{scenario.arena.width / 2.0F,
                       scenario.arena.depth / 2.0F};
  OccupancyGrid grid(-half, half, 0.1F);
  const auto pusher = scene.world.frame().pusherId;
  grid.update(scene.world.objects(), pusher);
  rubblesim::ScriptedInput drive(
      rubblesim::driveKeys(scenario.drive, scenario.stepsPerSecond));
  for (int i = 0; i < ticks; ++i) {
    scene.world.step(drive.commandFor(scene.world.tick()));
  }
  grid.update(scene.world.objects(), pusher);
  return grid.clearance(scenario.path->min, scenario.path->max);
}

} // namespace

TEST_CASE("A path's clearance: blocked at the start, blocked now, cleared") {
  // 1 m cells over 6 x 6 m; the path is the middle column, x 0..1, z -3..3:
  // 6 cells.
  OccupancyGrid grid({-3.0F, -3.0F}, {3.0F, 3.0F}, 1.0F);
  std::vector<rubblesim::Object> objects{
      crate(0, 0.5F, -2.5F, 0.9F),      // in the path: will move away
      crate(1, 0.5F, 0.5F, 0.9F),       // in the path: stays
      crate(2, 0.5F, 2.5F, 0.9F, true), // a wall in the path
      crate(3, -2.5F, -2.5F, 0.9F),     // outside the path
      crate(4, 0.5F, 1.5F, 0.9F)};      // the robot, in the path
  grid.update(objects, 4U);
  const glm::vec2 min{0.0F, -3.0F};
  const glm::vec2 max{1.0F, 3.0F};
  PathClearance start = grid.clearance(min, max);
  CHECK(start.cells == 6);
  CHECK(start.blockedAtStart == 3); // the robot doesn't block
  CHECK(start.blockedNow == 3);
  CHECK(start.cleared == 0);
  CHECK(start.freePercent() == doctest::Approx(50.0));
  CHECK(start.clearedPercent() == doctest::Approx(0.0));

  objects[0] = crate(0, -1.5F, -2.5F, 0.9F); // pushed out of the path
  grid.update(objects, 4U);
  const PathClearance now = grid.clearance(min, max);
  CHECK(now.blockedAtStart == 3);
  CHECK(now.blockedNow == 2);
  CHECK(now.cleared == 1);
  CHECK(now.freePercent() == doctest::Approx(100.0 * 4 / 6));
  CHECK(now.freeAtStartPercent() == doctest::Approx(50.0));
  CHECK(now.clearedPercent() == doctest::Approx(100.0 / 3));

  // Nothing blocked at the start: all of nothing is cleared.
  const PathClearance empty = grid.clearance({-3.0F, 2.0F}, {-2.0F, 3.0F});
  CHECK(empty.cells == 1);
  CHECK(empty.clearedPercent() == 100.0);

  CHECK(rubblesim::describeClearance("Middle", now) ==
        "path       Middle: 66.7% free (was 50.0%), cleared 1 of 3 blocked "
        "cells (33.3%)");
}

TEST_CASE("A scenario's path and drive are read and checked") {
  const rubblesim::Scenario scenario = parse(R"(,
    "path": {"name": "Gap", "min": [-0.5, -1], "max": [0.5, 2]},
    "drive": [{"at": 0, "move": [0, -1]}, {"at": 1.5, "move": [0.6, -0.8]},
              {"at": 1.5, "move": [0, 0]}])");
  REQUIRE(scenario.path);
  CHECK(scenario.path->name == "Gap");
  CHECK(scenario.path->min == glm::vec2(-0.5F, -1.0F));
  CHECK(scenario.path->max == glm::vec2(0.5F, 2.0F));
  REQUIRE(scenario.drive.size() == 3);
  CHECK(scenario.drive[1].seconds == 1.5F);
  CHECK(scenario.drive[1].move == glm::vec2(0.6F, -0.8F));

  CHECK_FALSE(parse("").path);
  CHECK(parse("").drive.empty());
  using doctest::Contains;
  CHECK_THROWS_WITH(parse(R"(, "path": {"min": [1, 0], "max": [0, 1]})"),
                    Contains("min must be below max"));
  CHECK_THROWS_WITH(parse(R"(, "path": {"min": [0, 0]})"),
                    Contains("needs \"min\" and \"max\""));
  CHECK_THROWS_WITH(
      parse(
          R"(, "drive": [{"at": 2, "move": [0, 1]}, {"at": 1, "move": [0, 1]}])"),
      Contains("/drive/1/at: steps must be in time order"));
  CHECK_THROWS_WITH(parse(R"(, "drive": [{"at": 0, "move": [1, 1]}])"),
                    Contains("/drive/0/move"));
  CHECK_THROWS_WITH(parse(R"(, "drive": [{"move": [0, 1]}])"),
                    Contains("needs \"at\""));
  CHECK_THROWS_WITH(
      parse(R"(, "drive": [{"at": 0, "move": [0, 1], "speed": 2}])"),
      Contains("speed"));
}

TEST_CASE("A drive becomes timed keys, rounded to the nearest tick") {
  const std::vector<rubblesim::DriveStep> steps{
      {0.0F, {0.0F, -1.0F}}, {1.2F, {0.0F, 1.0F}}, {1.204F, {1.0F, 0.0F}}};
  const auto keys = rubblesim::driveKeys(steps, 120);
  REQUIRE(keys.size() == 3);
  CHECK(keys[0].tick == 0);
  CHECK(keys[1].tick == 144);
  CHECK(keys[2].tick == 144); // 144.48 rounds down
  CHECK(keys[2].command.pusherMove == glm::vec2(1.0F, 0.0F));
  CHECK(rubblesim::driveKeys(steps, 60)[1].tick == 72);
  rubblesim::ScriptedInput input(keys);
  CHECK(input.commandFor(143).pusherMove == glm::vec2(0.0F, -1.0F));
  CHECK(input.commandFor(144).pusherMove == glm::vec2(1.0F, 0.0F));
}

TEST_CASE("The blocked doorway: its drive clears the passage") {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  REQUIRE(scenario.path);
  REQUIRE_FALSE(scenario.drive.empty());

  const PathClearance before = runDrive(scenario, 0);
  CHECK(before.cleared == 0);
  CHECK(before.freePercent() < 70.0); // the doorway starts well blocked

  // 7.5 s: every step of the drive, then a second at rest.
  const PathClearance after = runDrive(scenario, 900);
  CAPTURE(rubblesim::describeClearance("doorway", after));
  CHECK(after.freePercent() > 95.0);
  CHECK(after.clearedPercent() > 95.0);

  // Driving straight in only, the pile jams against the walls: why the drive
  // backs off and pushes in at angles.
  scenario.drive = {{0.0F, {0.0F, -1.0F}}};
  const PathClearance straight = runDrive(scenario, 900);
  CAPTURE(rubblesim::describeClearance("straight", straight));
  CHECK(straight.freePercent() < 80.0);
}

TEST_CASE("A scripted run's length: run_seconds in ticks") {
  CHECK_FALSE(rubblesim::runTicks(parse("")));
  const rubblesim::Scenario scenario = parse(R"(, "run_seconds": 7.5)");
  REQUIRE(scenario.runSeconds);
  CHECK(rubblesim::runTicks(scenario) == 900U);
  rubblesim::Scenario slower = scenario;
  slower.stepsPerSecond = 60;
  CHECK(rubblesim::runTicks(slower) == 450U);
  slower.runSeconds = 2.6F; // 155.99999 at 60 a second: rounds to 156
  CHECK(rubblesim::runTicks(slower) == 156U);
  CHECK_THROWS_WITH(parse(R"(, "run_seconds": 0)"),
                    doctest::Contains("/run_seconds"));
  CHECK_THROWS_WITH(parse(R"(, "run_seconds": "long")"),
                    doctest::Contains("/run_seconds"));
}

TEST_CASE("A scripted run can be taken over, for good") {
  // The script drives north; the "keyboard" is silent until tick 5, presses
  // east for two ticks, then lets go.
  std::vector<rubblesim::ScriptKey> script(1);
  script[0].command.pusherMove = {0.0F, -1.0F};
  std::vector<rubblesim::ScriptKey> keys(3);
  keys[1].tick = 5;
  keys[1].command.pusherMove = {1.0F, 0.0F};
  keys[2].tick = 7; // let go: an empty command
  rubblesim::TakeoverInput input(
      std::make_unique<rubblesim::ScriptedInput>(script),
      std::make_unique<rubblesim::ScriptedInput>(keys));
  for (std::uint64_t tick = 0; tick < 5; ++tick) {
    CHECK(input.commandFor(tick).pusherMove == glm::vec2(0.0F, -1.0F));
  }
  CHECK_FALSE(input.takenOverAt());
  CHECK(input.commandFor(5).pusherMove == glm::vec2(1.0F, 0.0F));
  REQUIRE(input.takenOverAt());
  CHECK(*input.takenOverAt() == 5U);
  CHECK(input.commandFor(6).pusherMove == glm::vec2(1.0F, 0.0F));
  // Letting go stops the robot; the script doesn't come back.
  CHECK(input.commandFor(7).pusherMove == glm::vec2(0.0F, 0.0F));
  CHECK(input.commandFor(100).pusherMove == glm::vec2(0.0F, 0.0F));
  CHECK(*input.takenOverAt() == 5U);
}
