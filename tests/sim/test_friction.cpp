#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstring>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

constexpr float kG = 9.81F;

// A 1 m crate resting on the floor, sliding at `speed` along x.
Object slidingCrate(float speed, float friction = 0.5F, float mass = 10.0F) {
  Object object;
  object.transform.position = {0.0F, 0.5F, 0.0F};
  object.velocity = {speed, 0.0F, 0.0F};
  object.friction = friction;
  object.mass = mass;
  return object;
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int i = 0; i < ticks; ++i) {
    world.step(command);
  }
}

// Settings with the floor's friction set; no damping.
World worldWithFloorFriction(float floorFriction,
                             const glm::vec3 &gravity = {0.0F, -kG, 0.0F}) {
  PhysicsSettings physics;
  physics.gravity = gravity;
  physics.solver.floorFriction = floorFriction;
  return World(1.0F / 120.0F, physics);
}

} // namespace

TEST_CASE("A sliding crate stops after v^2 / (2 mu g)") {
  // mu = sqrt(0.5 x 0.5) = 0.5: it slows by mu g = 4.9 m/s^2 and stops after
  // 2^2 / (2 x 4.9) = 0.41 m.
  World world = worldWithFloorFriction(0.5F);
  world.addObject(slidingCrate(2.0F));
  run(world, 240);

  const Object &crate = world.objects()[0];
  CHECK(crate.velocity.x == doctest::Approx(0.0F));
  CHECK(crate.transform.position.x ==
        doctest::Approx(4.0F / (2.0F * 0.5F * kG)).epsilon(0.03));
}

TEST_CASE("Friction slows sliding steadily and never pushes it backwards") {
  World world = worldWithFloorFriction(0.5F);
  world.addObject(slidingCrate(2.0F));
  float previous = 2.0F;
  for (int tick = 0; tick < 120; ++tick) {
    world.step({});
    const float speed = world.objects()[0].velocity.x;
    CHECK(speed >= 0.0F);
    CHECK(speed <= previous);
    previous = speed;
  }
  CHECK(previous == 0.0F);
}

TEST_CASE("Heavy and light crates stop in the same distance") {
  // Friction grows with weight, so the deceleration mu g doesn't depend on
  // mass.
  World world = worldWithFloorFriction(0.5F);
  world.addObject(slidingCrate(2.0F, 0.5F, 1.0F));
  Object heavy = slidingCrate(2.0F, 0.5F, 500.0F);
  heavy.transform.position.z = 3.0F;
  world.addObject(heavy);
  run(world, 240);

  CHECK(world.objects()[0].transform.position.x ==
        doctest::Approx(world.objects()[1].transform.position.x));
}

TEST_CASE("Without friction a crate slides on") {
  World world = worldWithFloorFriction(0.0F);
  world.addObject(slidingCrate(2.0F, 0.0F));
  run(world, 120);
  CHECK(world.objects()[0].velocity.x == doctest::Approx(2.0F));
}

TEST_CASE("On a slope a crate holds if mu > tan(angle) and slides if not") {
  // Tilting gravity by 20 degrees is the same as tilting the floor:
  // tan(20) = 0.36.
  const float angle = 20.0F * glm::pi<float>() / 180.0F;
  const glm::vec3 slopeGravity{kG * std::sin(angle), -kG * std::cos(angle),
                               0.0F};

  SUBCASE("mu 0.5 holds") {
    World world = worldWithFloorFriction(0.5F, slopeGravity);
    world.addObject(slidingCrate(0.0F, 0.5F));
    run(world, 240);
    CHECK(std::abs(world.objects()[0].transform.position.x) < 0.001F);
  }
  SUBCASE("mu 0.2 slides, accelerating at g (sin - mu cos)") {
    World world = worldWithFloorFriction(0.2F, slopeGravity);
    world.addObject(slidingCrate(0.0F, 0.2F));
    run(world, 120);
    CHECK(world.objects()[0].velocity.x ==
          doctest::Approx(kG * (std::sin(angle) - 0.2F * std::cos(angle)))
              .epsilon(0.02));
  }
}

TEST_CASE("A box on a moving box is carried along by friction") {
  World world = worldWithFloorFriction(0.0F); // the bottom box slides freely
  Object bottom = slidingCrate(1.0F, 0.5F);
  bottom.transform.scale = {3.0F, 1.0F, 3.0F};
  world.addObject(bottom);
  Object top;
  top.transform.position = {0.0F, 1.5F, 0.0F};
  top.friction = 0.5F;
  world.addObject(top);
  run(world, 60);

  // Momentum is shared: the top box (1 kg) is dragged up to the bottom box's
  // speed and they move together.
  const float bottomSpeed = world.objects()[0].velocity.x;
  const float topSpeed = world.objects()[1].velocity.x;
  CHECK(topSpeed > 0.5F);
  CHECK(topSpeed == doctest::Approx(bottomSpeed).epsilon(0.01));

  SUBCASE("unless the top is frictionless") {
    World slippery = worldWithFloorFriction(0.0F);
    slippery.addObject(bottom);
    top.friction = 0.0F;
    slippery.addObject(top);
    run(slippery, 60);
    CHECK(slippery.objects()[1].velocity.x == doctest::Approx(0.0F));
  }
}

TEST_CASE("A pushed crate stops soon after the pusher stops") {
  World world; // default floor friction 0.5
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
  run(world, 120, forward);
  const float whenStopped = world.objects()[0].transform.position.z;
  run(world, 240); // pusher stopped

  const Object &after = world.objects()[0];
  CHECK(after.velocity.z == doctest::Approx(0.0F));
  // It slides on less than v^2 / (2 mu g) = 2.2^2 / 9.8 = 0.5 m.
  CHECK(whenStopped - after.transform.position.z < 0.55F);
}

TEST_CASE("Friction is warm-started and recorded on the contact") {
  World world = worldWithFloorFriction(0.0F);
  Object bottom = slidingCrate(1.0F, 0.5F);
  bottom.transform.scale = {3.0F, 1.0F, 3.0F};
  world.addObject(bottom);
  Object top;
  top.transform.position = {0.0F, 1.5F, 0.0F};
  top.friction = 0.5F;
  world.addObject(top);
  run(world, 1);

  REQUIRE(world.contacts().size() == 1);
  const rubblesim::Contact &contact = world.contacts()[0];
  // Within the Coulomb limit, and across the normal.
  CHECK(glm::length(contact.frictionImpulse) <=
        0.5F * contact.normalImpulse + 1e-6F);
  CHECK(glm::dot(contact.frictionImpulse, contact.normal) ==
        doctest::Approx(0.0F));
  CHECK(contact.frictionImpulse.x > 0.0F); // drags the top box forward
}

TEST_CASE("A stack on a slope doesn't creep, thanks to warm-started friction") {
  // Starting friction from last step's impulse holds the stack exactly; from
  // zero each step, it creeps about 3 cm downhill in 10 s.
  const float angle = 20.0F * glm::pi<float>() / 180.0F;
  World world = worldWithFloorFriction(
      0.5F, {kG * std::sin(angle), -kG * std::cos(angle), 0.0F});
  for (int i = 0; i < 3; ++i) {
    Object box = slidingCrate(0.0F, 0.5F);
    box.transform.position.y += static_cast<float>(i);
    world.addObject(box);
  }
  run(world, 1200);
  for (const Object &box : world.objects()) {
    CHECK(std::abs(box.transform.position.x) < 0.001F);
  }
}
