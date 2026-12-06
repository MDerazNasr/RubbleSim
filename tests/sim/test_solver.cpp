#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Solver.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <cstring>

using rubblesim::Contact;
using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

// A 1 m box at `position` moving at `velocity`, high above the floor.
Object box(std::uint32_t id, float x, float velocityX, float mass = 1.0F,
           float restitution = 0.0F) {
  Object object;
  object.id = id;
  object.transform.position = {x, 10.0F, 0.0F};
  object.velocity = {velocityX, 0.0F, 0.0F};
  object.mass = mass;
  object.restitution = restitution;
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

// Solves the contact between two boxes overlapping slightly on x (b to the
// right of a) and returns it.
Contact solvePair(Object &a, Object &b,
                  const rubblesim::SolverSettings &settings = {}) {
  std::vector<Object> objects{a, b};
  rubblesim::ContactSet found;
  found.contacts = rubblesim::makeContacts(
      objects, std::vector<rubblesim::ObjectPair>{{0, 1}});
  REQUIRE(found.contacts.size() == 1);
  rubblesim::solveContacts(objects, found, {}, -1000.0F, settings);
  a = objects[0];
  b = objects[1];
  return found.contacts[0];
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int i = 0; i < ticks; ++i) {
    world.step(command);
  }
}

// No gravity and the floor far away: only collisions act.
World emptySpace() {
  PhysicsSettings physics;
  physics.gravity = {0.0F, 0.0F, 0.0F};
  physics.floorHeight = -1000.0F;
  return World(1.0F / 120.0F, physics);
}

} // namespace

TEST_CASE("Equal boxes meeting slowly end up moving together") {
  // Below the bounce threshold: they stop closing, and momentum (0) is kept.
  Object a = box(0, 0.0F, 0.5F);
  Object b = box(1, 0.99F, -0.5F);
  solvePair(a, b);
  CHECK(a.velocity.x == doctest::Approx(0.0F));
  CHECK(b.velocity.x == doctest::Approx(0.0F));
}

TEST_CASE("Perfectly bouncy equal boxes swap velocities") {
  Object a = box(0, 0.0F, 2.0F, 1.0F, 1.0F);
  Object b = box(1, 0.99F, -2.0F, 1.0F, 1.0F);
  solvePair(a, b);
  CHECK(a.velocity.x == doctest::Approx(-2.0F));
  CHECK(b.velocity.x == doctest::Approx(2.0F));
}

TEST_CASE("Restitution sets the separating speed as a share of the closing "
          "speed") {
  Object a = box(0, 0.0F, 3.0F, 1.0F, 0.5F);
  Object b = box(1, 0.99F, 0.0F, 1.0F, 0.2F); // the higher (0.5) is used
  solvePair(a, b);
  CHECK(b.velocity.x - a.velocity.x == doctest::Approx(1.5F));
  CHECK(a.velocity.x + b.velocity.x == doctest::Approx(3.0F)); // momentum
}

TEST_CASE("A heavy box shoves a light one: impulse is shared by inverse mass") {
  // 10 kg at 1 m/s into 1 kg at rest, no bounce: both end at 10/11 m/s.
  Object heavy = box(0, 0.0F, 1.0F, 10.0F);
  Object light = box(1, 0.99F, 0.0F, 1.0F);
  const Contact contact = solvePair(heavy, light);
  CHECK(heavy.velocity.x == doctest::Approx(10.0F / 11.0F));
  CHECK(light.velocity.x == doctest::Approx(10.0F / 11.0F));
  // The recorded impulse is the light box's change in momentum.
  CHECK(contact.normalImpulse == doctest::Approx(10.0F / 11.0F));
}

TEST_CASE("A box bounces off a static wall, which doesn't move") {
  Object moving = box(0, 0.0F, 3.0F, 1.0F, 0.2F);
  Object wall = box(1, 0.99F, 0.0F);
  wall.isStatic = true;
  solvePair(moving, wall);
  CHECK(moving.velocity.x == doctest::Approx(-0.6F));
  CHECK(wall.velocity.x == 0.0F);
}

TEST_CASE("Slow hits don't bounce, however bouncy the objects") {
  Object moving = box(0, 0.0F, 0.5F, 1.0F, 1.0F);
  Object wall = box(1, 0.99F, 0.0F);
  wall.isStatic = true;
  solvePair(moving, wall);
  CHECK(moving.velocity.x == doctest::Approx(0.0F));
}

TEST_CASE("The pusher carries a box along and isn't slowed") {
  Object blade = box(0, 0.0F, 2.0F);
  blade.isKinematic = true;
  Object crate = box(1, 0.99F, 0.0F, 50.0F);
  solvePair(blade, crate);
  CHECK(blade.velocity.x == 2.0F);
  CHECK(crate.velocity.x == doctest::Approx(2.0F));
}

TEST_CASE("Contacts push but never pull") {
  // Overlapping but already moving apart: nothing changes.
  Object a = box(0, 0.0F, -1.0F);
  Object b = box(1, 0.9F, 1.0F);
  const Contact contact = solvePair(a, b);
  CHECK(a.velocity.x == -1.0F);
  CHECK(b.velocity.x == 1.0F);
  CHECK(contact.normalImpulse == 0.0F);
}

TEST_CASE("The floor stops objects resting on it from moving down") {
  std::vector<Object> objects{box(0, 0.0F, 0.0F), box(1, 3.0F, 0.0F)};
  objects[0].transform.position.y = 0.5F; // on the floor
  objects[0].bounds = rubblesim::aabbFromTransform(objects[0].transform);
  objects[0].velocity.y = -0.5F;
  objects[1].velocity.y = -0.5F; // high in the air
  rubblesim::ContactSet found;
  rubblesim::solveContacts(objects, found, {}, 0.0F, {});
  REQUIRE(found.floor.size() == 1);
  CHECK(found.floor[0].id == 0);
  CHECK(found.floor[0].impulse == doctest::Approx(0.5F)); // 1 kg x 0.5 m/s
  CHECK(objects[0].velocity.y == 0.0F);
  CHECK(objects[1].velocity.y == -0.5F);
}

TEST_CASE("Momentum is conserved between free objects") {
  rubblesim::Random random(5);
  for (int trial = 0; trial < 200; ++trial) {
    Object a = box(0, 0.0F, random.uniform(-3.0F, 3.0F),
                   random.uniform(0.5F, 50.0F), random.uniform(0.0F, 1.0F));
    Object b = box(1, random.uniform(0.6F, 0.99F), random.uniform(-3.0F, 3.0F),
                   random.uniform(0.5F, 50.0F), random.uniform(0.0F, 1.0F));
    const float before = a.mass * a.velocity.x + b.mass * b.velocity.x;
    solvePair(a, b);
    const float after = a.mass * a.velocity.x + b.mass * b.velocity.x;
    CAPTURE(trial);
    CHECK(after == doctest::Approx(before).epsilon(1e-4));
    // And they are no longer closing.
    CHECK(b.velocity.x - a.velocity.x >= -1e-4F);
  }
}

TEST_CASE("A box sliding into a wall stops there instead of passing through") {
  World world = emptySpace();
  Object crate = box(0, 0.0F, 0.8F);
  Object wall = box(1, 3.0F, 0.0F);
  wall.isStatic = true;
  world.addObject(crate);
  world.addObject(wall);
  run(world, 600); // 5 s: without contacts it would end at x = 4

  const Object &after = world.objects()[0];
  CHECK(after.bounds.max.x <= world.objects()[1].bounds.min.x + 0.01F);
  CHECK(after.velocity.x == doctest::Approx(0.0F));
}

TEST_CASE("The pusher drives a crate ahead of it") {
  World world; // gravity and floor
  Object crate;
  crate.transform.position = {0.0F, 0.5F, 0.0F};
  crate.mass = 25.0F;
  world.addObject(crate);
  Object blade;
  blade.transform.position = {0.0F, 0.25F, 1.0F};
  blade.transform.scale = {1.4F, 0.5F, 0.15F};
  const std::uint32_t bladeId = world.addObject(blade);
  world.setPusher(bladeId, 2.0F);
  InputCommand forward;
  forward.pusherMove = {0.0F, -1.0F};
  run(world, 120, forward); // 1 s at 2 m/s towards -z

  const Object &pushed = world.objects()[0];
  const Object &pusher = world.objects()[bladeId];
  CHECK(pushed.transform.position.z < -1.0F);                // moved well along
  CHECK(pushed.bounds.max.z <= pusher.bounds.min.z + 0.05F); // still in front
  CHECK(pushed.transform.position.y == doctest::Approx(0.5F)); // on the floor
  // Hit at 2 m/s it springs ahead at 2.2 m/s (restitution 0.1), then floor
  // friction (P3.7) slows it until the pusher catches up and drives it along.
  CHECK(pushed.velocity.z == doctest::Approx(-2.0F));
}

TEST_CASE("Contacts are solved and recorded in sorted pair order") {
  World world = emptySpace();
  world.addObject(box(0, 0.0F, 0.5F));
  world.addObject(box(0, 0.9F, 0.0F));
  world.addObject(box(0, 1.8F, -0.5F));
  run(world, 1);
  REQUIRE(world.contacts().size() == 2);
  CHECK(world.contacts()[0].first == 0);
  CHECK(world.contacts()[0].second == 1);
  CHECK(world.contacts()[1].first == 1);
  CHECK(world.contacts()[1].second == 2);
}

TEST_CASE("Collisions stay deterministic") {
  World first = emptySpace();
  World second = emptySpace();
  for (World *world : {&first, &second}) {
    for (std::uint32_t i = 0; i < 6; ++i) {
      world->addObject(box(0, 1.1F * static_cast<float>(i),
                           i % 2 == 0 ? 1.0F : -1.3F, 1.0F + i, 0.3F));
    }
  }
  run(first, 600);
  run(second, 600);
  CHECK(std::memcmp(first.objects().data(), second.objects().data(),
                    first.objects().size() * sizeof(Object)) == 0);
}

namespace {

// How far the top of a 5-box stack sinks in 10 s.
float stackSinking(const PhysicsSettings &physics) {
  World world(1.0F / 120.0F, physics);
  for (int i = 0; i < 5; ++i) {
    Object crate;
    crate.transform.position = {0.0F, 0.5F + static_cast<float>(i), 0.0F};
    world.addObject(crate);
  }
  run(world, 1200);
  return 4.5F - world.objects()[4].transform.position.y;
}

} // namespace

TEST_CASE("With warm starting a stack holds itself up") {
  // Each step starts from the impulses that held the stack last step, so the
  // support doesn't have to be rebuilt from nothing in 8 passes. Without it,
  // the stack sinks into itself by most of a metre in 10 s.
  PhysicsSettings physics; // the defaults: warm starting on
  // Measure the velocity solve alone: position correction (P3.6) would hide
  // part of the sinking.
  physics.solver.correctionRate = 0.0F;
  physics.sleep.enabled = false; // asleep, a stack stops sinking (P3.9)
  CHECK(stackSinking(physics) < 0.005F);
  physics.solver.warmStart = false;
  CHECK(stackSinking(physics) > 0.1F);
}

TEST_CASE("A resting contact keeps the same impulse from step to step") {
  World world;
  Object bottom;
  bottom.transform.position = {0.0F, 0.5F, 0.0F};
  Object top = bottom;
  top.transform.position.y = 1.5F;
  top.mass = 2.0F;
  world.addObject(bottom);
  world.addObject(top);
  run(world, 240);

  REQUIRE(world.contacts().size() == 1);
  // It holds the top box up: 2 kg x g x dt per step.
  CHECK(world.contacts()[0].normalImpulse ==
        doctest::Approx(2.0F * 9.81F / 120.0F).epsilon(0.01));
}
