#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

// A 1 m crate with its bottom at `bottom`, centred at (x, z).
Object crate(float x, float bottom, float z = 0.0F) {
  Object object;
  object.transform.position = {x, bottom + 0.5F, z};
  return object;
}

void run(World &world, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    world.step({});
  }
}

// A crate on top of another, shifted sideways by (dx, dz); returns the world
// after `seconds`. The top crate is object 1.
World topCrate(float dx, float dz, float seconds,
               const PhysicsSettings &physics = {}) {
  World world(1.0F / 120.0F, physics);
  world.addObject(crate(0.0F, 0.0F));
  world.addObject(crate(dx, 1.0F, dz));
  run(world, static_cast<int>(seconds * 120.0F));
  return world;
}

} // namespace

TEST_CASE("A crate with its centre past the edge slides off and falls") {
  const World world = topCrate(0.6F, 0.0F, 2.5F);
  const Object &top = world.objects()[1];
  CHECK(top.bounds.min.y == doctest::Approx(0.0F).epsilon(0.01)); // on floor
  CHECK(top.bounds.min.x >= world.objects()[0].bounds.max.x - 0.006F);
  CHECK(world.objects()[0].transform.position.x == doctest::Approx(0.0F));
}

TEST_CASE("A crate with its centre over the support stays put") {
  const World world = topCrate(0.4F, 0.0F, 3.0F);
  const Object &top = world.objects()[1];
  CHECK(top.transform.position.x == doctest::Approx(0.4F));
  CHECK(top.bounds.min.y == doctest::Approx(1.0F).epsilon(0.01));
  CHECK(top.isSleeping);
}

TEST_CASE("It moves away from the support, whichever side it hangs over") {
  const World left = topCrate(-0.6F, 0.0F, 0.25F);
  CHECK(left.objects()[1].transform.position.x < -0.65F);
  const World corner = topCrate(0.6F, 0.6F, 0.25F);
  // Diagonally off the corner: equally along x and z.
  const glm::vec3 moved =
      corner.objects()[1].transform.position - glm::vec3(0.6F, 0.0F, 0.6F);
  CHECK(moved.x > 0.05F);
  CHECK(moved.x == doctest::Approx(moved.z));
}

TEST_CASE("A crate bridging two supports is held up across the gap") {
  // Two crates 0.5 m apart, one on top over the middle: its centre is above
  // the gap, but inside the outline around both supports.
  World world;
  world.addObject(crate(-0.75F, 0.0F));
  world.addObject(crate(0.75F, 0.0F));
  world.addObject(crate(0.0F, 1.0F));
  run(world, 360);
  const Object &top = world.objects()[2];
  CHECK(top.transform.position.x == doctest::Approx(0.0F));
  CHECK(top.bounds.min.y == doctest::Approx(1.0F).epsilon(0.01));
}

TEST_CASE("A crate overhanging a wall's top slides off it") {
  World world;
  Object wall;
  wall.transform.position = {0.0F, 0.5F, 0.0F};
  wall.transform.scale = {0.2F, 1.0F, 4.0F};
  wall.isStatic = true;
  world.addObject(wall);
  world.addObject(crate(0.4F, 1.0F)); // centre 0.3 m past the wall's face
  run(world, 300);
  CHECK(world.objects()[1].bounds.min.y == doctest::Approx(0.0F).epsilon(0.01));
}

TEST_CASE("Turned off, an overhanging crate balances on the edge") {
  PhysicsSettings physics;
  physics.solver.tipSpeed = 0.0F;
  const World world = topCrate(0.6F, 0.0F, 3.0F, physics);
  CHECK(world.objects()[1].transform.position.x == doctest::Approx(0.6F));
  CHECK(world.objects()[1].bounds.min.y == doctest::Approx(1.0F).epsilon(0.01));
}

TEST_CASE("An overhanging crate doesn't fall asleep on the edge") {
  // Nearly still while it is slid off, but it must not freeze there.
  const World world = topCrate(0.95F, 0.0F, 0.25F);
  CHECK_FALSE(world.objects()[1].isSleeping);
  PhysicsSettings physics;
  physics.solver.tipSpeed = 0.01F; // so slow it would take 45 s to slide off
  const World slow = topCrate(0.55F, 0.0F, 2.0F, physics);
  CHECK_FALSE(slow.objects()[1].isSleeping);
}

TEST_CASE(
    "An overhanging crate leans on a neighbour instead of going through") {
  // A crate hanging past the edge towards a wall: it would slide off, but the
  // wall is in the way.
  World world;
  world.addObject(crate(0.0F, 0.0F));
  Object wall;
  wall.transform.position = {1.2F, 1.0F, 0.0F}; // left face at x = 1.1
  wall.transform.scale = {0.2F, 2.0F, 4.0F};
  wall.isStatic = true;
  world.addObject(wall);
  world.addObject(crate(0.6F, 1.0F)); // its right side touches the wall
  run(world, 360);
  const Object &top = world.objects()[2];
  CHECK(top.bounds.max.x <= world.objects()[1].bounds.min.x + 0.006F);
  CHECK(top.bounds.min.y == doctest::Approx(1.0F).epsilon(0.01));
}

TEST_CASE("Standing on the floor counts as supported") {
  // A crate on the floor whose edge also rests on a low strip (a threshold
  // 3 mm high): its centre isn't over the strip, but the floor holds it.
  World world;
  Object strip;
  strip.transform.position = {0.8F, -0.0485F, 0.0F};
  strip.transform.scale = {1.0F, 0.103F, 2.0F}; // top at y = 0.003
  strip.isStatic = true;
  world.addObject(strip);
  world.addObject(crate(0.0F, 0.0F));
  run(world, 240);
  CHECK(world.objects()[1].transform.position.x == doctest::Approx(0.0F));
}
