#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/Solver.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <algorithm>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

constexpr float kSlop = 0.005F;

Object crate(float x, float mass = 1.0F) {
  Object object;
  object.transform.position = {x, 0.5F, 0.0F};
  object.mass = mass;
  return object;
}

void run(World &world, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    world.step(InputCommand{});
  }
}

// How deep objects `a` and `b` overlap now (0 if apart).
float overlap(const World &world, std::uint32_t a, std::uint32_t b) {
  const std::optional<rubblesim::Contact> contact =
      rubblesim::makeContact(world.objects()[a], world.objects()[b]);
  return contact ? contact->penetration : 0.0F;
}

} // namespace

TEST_CASE("Overlapping boxes are pushed apart gradually, down to the slop") {
  World world;
  world.addObject(crate(0.0F));
  world.addObject(crate(0.9F)); // 10 cm overlap on x
  run(world, 1);
  // One step removes 40% of the excess over the slop.
  CHECK(overlap(world, 0, 1) ==
        doctest::Approx(0.1F - 0.4F * (0.1F - kSlop)).epsilon(1e-3));

  run(world, 120);
  CHECK(overlap(world, 0, 1) == doctest::Approx(kSlop).epsilon(1e-3));
}

TEST_CASE("Position correction adds no speed") {
  // Unlike pushing apart with velocity, moving positions directly can't make
  // objects fly apart: once separated they are still at rest.
  World world;
  world.addObject(crate(0.0F));
  world.addObject(crate(0.7F)); // 30 cm overlap
  run(world, 240);
  for (const Object &object : world.objects()) {
    CHECK(object.velocity.x == doctest::Approx(0.0F));
  }
}

TEST_CASE("The lighter object is moved further") {
  World world;
  world.addObject(crate(0.0F, 9.0F));
  world.addObject(crate(0.9F, 1.0F));
  run(world, 240);
  const float heavyMoved = -world.objects()[0].transform.position.x;
  const float lightMoved = world.objects()[1].transform.position.x - 0.9F;
  CHECK(heavyMoved > 0.0F);
  CHECK(lightMoved == doctest::Approx(9.0F * heavyMoved).epsilon(1e-3));
}

TEST_CASE("Walls don't move; the box takes all the correction") {
  World world;
  Object wall = crate(0.0F);
  wall.isStatic = true;
  world.addObject(wall);
  world.addObject(crate(0.9F));
  run(world, 240);
  CHECK(world.objects()[0].transform.position.x == 0.0F);
  CHECK(world.objects()[1].transform.position.x ==
        doctest::Approx(0.9F + 0.1F - kSlop).epsilon(1e-3));
}

TEST_CASE("Overlap within the slop is left alone") {
  World world;
  world.addObject(crate(0.0F));
  world.addObject(crate(0.997F)); // 3 mm
  run(world, 60);
  CHECK(world.objects()[0].transform.position.x == 0.0F);
  CHECK(world.objects()[1].transform.position.x == 0.997F);
}

TEST_CASE("A 5-box stack stays put for 10 seconds") {
  World world;
  for (int i = 0; i < 5; ++i) {
    Object box;
    box.transform.position = {0.0F, 0.5F + static_cast<float>(i), 0.0F};
    world.addObject(box);
  }
  run(world, 1200);
  // Each contact may settle into its slop: at most 4 x 5 mm lower.
  const float top = world.objects()[4].transform.position.y;
  CHECK(top > 4.5F - 4.0F * kSlop - 0.001F);
  for (std::uint32_t i = 0; i < 4; ++i) {
    CHECK(overlap(world, i, i + 1) <= kSlop + 0.0005F);
  }
}

TEST_CASE("The doorway's overlapping rubble is separated within a second") {
  World world =
      rubblesim::buildScene(
          rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json"))
          .world;
  float deepest = 0.0F;
  for (const rubblesim::Contact &contact : world.contacts()) {
    deepest = std::max(deepest, contact.penetration);
  }
  run(world, 1); // contacts are found in the first step
  for (const rubblesim::Contact &contact : world.contacts()) {
    deepest = std::max(deepest, contact.penetration);
  }
  CHECK(deepest > 0.02F); // the start really does overlap

  run(world, 120);
  for (const rubblesim::Contact &contact : world.contacts()) {
    CAPTURE(contact.first);
    CAPTURE(contact.second);
    CHECK(contact.penetration <= kSlop + 0.001F);
  }
}
