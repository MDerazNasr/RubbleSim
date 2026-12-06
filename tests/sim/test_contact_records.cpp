#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

using rubblesim::ContactRecord;
using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

constexpr float kDt = 1.0F / 120.0F;

// No gravity and the floor far away: only the collision acts.
World emptySpace() {
  PhysicsSettings physics;
  physics.gravity = {0.0F, 0.0F, 0.0F};
  physics.floorHeight = -1000.0F;
  physics.sleep.enabled = false;
  return World(kDt, physics);
}

Object box(float x, float velocityX, float mass = 1.0F,
           float restitution = 0.0F) {
  Object object;
  object.transform.position = {x, 0.0F, 0.0F};
  object.velocity = {velocityX, 0.0F, 0.0F};
  object.mass = mass;
  object.restitution = restitution;
  return object;
}

// Steps until the first contact and returns its record.
ContactRecord firstHit(World &world) {
  for (int tick = 0; tick < 600; ++tick) {
    world.step({});
    if (!world.contactRecords().empty()) {
      return world.contactRecords().front();
    }
  }
  FAIL("no contact in 5 s");
  return {};
}

} // namespace

TEST_CASE("A head-on hit is recorded with its tick, pair, place and strength") {
  // Two 1 kg boxes closing at 2 m/s, no bounce: each must lose 1 m/s, so the
  // impulse is 1 kg x 1 m/s = 1 N s.
  World world = emptySpace();
  world.addObject(box(0.0F, 1.0F));
  world.addObject(box(1.5F, -1.0F));
  const ContactRecord hit = firstHit(world);

  CHECK(hit.tick == world.tick() - 1);
  CHECK(hit.first == 0);
  CHECK(hit.second == 1);
  CHECK(hit.normal == glm::vec3(1.0F, 0.0F, 0.0F));
  CHECK(hit.point.x == doctest::Approx(0.75F).epsilon(0.02));
  CHECK(hit.point.y == doctest::Approx(0.0F));
  CHECK(hit.relativeVelocity == glm::vec3(-2.0F, 0.0F, 0.0F));
  CHECK(closingSpeed(hit) == doctest::Approx(2.0F));
  CHECK(hit.strength == doctest::Approx(1.0F));
}

TEST_CASE("Strength grows with mass and speed") {
  // Into a static wall with no bounce: strength = mass x speed.
  for (const float mass : {1.0F, 4.0F}) {
    for (const float speed : {1.5F, 3.0F}) {
      World world = emptySpace();
      world.addObject(box(0.0F, speed, mass));
      Object wall = box(2.0F, 0.0F);
      wall.isStatic = true;
      world.addObject(wall);
      CAPTURE(mass);
      CAPTURE(speed);
      CHECK(firstHit(world).strength == doctest::Approx(mass * speed));
    }
  }
}

TEST_CASE("A bounce is a stronger hit than a dead stop") {
  // Restitution 0.5 at 3 m/s: from +3 to -1.5 m/s, 4.5 N s for 1 kg.
  World world = emptySpace();
  world.addObject(box(0.0F, 3.0F, 1.0F, 0.5F));
  Object wall = box(2.0F, 0.0F);
  wall.isStatic = true;
  world.addObject(wall);
  CHECK(firstHit(world).strength == doctest::Approx(4.5F));
}

TEST_CASE("A resting box presses with its weight every step") {
  // 3 kg resting on a crate: strength = 3 x 9.81 x dt per step, and they
  // aren't moving relative to each other.
  PhysicsSettings physics;
  physics.sleep.enabled = false; // measure the solver working every step
  World world(kDt, physics);
  Object bottom;
  bottom.transform.position = {0.0F, 0.5F, 0.0F};
  Object top = bottom;
  top.transform.position.y = 1.5F;
  top.mass = 3.0F;
  world.addObject(bottom);
  world.addObject(top);
  for (int i = 0; i < 240; ++i) {
    world.step({});
  }
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  CHECK(records[0].normal == glm::vec3(0.0F, 1.0F, 0.0F));
  CHECK(records[0].strength ==
        doctest::Approx(3.0F * 9.81F * kDt).epsilon(0.01));
  CHECK(closingSpeed(records[0]) < 0.01F);
}

TEST_CASE("Records follow the contacts one for one, in pair order") {
  World world =
      rubblesim::buildScene(
          rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/collision_test.json"))
          .world;
  CHECK(world.contactRecords().empty()); // nothing before the first step
  InputCommand forward;
  forward.pusherMove = {0.0F, -1.0F};
  for (int tick = 0; tick < 240; ++tick) {
    world.step(forward);
    const std::vector<ContactRecord> records = world.contactRecords();
    REQUIRE(records.size() == world.contacts().size());
    for (std::size_t i = 0; i < records.size(); ++i) {
      CHECK(records[i].tick == static_cast<std::uint64_t>(tick));
      CHECK(records[i].first == world.contacts()[i].first);
      CHECK(records[i].second == world.contacts()[i].second);
      CHECK(records[i].strength == world.contacts()[i].normalImpulse);
      CHECK(records[i].strength >= 0.0F);
    }
  }
}

TEST_CASE("The pusher's hits are recorded with the pusher as one of the pair") {
  World world;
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

  float strongest = 0.0F;
  for (int tick = 0; tick < 120; ++tick) {
    world.step(forward);
    for (const ContactRecord &record : world.contactRecords()) {
      CHECK(record.first == 0);
      CHECK(record.second == bladeId);
      strongest = std::max(strongest, record.strength);
    }
  }
  // The first hit takes the 25 kg crate from 0 to 2.2 m/s: about 55 N s.
  CHECK(strongest == doctest::Approx(25.0F * 2.2F).epsilon(0.05));
}

TEST_CASE("A sleeping stack keeps reporting the weight it carries") {
  // Asleep, the pair isn't solved any more, but it still presses as hard as
  // when it fell asleep: the record keeps that strength instead of dropping
  // to 0.
  World world;
  Object bottom;
  bottom.transform.position = {0.0F, 0.5F, 0.0F};
  Object top = bottom;
  top.transform.position.y = 1.5F;
  top.mass = 3.0F;
  world.addObject(bottom);
  world.addObject(top);
  for (int i = 0; i < 600; ++i) {
    world.step({});
  }
  REQUIRE(world.objects()[0].isSleeping);
  REQUIRE(world.objects()[1].isSleeping);
  const std::vector<ContactRecord> records = world.contactRecords();
  REQUIRE(records.size() == 1);
  CHECK(records[0].strength ==
        doctest::Approx(3.0F * 9.81F * kDt).epsilon(0.01));
  CHECK(records[0].relativeVelocity == glm::vec3(0.0F));
}

TEST_CASE("Closing speed counts only motion towards each other") {
  ContactRecord record;
  record.normal = {1.0F, 0.0F, 0.0F};
  record.relativeVelocity = {-2.0F, 3.0F, 0.0F}; // closing at 2, sliding at 3
  CHECK(closingSpeed(record) == doctest::Approx(2.0F));
  record.relativeVelocity = {0.0F, 3.0F, -1.0F}; // only sliding
  CHECK(closingSpeed(record) == 0.0F);
  record.relativeVelocity = {1.5F, 0.0F, 0.0F}; // moving apart
  CHECK(closingSpeed(record) == 0.0F);
}
