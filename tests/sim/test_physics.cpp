#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsSettings;
using rubblesim::World;

namespace {

constexpr float kDt = 1.0F / 120.0F;
constexpr float kG = 9.81F;

// A 1 m box whose centre is `height` above the floor's plane, so its bottom is
// at height - 0.5.
Object boxAt(float height, const glm::vec3 &velocity = {0.0F, 0.0F, 0.0F}) {
  Object object;
  object.transform.position = {0.0F, height, 0.0F};
  object.velocity = velocity;
  return object;
}

void run(World &world, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    world.step(InputCommand{});
  }
}

// Gravity and damping only: the floor far below, out of the way.
World openSky(float damping = 0.0F) {
  PhysicsSettings physics;
  physics.linearDamping = damping;
  physics.floorHeight = -1000.0F;
  return World(kDt, physics);
}

} // namespace

TEST_CASE("Gravity speeds a falling object up by g every second") {
  World world = openSky();
  world.addObject(boxAt(100.0F));
  run(world, 120);

  CHECK(world.objects()[0].velocity.y == doctest::Approx(-kG).epsilon(1e-4));
}

TEST_CASE("A falling object follows the semi-implicit Euler positions") {
  // Velocity first, then position with the new velocity. After n steps from
  // rest: v = -g n dt, and y has dropped g dt^2 (1 + 2 + ... + n) =
  // g dt^2 n (n + 1) / 2.
  World world = openSky();
  world.addObject(boxAt(100.0F));

  run(world, 1);
  // The very first step already moves it: explicit Euler would not.
  CHECK(world.objects()[0].transform.position.y ==
        doctest::Approx(100.0F - kG * kDt * kDt));

  run(world, 119);
  const float n = 120.0F;
  CHECK(world.objects()[0].transform.position.y ==
        doctest::Approx(100.0F - kG * kDt * kDt * n * (n + 1.0F) / 2.0F));
  // Close to the exact 1/2 g t^2 = 4.905 m: off by g dt t / 2 (about 4 cm).
  CHECK(100.0F - world.objects()[0].transform.position.y ==
        doctest::Approx(4.905F).epsilon(0.01));
}

TEST_CASE("Gravity acts the same on light and heavy objects") {
  World world = openSky();
  Object light = boxAt(100.0F);
  light.mass = 0.1F;
  Object heavy = boxAt(100.0F);
  heavy.mass = 500.0F;
  world.addObject(light);
  world.addObject(heavy);
  run(world, 60);

  CHECK(world.objects()[0].transform.position.y ==
        world.objects()[1].transform.position.y);
}

TEST_CASE("Damping slows an object by 1 / (1 + c dt) each step") {
  World world = openSky(1.0F);
  world.addObject(boxAt(100.0F, {2.0F, 0.0F, 0.0F}));

  run(world, 1);
  CHECK(world.objects()[0].velocity.x == doctest::Approx(2.0F / (1.0F + kDt)));

  // After one second: 2 / (1 + dt)^120 = 0.7388, close to 2 e^-1 = 0.7358,
  // what continuous damping would give.
  run(world, 119);
  CHECK(world.objects()[0].velocity.x ==
        doctest::Approx(0.7388F).epsilon(1e-3));
}

TEST_CASE("Without damping sideways speed is kept") {
  World world = openSky(0.0F);
  world.addObject(boxAt(100.0F, {2.0F, 0.0F, -1.0F}));
  run(world, 240);

  CHECK(world.objects()[0].velocity.x == 2.0F);
  CHECK(world.objects()[0].velocity.z == -1.0F);
}

TEST_CASE("A dropped box lands on the floor and stays there") {
  World world; // default physics: floor at 0
  world.addObject(boxAt(3.0F));
  run(world, 240); // two seconds: it lands after about 0.7 s

  const Object &box = world.objects()[0];
  CHECK(box.bounds.min.y == doctest::Approx(0.0F));
  CHECK(box.transform.position.y == doctest::Approx(0.5F));
  CHECK(box.velocity.y == 0.0F);

  // Resting: another 10 seconds change nothing.
  const glm::vec3 rest = box.transform.position;
  run(world, 1200);
  CHECK(world.objects()[0].transform.position == rest);
}

TEST_CASE("An object starting below the floor is lifted onto it") {
  World world;
  world.addObject(boxAt(-2.0F));
  run(world, 1);

  CHECK(world.objects()[0].bounds.min.y == doctest::Approx(0.0F));
}

TEST_CASE("The floor stops falling, not rising or sliding") {
  World world;
  // Resting on the floor, moving up and sideways.
  world.addObject(boxAt(0.5F, {1.0F, 3.0F, 0.0F}));
  run(world, 1);

  const Object &box = world.objects()[0];
  CHECK(box.velocity.y > 0.0F);
  CHECK(box.velocity.x == 1.0F);
  CHECK(box.transform.position.y > 0.5F);
}

TEST_CASE("The floor height is a setting") {
  PhysicsSettings physics;
  physics.floorHeight = 2.0F;
  World world(kDt, physics);
  world.addObject(boxAt(5.0F));
  run(world, 360);

  CHECK(world.objects()[0].bounds.min.y == doctest::Approx(2.0F));
}

TEST_CASE("Static, kinematic and sleeping objects ignore gravity") {
  World world;
  Object wall = boxAt(3.0F);
  wall.isStatic = true;
  // A sleeper wakes if nothing holds it up (P3.9), so this one rests on the
  // wall's top.
  Object sleeper = boxAt(4.0F);
  sleeper.isSleeping = true;
  world.addObject(wall);
  world.addObject(sleeper);
  world.addObject(boxAt(3.0F, {0.0F, 0.0F, 0.0F}));
  world.setPusher(2, 2.0F); // kinematic
  run(world, 120);

  CHECK(world.objects()[0].transform.position.y == 3.0F);
  CHECK(world.objects()[1].transform.position.y == 4.0F);
  CHECK(world.objects()[1].isSleeping);
  CHECK(world.objects()[2].transform.position.y == 3.0F);
  for (const Object &object : world.objects()) {
    CHECK(object.velocity.y == 0.0F);
  }
}

TEST_CASE("Every object's bounds follow its transform") {
  World world;
  Object tilted = boxAt(2.0F, {0.5F, 0.0F, 0.2F});
  tilted.transform.rotation =
      rubblesim::rotationFromEulerRadians({0.3F, 0.7F, -0.2F});
  tilted.transform.scale = {2.0F, 0.3F, 0.6F};
  world.addObject(tilted);
  Object wall = boxAt(0.5F);
  wall.isStatic = true;
  world.addObject(wall);

  // Right from creation, and after moving and landing.
  for (int ticks : {0, 30, 300}) {
    run(world, ticks);
    for (const Object &object : world.objects()) {
      const rubblesim::Aabb expected =
          rubblesim::aabbFromTransform(object.transform);
      CHECK(object.bounds.min == expected.min);
      CHECK(object.bounds.max == expected.max);
    }
  }
}

TEST_CASE("A scene takes its gravity and damping from the scenario") {
  rubblesim::Scenario scenario;
  scenario.gravity = {0.0F, -1.62F, 0.0F}; // the Moon
  scenario.linearDamping = 0.2F;
  World world = rubblesim::buildScene(scenario).world;

  CHECK(world.physics().gravity.y == -1.62F);
  CHECK(world.physics().linearDamping == 0.2F);
  CHECK(world.physics().floorHeight == 0.0F);
}

TEST_CASE("Everything in the drop test lands and rests on the floor") {
  World world =
      rubblesim::buildScene(
          rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/drop_test.json"))
          .world;
  run(world, 360); // three seconds

  int landed = 0;
  for (const Object &object : world.objects()) {
    if (object.isStatic) {
      continue;
    }
    CHECK(object.bounds.min.y == doctest::Approx(0.0F));
    CHECK(object.velocity.y == doctest::Approx(0.0F)); // rounding: ~1e-9
    ++landed;
  }
  CHECK(landed == 5);
}
