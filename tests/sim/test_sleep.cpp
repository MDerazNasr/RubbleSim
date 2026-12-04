#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <cstring>
#include <vector>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

constexpr float kDt = 1.0F / 120.0F;

// A 1 m crate with its bottom at `bottom`.
Object crate(float x, float bottom, float z = 0.0F) {
  Object object;
  object.transform.position = {x, bottom + 0.5F, z};
  return object;
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int i = 0; i < ticks; ++i) {
    world.step(command);
  }
}

int sleeping(const World &world) {
  int count = 0;
  for (const Object &object : world.objects()) {
    count += object.isSleeping ? 1 : 0;
  }
  return count;
}

// A stack of `height` crates, settled and asleep. With `topFriction` 0 the top
// crate isn't carried along when the one under it moves.
World sleepingStack(int height, float topFriction = 0.5F) {
  World world;
  for (int i = 0; i < height; ++i) {
    Object box = crate(0.0F, static_cast<float>(i));
    if (i == height - 1) {
      box.friction = topFriction;
    }
    world.addObject(box);
  }
  run(world, 360);
  REQUIRE(sleeping(world) == height);
  return world;
}

std::uint32_t addPusher(World &world, float z) {
  Object blade;
  blade.transform.position = {0.0F, 0.25F, z};
  blade.transform.scale = {1.4F, 0.5F, 0.15F};
  const std::uint32_t id = world.addObject(blade);
  world.setPusher(id, 2.0F);
  return id;
}

InputCommand forward() {
  InputCommand command;
  command.pusherMove = {0.0F, -1.0F};
  return command;
}

} // namespace

TEST_CASE("A crate at rest falls asleep after half a second, not before") {
  World world;
  world.addObject(crate(0.0F, 0.0F));
  run(world, 50); // 0.42 s
  CHECK_FALSE(world.objects()[0].isSleeping);
  run(world, 20); // 0.58 s
  CHECK(world.objects()[0].isSleeping);
  CHECK(world.objects()[0].velocity == glm::vec3(0.0F));
}

TEST_CASE("A dropped crate sleeps once it has settled") {
  World world;
  world.addObject(crate(0.0F, 2.0F));
  run(world, 30);
  CHECK_FALSE(world.objects()[0].isSleeping); // still falling
  run(world, 210);                            // 2 s in all
  CHECK(world.objects()[0].isSleeping);
  CHECK(world.objects()[0].bounds.min.y == doctest::Approx(0.0F));
}

TEST_CASE("Moving objects stay awake, however long they move") {
  World world;
  Object slider = crate(0.0F, 0.0F);
  slider.friction = 0.0F;
  slider.velocity = {0.2F, 0.0F, 0.0F};
  world.addObject(slider);
  run(world, 1200);
  CHECK_FALSE(world.objects()[0].isSleeping);
  CHECK(world.objects()[0].transform.position.x == doctest::Approx(2.0F));
}

TEST_CASE("A sleeping stack doesn't move at all") {
  // Asleep, the stack is skipped: no gravity, no solver, no correction. It
  // stays exactly where it was, bit for bit, instead of creeping.
  World world = sleepingStack(5);
  const std::vector<Object> before = world.objects();
  run(world, 1200); // 10 s more
  CHECK(sleeping(world) == 5);
  CHECK(std::memcmp(before.data(), world.objects().data(),
                    before.size() * sizeof(Object)) == 0);
}

TEST_CASE("The pusher wakes a sleeping crate and shoves it") {
  World world;
  const std::uint32_t box = world.addObject(crate(0.0F, 0.0F));
  run(world, 120);
  REQUIRE(world.objects()[box].isSleeping);
  addPusher(world, 1.5F);
  run(world, 120, forward()); // 1 s at 2 m/s

  CHECK_FALSE(world.objects()[box].isSleeping);
  CHECK(world.objects()[box].transform.position.z < -0.5F);
}

TEST_CASE("A sliding crate wakes the sleeping crate it hits") {
  World world;
  const std::uint32_t target = world.addObject(crate(2.0F, 0.0F));
  run(world, 120);
  REQUIRE(world.objects()[target].isSleeping);
  Object slider = crate(0.0F, 0.0F);
  slider.friction = 0.0F;
  slider.velocity = {3.0F, 0.0F, 0.0F};
  world.addObject(slider);
  run(world, 60);

  CHECK(world.objects()[target].transform.position.x > 2.1F); // knocked on
}

TEST_CASE("A sleeper with nothing under it wakes and falls") {
  World world;
  Object floating = crate(0.0F, 2.0F);
  floating.isSleeping = true; // as if its support had vanished
  world.addObject(floating);
  run(world, 1);
  CHECK_FALSE(world.objects()[0].isSleeping);
  run(world, 240);
  CHECK(world.objects()[0].bounds.min.y == doctest::Approx(0.0F));
}

TEST_CASE("Shoving the bottom of a sleeping stack brings the top down") {
  // Frictionless on top, so the top crate stays behind (with friction it rides
  // along on the bottom one).
  World world = sleepingStack(2, 0.0F);
  addPusher(world, 1.5F);
  run(world, 150, forward()); // drives the bottom crate out from under
  run(world, 240);            // the top falls and settles

  const Object &top = world.objects()[1];
  CHECK(top.bounds.min.y == doctest::Approx(0.0F).epsilon(0.01));
}

TEST_CASE("A crate resting on a sleeping crate doesn't keep waking it") {
  // Gravity pulls the top crate down every step, but contacts are judged
  // before gravity: its resting speed is about 0, so the bottom sleeps on.
  World world;
  world.addObject(crate(0.0F, 0.0F));
  run(world, 120);
  REQUIRE(world.objects()[0].isSleeping);
  world.addObject(crate(0.0F, 1.0F));
  for (int i = 0; i < 240; ++i) {
    world.step({});
    REQUIRE(world.objects()[0].isSleeping);
  }
  CHECK(world.objects()[1].isSleeping);
}

TEST_CASE("With sleeping off nothing sleeps") {
  PhysicsSettings physics;
  physics.sleep.enabled = false;
  World world(kDt, physics);
  world.addObject(crate(0.0F, 0.0F));
  run(world, 600);
  CHECK(sleeping(world) == 0);
}

TEST_CASE("A crate creeping slower than the limit is stopped dead") {
  // The price of sleeping: real motion under 0.05 m/s freezes after 0.5 s,
  // and its speed is wiped so it can't come back when the crate wakes.
  World world;
  Object creeper = crate(0.0F, 0.0F);
  creeper.friction = 0.0F;
  creeper.velocity = {0.04F, 0.0F, 0.0F};
  world.addObject(creeper);
  run(world, 120);

  const Object &after = world.objects()[0];
  CHECK(after.isSleeping);
  CHECK(after.velocity == glm::vec3(0.0F));
  CHECK(after.transform.position.x == doctest::Approx(0.02F).epsilon(0.05));
}

TEST_CASE("Moving fast starts the half-second count again") {
  // The crate rests for 0.4 s, is shoved, slides to a stop: it must then be
  // slow for a full 0.5 s more before it sleeps.
  World world;
  const std::uint32_t box = world.addObject(crate(0.0F, 0.0F));
  addPusher(world, 0.6F);
  run(world, 48);
  REQUIRE_FALSE(world.objects()[box].isSleeping);
  run(world, 30, forward());

  int slowSince = -1;
  for (int tick = 0; tick < 240 && !world.objects()[box].isSleeping; ++tick) {
    world.step({});
    const bool slow = glm::length(world.objects()[box].velocity) < 0.05F;
    if (!slow) {
      slowSince = -1;
    } else if (slowSince < 0) {
      slowSince = tick;
    }
    if (world.objects()[box].isSleeping) {
      CHECK(tick - slowSince >= 59); // 60 slow steps, counting this one
    }
  }
  CHECK(world.objects()[box].isSleeping);
}
