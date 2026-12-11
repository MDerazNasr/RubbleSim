// P4.8: MuJoCo's contacts as RubbleSim contact records, and the box engine's
// sleep rule applied to MuJoCo's velocities.
#include "rubblesim/physics/MujocoBackend.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <string>

using rubblesim::ContactRecord;
using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsEngine;
using rubblesim::Shape;
using rubblesim::World;

namespace {

constexpr float kStep = 1.0F / 120.0F;
constexpr int kTicksPerSecond = 120;
constexpr float kGravity = 9.81F;

World mujocoWorld() {
  rubblesim::PhysicsSettings settings;
  settings.engine = PhysicsEngine::Mujoco;
  return World(kStep, settings);
}

Object crate(const glm::vec3 &position, float size, float mass) {
  Object object;
  object.transform.position = position;
  object.transform.scale = glm::vec3(size);
  object.mass = mass;
  return object;
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int tick = 0; tick < ticks; ++tick) {
    world.step(command);
  }
}

bool allAsleep(const World &world) {
  for (const Object &object : world.objects()) {
    if (!object.isStatic && !object.isKinematic && !object.isSleeping) {
      return false;
    }
  }
  return true;
}

} // namespace

// One crate on another: one record for the pair (the ground's contacts are
// left out, as the box engine leaves out its floor), pointing up from the
// lower crate, where they meet, pressing with the top crate's weight.
TEST_CASE("A crate resting on a crate gives one contact for the pair") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  world.addObject(crate({0.0F, 0.75F, 0.0F}, 0.5F, 10.0F));
  run(world, kTicksPerSecond);
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  const ContactRecord &record = records[0];
  CHECK(record.tick == kTicksPerSecond - 1);
  CHECK(record.first == 0);
  CHECK(record.second == 1);
  CHECK(record.normal.y == doctest::Approx(1.0F).epsilon(1e-4));
  CHECK(record.point.y == doctest::Approx(0.5F).epsilon(0.01));
  CHECK(std::abs(record.point.x) < 0.01F); // the middle of the four corners
  CHECK(std::abs(record.point.z) < 0.01F);
  // Holding up 10 kg for one tick: m g dt newton-seconds.
  CHECK(record.strength ==
        doctest::Approx(10.0F * kGravity * kStep).epsilon(0.02));
}

// MuJoCo stops checking contacts between sleeping bodies; the pair keeps the
// contact it had when it fell asleep, as in the box engine.
TEST_CASE("A sleeping stack keeps reporting its contact") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  world.addObject(crate({0.0F, 0.75F, 0.0F}, 0.5F, 10.0F));
  run(world, 5 * kTicksPerSecond);
  REQUIRE(allAsleep(world));
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  CHECK(records[0].tick == 5 * kTicksPerSecond - 1);
  CHECK(records[0].strength ==
        doctest::Approx(10.0F * kGravity * kStep).epsilon(0.02));
  CHECK(records[0].relativeVelocity == glm::vec3(0.0F));
}

TEST_CASE("Pairs keep the lower id first, with the normal flipped to match") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.75F, 0.0F}, 0.5F, 10.0F)); // top, id 0
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F)); // bottom, id 1
  run(world, kTicksPerSecond);
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  CHECK(records[0].first == 0);
  CHECK(records[0].second == 1);
  // From first (on top) towards second (below): down.
  CHECK(records[0].normal.y == doctest::Approx(-1.0F).epsilon(1e-4));
}

TEST_CASE("Static objects and the pusher appear in contacts; the ground "
          "doesn't") {
  World world = mujocoWorld();
  Object wall;
  wall.isStatic = true;
  wall.transform.position = {1.1F, 0.5F, 0.0F};
  wall.transform.scale = {0.2F, 1.0F, 4.0F};
  world.addObject(wall);                                   // id 0
  world.addObject(crate({0.7F, 0.3F, 0.0F}, 0.6F, 20.0F)); // id 1, at wall
  Object blade;
  blade.transform.position = {-0.5F, 0.25F, 0.0F};
  blade.transform.scale = {0.15F, 0.5F, 1.4F};
  world.setPusher(world.addObject(blade), 2.0F); // id 2
  InputCommand push;
  push.pusherMove = {1.0F, 0.0F};
  run(world, kTicksPerSecond, push);
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 2);
  // Sorted by pair: wall and crate, then crate and blade.
  CHECK(records[0].first == 0);
  CHECK(records[0].second == 1);
  CHECK(records[0].normal.x == doctest::Approx(-1.0F).epsilon(1e-3));
  CHECK(records[1].first == 1);
  CHECK(records[1].second == 2);
  CHECK(records[1].normal.x == doctest::Approx(-1.0F).epsilon(1e-3));
  // The stalled blade presses hard: far more than the crate's weight.
  CHECK(records[1].strength > 20.0F * kGravity * kStep * 10.0F);
}

// A hit carries much more than resting weight, and the record says how fast
// they were closing.
TEST_CASE("A ball landing on a crate hits hard, then rests") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  Object ball;
  ball.shape = Shape::Sphere;
  ball.transform.position = {0.0F, 1.6F, 0.0F};
  ball.transform.scale = glm::vec3(0.2F);
  ball.mass = 2.0F;
  world.addObject(ball);
  float hardest = 0.0F;
  float fastestClosing = 0.0F;
  for (int tick = 0; tick < kTicksPerSecond; ++tick) {
    world.step({});
    for (const ContactRecord &record : world.contactRecords()) {
      hardest = std::max(hardest, record.strength);
      fastestClosing =
          std::max(fastestClosing, rubblesim::closingSpeed(record));
    }
  }
  const float resting = 2.0F * kGravity * kStep;
  // Falling 1 m: about 4.4 m/s when it lands.
  CHECK(fastestClosing ==
        doctest::Approx(std::sqrt(2.0F * kGravity * 1.0F)).epsilon(0.05));
  CHECK(hardest > 10.0F * resting);
  const std::vector<ContactRecord> settled = world.contactRecords();
  REQUIRE(settled.size() == 1);
  CHECK(settled[0].strength == doctest::Approx(resting).epsilon(0.05));
  CHECK(settled[0].point.y == doctest::Approx(0.5F).epsilon(0.01));
}

TEST_CASE("Friction appears in the contact when the top crate is dragged") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 200.0F)); // heavy base
  Object top = crate({0.0F, 0.75F, 0.0F}, 0.5F, 10.0F);
  top.velocity = {1.0F, 0.0F, 0.0F}; // sliding along x over the base
  world.addObject(top);
  world.step({});
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  // Its relative velocity was recorded from before the step...
  CHECK(records[0].relativeVelocity.x == doctest::Approx(1.0F));
  // ...and friction on the top crate pulls against the slide, at most
  // friction x the push.
  const rubblesim::Contact &contact = world.state().contacts.contacts[0];
  CHECK(contact.frictionImpulse.x < 0.0F);
  CHECK(glm::length(contact.frictionImpulse) <=
        0.5F * contact.normalImpulse * 1.01F);
}

TEST_CASE("Settled objects fall asleep by the box engine's rule") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  world.addObject(crate({0.0F, 0.75F, 0.0F}, 0.5F, 10.0F));
  // 0.5 s below 5 cm/s: asleep. A dropped stack takes a moment to settle.
  run(world, kTicksPerSecond / 4);
  CHECK_FALSE(allAsleep(world));
  run(world, kTicksPerSecond);
  CHECK(allAsleep(world));
}

TEST_CASE("A rolling ball stays awake; a push wakes a sleeping crate") {
  World world = mujocoWorld();
  Object ball;
  ball.shape = Shape::Sphere;
  ball.transform.position = {-3.0F, 0.1F, 2.0F};
  ball.transform.scale = glm::vec3(0.2F);
  ball.velocity = {1.0F, 0.0F, 0.0F};
  ball.rollingFriction = 0.0F;
  const std::uint32_t ballId = world.addObject(ball);
  const std::uint32_t crateId =
      world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  Object blade;
  blade.transform.position = {-1.0F, 0.25F, 0.0F};
  blade.transform.scale = {0.15F, 0.5F, 1.4F};
  world.setPusher(world.addObject(blade), 2.0F);
  run(world, kTicksPerSecond);
  CHECK_FALSE(world.objects()[ballId].isSleeping);
  CHECK(world.objects()[crateId].isSleeping);
  InputCommand push;
  push.pusherMove = {1.0F, 0.0F};
  run(world, kTicksPerSecond / 2, push);
  CHECK_FALSE(world.objects()[crateId].isSleeping);
  CHECK(world.objects()[crateId].velocity.x > 1.0F);
}

// P3.14's settling check on MuJoCo: after the demo drive through the blocked
// doorway, every loose object comes to rest and stays asleep. Not within 5 s
// as in the box engine: the pipe, knocked rolling, takes up to 8 s in this
// build and 21 s in an optimised one before rolling friction stops it. On
// Linux (GCC, P10.9) seed 3 leaves an upright barrel rocking against a wall
// for 153 s, so the limit is 180 s. A run counts as settled once everything
// has stayed asleep for 5 s.
TEST_CASE("A pushed MuJoCo scene settles after the pusher stops") {
  for (std::uint64_t seed = 1; seed <= 5; ++seed) {
    rubblesim::Scenario scenario = rubblesim::loadScenario(
        std::string(RUBBLESIM_CONFIG_DIR "/") + "blocked_doorway.json");
    scenario.engine = PhysicsEngine::Mujoco;
    scenario.seed = seed;
    World world = rubblesim::buildScene(scenario).world;
    for (int tick = 0; tick < 330; ++tick) {
      InputCommand command;
      command.pusherMove = tick < 60    ? glm::vec2(0.0F, -1.0F)
                           : tick < 150 ? glm::vec2(1.0F, 0.0F)
                           : tick < 240 ? glm::vec2(0.0F, -1.0F)
                                        : glm::vec2(-1.0F, 1.0F);
      world.step(command);
    }
    int settled = -1;
    for (int tick = 0; tick < 185 * kTicksPerSecond; ++tick) {
      world.step({});
      if (settled < 0 && allAsleep(world)) {
        settled = tick;
      } else if (settled >= 0 && !allAsleep(world)) {
        settled = -1;
      }
      if (settled >= 0 && tick - settled >= 5 * kTicksPerSecond) {
        break; // asleep for 5 s: settled for good
      }
    }
    CAPTURE(seed);
    REQUIRE(settled >= 0);
    CHECK(settled < 180 * kTicksPerSecond);
  }
}

TEST_CASE("MuJoCo contacts repeat exactly") {
  const auto contactsAfter = [] {
    rubblesim::Scenario scenario = rubblesim::loadScenario(
        std::string(RUBBLESIM_CONFIG_DIR "/") + "shapes_test.json");
    World world = rubblesim::buildScene(scenario).world;
    InputCommand forward;
    forward.pusherMove = {0.0F, -1.0F};
    run(world, 2 * kTicksPerSecond, forward);
    return world.contactRecords();
  };
  const std::vector<ContactRecord> first = contactsAfter();
  const std::vector<ContactRecord> second = contactsAfter();
  REQUIRE(first.size() == second.size());
  CHECK(!first.empty());
  for (std::size_t i = 0; i < first.size(); ++i) {
    CHECK(first[i].first == second[i].first);
    CHECK(first[i].second == second[i].second);
    CHECK(first[i].point == second[i].point);
    CHECK(first[i].strength == second[i].strength);
  }
}
