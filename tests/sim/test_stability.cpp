// P3.14: Phase 3's "done when" as tests. A stack stands still until hit, a
// pushed scene comes to rest without jitter, and nothing ever leaves the arena.
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>
#include <string>
#include <vector>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::World;

namespace {

constexpr int kTicksPerSecond = 120;

// Moved by physics: not a wall or the floor, not the pusher.
bool isLoose(const Object &object) {
  return !object.isStatic && !object.isKinematic;
}

bool allAsleep(const World &world) {
  for (const Object &object : world.objects()) {
    if (isLoose(object) && !object.isSleeping) {
      return false;
    }
  }
  return true;
}

InputCommand move(float x, float z) {
  InputCommand command;
  command.pusherMove = {x, z};
  return command;
}

// A stack of `masses.size()` crates of side `size` at the origin, bottom
// first.
World stack(const std::vector<float> &masses, float size = 1.0F) {
  World world;
  for (std::size_t i = 0; i < masses.size(); ++i) {
    Object box;
    box.transform.position = {0.0F, size * (0.5F + static_cast<float>(i)),
                              0.0F};
    box.transform.scale = glm::vec3(size);
    box.mass = masses[i];
    world.addObject(box);
  }
  return world;
}

rubblesim::Scenario scenario(const std::string &file, std::uint64_t seed) {
  rubblesim::Scenario loaded =
      rubblesim::loadScenario(std::string(RUBBLESIM_CONFIG_DIR "/") + file);
  loaded.seed = seed;
  return loaded;
}

} // namespace

TEST_CASE("A 5-box stack stands still for 10 s, without jitter") {
  // Equal crates, and crates getting heavier upwards to 10 times the bottom
  // one: sequential impulses get softer as mass ratios grow (100:1 sinks 3 cm
  // and jitters before it sleeps, see the P3.14 lesson), and engines advise
  // keeping them under about 10:1.
  for (const std::vector<float> &masses :
       {std::vector<float>{20.0F, 20.0F, 20.0F, 20.0F, 20.0F},
        std::vector<float>{10.0F, 18.0F, 32.0F, 56.0F, 100.0F}}) {
    World world = stack(masses);
    float fastest = 0.0F; // after the first second of settling
    for (int tick = 0; tick < 10 * kTicksPerSecond; ++tick) {
      world.step({});
      if (tick >= kTicksPerSecond) {
        for (const Object &box : world.objects()) {
          fastest = std::max(fastest, glm::length(box.velocity));
        }
      }
    }
    CAPTURE(masses.back());
    CHECK(fastest < 0.01F); // still: no visible jitter
    CHECK(allAsleep(world));
    for (std::size_t i = 0; i < masses.size(); ++i) {
      const glm::vec3 position = world.objects()[i].transform.position;
      CHECK(position.x == 0.0F); // not a hair of sideways drift
      CHECK(position.z == 0.0F);
      // Each contact below may settle into its 5 mm slop (plus 1 mm).
      CHECK(position.y >= 0.5F + static_cast<float>(i) * (1.0F - 0.006F));
    }
  }
}

TEST_CASE("A stack stands still until hit, then comes down") {
  // 0.6 m crates, as in configs/stack_test.json. Hit at 2 m/s, the bottom
  // crate slides v^2 / (2 mu g) = 0.41 m out from under the next one before
  // friction drags it along: more than half a crate, so the crates above drop.
  // Without rotation they drop straight down and can land on each other again,
  // so "comes down" means the top is lower and the bottom crate is gone from
  // under it. (1 m crates ride along as a leaning tower instead.)
  World world = stack({20.0F, 20.0F, 20.0F, 20.0F, 20.0F}, 0.6F);
  for (int tick = 0; tick < 3 * kTicksPerSecond; ++tick) {
    world.step({});
  }
  REQUIRE(allAsleep(world));
  const float topBefore = world.objects()[4].transform.position.y;

  // The pusher drives through the bottom crate for 1.5 s.
  Object blade;
  blade.transform.position = {0.0F, 0.25F, 1.5F};
  blade.transform.scale = {1.4F, 0.5F, 0.15F};
  const std::uint32_t bladeId = world.addObject(blade);
  world.setPusher(bladeId, 2.0F);
  for (int tick = 0; tick < 180; ++tick) {
    world.step(move(0.0F, -1.0F));
  }
  for (int tick = 0; tick < 5 * kTicksPerSecond; ++tick) {
    world.step({});
  }
  CHECK(topBefore == doctest::Approx(2.7F).epsilon(0.01));
  float highest = 0.0F;
  for (std::uint32_t i = 0; i < 5; ++i) {
    highest = std::max(highest, world.objects()[i].transform.position.y);
  }
  CHECK(highest < topBefore - 0.5F); // at least one crate lower
  CHECK(std::abs(world.objects()[0].transform.position.z) >
        0.6F);             // knocked out
  CHECK(allAsleep(world)); // and it has come to rest again
}

TEST_CASE("A pushed scene falls asleep after the pusher stops") {
  // Settling time (docs/PLAN.md): from the pusher stopping until every loose
  // object is asleep and stays asleep. Five doorway layouts.
  for (std::uint64_t seed = 1; seed <= 5; ++seed) {
    World world =
        rubblesim::buildScene(scenario("blocked_doorway.json", seed)).world;
    // The demo drive: forward, right, forward, then back and left.
    for (int tick = 0; tick < 330; ++tick) {
      world.step(tick < 60    ? move(0.0F, -1.0F)
                 : tick < 150 ? move(1.0F, 0.0F)
                 : tick < 240 ? move(0.0F, -1.0F)
                              : move(-1.0F, 1.0F));
    }
    int settled = -1;
    for (int tick = 0; tick < 10 * kTicksPerSecond; ++tick) {
      world.step({});
      if (settled < 0 && allAsleep(world)) {
        settled = tick;
      } else if (settled >= 0 && !allAsleep(world)) {
        settled = -1; // woke again: not settled yet
      }
    }
    CAPTURE(seed);
    REQUIRE(settled >= 0);
    CHECK(settled < 5 * kTicksPerSecond);
  }
}

TEST_CASE("Nothing leaves the arena, however the pusher drives") {
  // 15 s of erratic driving (a new random direction every quarter second) in
  // two scenes with three layouts each. Every tick, every loose object must
  // be inside the walls, not below the floor, and a real number.
  for (const char *file : {"blocked_doorway.json", "collision_test.json"}) {
    for (std::uint64_t seed = 1; seed <= 3; ++seed) {
      const rubblesim::Scenario loaded = scenario(file, seed);
      World world = rubblesim::buildScene(loaded).world;
      // Walls start 1 cm outside the area (SceneBuilder); allow the 5 mm
      // overlap slop too.
      const float maxX = loaded.arena.width / 2.0F + 0.016F;
      const float maxZ = loaded.arena.depth / 2.0F + 0.016F;
      rubblesim::Random drive(seed);
      InputCommand command;
      bool inside = true;
      for (int tick = 0; tick < 15 * kTicksPerSecond && inside; ++tick) {
        if (tick % 30 == 0) {
          command =
              move(drive.uniform(-1.0F, 1.0F), drive.uniform(-1.0F, 1.0F));
        }
        world.step(command);
        for (const Object &object : world.objects()) {
          if (!isLoose(object) && !object.isKinematic) {
            continue;
          }
          const rubblesim::Aabb &box = object.bounds;
          const bool ok = std::isfinite(object.transform.position.x) &&
                          std::isfinite(object.transform.position.y) &&
                          std::isfinite(object.transform.position.z) &&
                          box.min.x >= -maxX && box.max.x <= maxX &&
                          box.min.z >= -maxZ && box.max.z <= maxZ &&
                          box.min.y >= -0.001F;
          if (!ok) {
            CAPTURE(file);
            CAPTURE(seed);
            CAPTURE(tick);
            CAPTURE(object.id);
            CAPTURE(object.transform.position.x);
            CAPTURE(object.transform.position.y);
            CAPTURE(object.transform.position.z);
            FAIL_CHECK("an object left the arena");
            inside = false;
            break;
          }
        }
      }
      CHECK(inside);
    }
  }
}
