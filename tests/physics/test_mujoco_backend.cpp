// P4.7: worlds stepped by MuJoCo. Results come back into RubbleSim's objects:
// positions, rotations, velocities and spins; the pusher follows commands.
#include "rubblesim/physics/MujocoBackend.h"
#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstring>
#include <string>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsEngine;
using rubblesim::Shape;
using rubblesim::World;

namespace {

constexpr float kStep = 1.0F / 120.0F;
constexpr int kTicksPerSecond = 120;

World mujocoWorld() {
  rubblesim::PhysicsSettings settings;
  settings.engine = PhysicsEngine::Mujoco;
  return World(kStep, settings);
}

Object ball(const glm::vec3 &position, float diameter = 0.2F) {
  Object object;
  object.shape = Shape::Sphere;
  object.transform.position = position;
  object.transform.scale = glm::vec3(diameter);
  return object;
}

InputCommand move(float x, float z) {
  InputCommand command;
  command.pusherMove = {x, z};
  return command;
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int tick = 0; tick < ticks; ++tick) {
    world.step(command);
  }
}

rubblesim::Scene loaded(const std::string &file) {
  return rubblesim::buildScene(
      rubblesim::loadScenario(std::string(RUBBLESIM_CONFIG_DIR "/") + file));
}

// Every byte of every object: equal only if the runs are identical.
bool sameBytes(const World &a, const World &b) {
  return a.objects().size() == b.objects().size() &&
         std::memcmp(a.objects().data(), b.objects().data(),
                     a.objects().size() * sizeof(Object)) == 0;
}

} // namespace

TEST_CASE("A ball falls as gravity says") {
  World world = mujocoWorld();
  world.addObject(ball({0.0F, 20.0F, 0.0F}));
  run(world, kTicksPerSecond);
  // After 1 s: 4.9 m lower and falling at 9.81 m/s. MuJoCo, like the box
  // engine, updates velocity before position, so it falls one of its own
  // steps' worth further: 0.5 g t (t + h), h = dt / substeps. (Reading
  // MuJoCo's world poses instead of its joint positions gives 0.5 g t (t - h).)
  const float h = kStep / static_cast<float>(rubblesim::kMujocoSubsteps);
  const Object &fallen = world.objects()[0];
  CHECK(fallen.velocity.y == doctest::Approx(-9.81F).epsilon(1e-4));
  CHECK(20.0F - fallen.transform.position.y ==
        doctest::Approx(0.5F * 9.81F * (1.0F + h)).epsilon(1e-5));
  CHECK(fallen.transform.position.x == 0.0F);
  CHECK(fallen.bounds.max.y - fallen.bounds.min.y ==
        doctest::Approx(0.2F)); // bounds kept up to date
}

// The textbook check from the P4.1 trial, now through RubbleSim's objects: a
// solid ball launched sliding settles into rolling at 5/7 of its speed, and
// its spin comes back about the right axis, in world axes.
TEST_CASE("A sliding ball spins up and rolls at 5/7 of its speed") {
  World world = mujocoWorld();
  Object launched = ball({0.0F, 0.1F, 0.0F});
  launched.velocity = {2.0F, 0.0F, 0.0F};
  launched.rollingFriction = 0.0F; // nothing slows the rolling
  // Turned to start with, so its own axes aren't the world's: the spin must
  // still come back in world axes.
  launched.transform.rotation =
      rubblesim::rotationFromEulerRadians({glm::half_pi<float>(), 0.4F, 0.0F});
  world.addObject(launched);
  run(world, kTicksPerSecond);
  const Object &rolling = world.objects()[0];
  CHECK(rolling.velocity.x ==
        doctest::Approx(2.0F * 5.0F / 7.0F).epsilon(0.01));
  // Rolling along +x with y up: the spin points along -z, at speed / radius.
  CHECK(rolling.angularVelocity.z ==
        doctest::Approx(-rolling.velocity.x / 0.1F).epsilon(0.01));
  CHECK(std::abs(rolling.angularVelocity.x) < 0.01F);
  CHECK(std::abs(rolling.angularVelocity.y) < 0.01F);
  // And the rotation turned with it: it has rolled most of a metre.
  CHECK(rolling.transform.rotation != launched.transform.rotation);
}

TEST_CASE("Rolling friction brings a rolling ball to rest") {
  World world = mujocoWorld();
  Object launched = ball({0.0F, 0.1F, 0.0F});
  launched.velocity = {2.0F, 0.0F, 0.0F};
  launched.rollingFriction = 0.02F;
  world.addObject(launched);
  run(world, 10 * kTicksPerSecond);
  CHECK(glm::length(world.objects()[0].velocity) < 0.01F);
}

TEST_CASE("A crate dropped tilted lands flat on a face") {
  World world = mujocoWorld();
  Object crate;
  crate.transform.position = {0.0F, 1.0F, 0.0F};
  crate.transform.scale = glm::vec3(0.5F);
  crate.transform.rotation =
      rubblesim::rotationFromEulerRadians({0.5F, 0.3F, 0.2F});
  world.addObject(crate);
  run(world, 3 * kTicksPerSecond);
  const Object &landed = world.objects()[0];
  // Resting on a face: its centre half a side up, and one of its own axes
  // pointing straight up.
  CHECK(landed.transform.position.y == doctest::Approx(0.25F).epsilon(0.02));
  float mostUpright = 0.0F;
  for (const glm::vec3 &axis :
       {glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F),
        glm::vec3(0.0F, 0.0F, 1.0F)}) {
    mostUpright =
        std::max(mostUpright, std::abs((landed.transform.rotation * axis).y));
  }
  CHECK(mostUpright > 0.999F);
}

TEST_CASE("The shapes scene stands still until pushed") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  REQUIRE(scene.world.engine() == PhysicsEngine::Mujoco);
  const std::vector<Object> start = scene.world.objects();
  run(scene.world, 2 * kTicksPerSecond);
  for (const Object &object : scene.world.objects()) {
    CAPTURE(object.id);
    // Nothing drifts more than a few millimetres as contacts settle; the
    // ball on the crates stays balanced.
    CHECK(glm::length(object.transform.position -
                      start[object.id].transform.position) < 0.005F);
  }
}

TEST_CASE("The pusher drives at the commanded speed and turns to face it") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  World &world = scene.world;
  const std::uint32_t blade = world.pusher()->objectId;
  // Drive right (+x) for half a second, clear of everything.
  run(world, kTicksPerSecond / 2, move(1.0F, 0.0F));
  const Object &moved = world.objects()[blade];
  CHECK(moved.velocity.x == doctest::Approx(2.0F).epsilon(0.01));
  CHECK(std::abs(moved.velocity.z) < 0.01F);
  const glm::vec3 front =
      moved.transform.rotation * glm::vec3(0.0F, 0.0F, -1.0F);
  CHECK(front.x == doctest::Approx(1.0F).epsilon(0.001));
  // It stays upright at its height.
  CHECK(moved.transform.position.y == doctest::Approx(0.25F));
  // Standing still stops it.
  run(world, kTicksPerSecond / 4);
  CHECK(glm::length(world.objects()[blade].velocity) < 0.01F);
}

// Headings jump from +180 to -180 degrees when the drive direction crosses
// straight towards +z. The blade must turn the few degrees between them, not
// swing all the way round the other way.
TEST_CASE("The pusher turns the short way across 180 degrees") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  World &world = scene.world;
  const std::uint32_t blade = world.pusher()->objectId;
  // Short drives, as the near wall is only 1 m away. First turn round to
  // face just left of +z (heading just under 180 degrees), standing still.
  run(world, kTicksPerSecond / 2, move(-0.01F, 0.1F));
  run(world, 1);
  float fastestTurn = 0.0F;
  for (int tick = 0; tick < 30; ++tick) {
    world.step(move(0.1F, 1.0F)); // heading just over -180
    fastestTurn = std::max(fastestTurn,
                           glm::length(world.objects()[blade].angularVelocity));
  }
  // An 11 degree turn, not 349: never fast, and it ends facing the drive.
  CHECK(fastestTurn < 3.0F);
  const glm::vec3 front =
      world.objects()[blade].transform.rotation * glm::vec3(0.0F, 0.0F, -1.0F);
  CHECK(glm::dot(front, glm::normalize(glm::vec3(0.1F, 0.0F, 1.0F))) > 0.999F);
}

TEST_CASE("Walls stop the pusher") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  World &world = scene.world;
  const std::uint32_t blade = world.pusher()->objectId;
  // Down to the near wall at z = +4 (the arena is 8 m deep), clear of the
  // objects, and keep driving into it for two more seconds.
  run(world, 3 * kTicksPerSecond, move(0.0F, 1.0F));
  const Object &stopped = world.objects()[blade];
  // The wall starts 1 cm outside the arena (SceneBuilder).
  CHECK(stopped.bounds.max.z < 4.01F + 0.01F);
  CHECK(stopped.bounds.max.z > 3.95F);
  CHECK(std::abs(stopped.velocity.z) < 0.05F);
}

TEST_CASE("A crate pinned against a wall stops the pusher") {
  World world = mujocoWorld();
  Object wall;
  wall.isStatic = true;
  wall.transform.position = {3.1F, 0.5F, 0.0F};
  wall.transform.scale = {0.2F, 1.0F, 4.0F};
  world.addObject(wall);
  Object crate;
  crate.transform.position = {1.5F, 0.3F, 0.0F};
  crate.transform.scale = glm::vec3(0.6F);
  crate.mass = 20.0F;
  const std::uint32_t crateId = world.addObject(crate);
  Object blade;
  blade.transform.position = {0.0F, 0.25F, 0.0F};
  blade.transform.scale = {0.15F, 0.5F, 1.4F}; // facing +x
  const std::uint32_t bladeId = world.addObject(blade);
  world.setPusher(bladeId, 2.0F);
  run(world, 3 * kTicksPerSecond, move(1.0F, 0.0F));
  // The crate ends against the wall's face (x = 3.0), not inside it, and
  // the blade against the crate.
  const Object &pinned = world.objects()[crateId];
  CHECK(pinned.bounds.max.x == doctest::Approx(3.0F).epsilon(0.005));
  CHECK(pinned.transform.position.y == doctest::Approx(0.3F).epsilon(0.02));
  CHECK(world.objects()[bladeId].bounds.max.x ==
        doctest::Approx(pinned.bounds.min.x).epsilon(0.01));
  CHECK(std::abs(world.objects()[bladeId].velocity.x) < 0.05F);
}

TEST_CASE("The same MuJoCo run twice is identical, byte for byte") {
  rubblesim::Scene first = loaded("shapes_test.json");
  rubblesim::Scene second = loaded("shapes_test.json");
  for (int tick = 0; tick < 4 * kTicksPerSecond; ++tick) {
    const InputCommand command =
        tick < 2 * kTicksPerSecond ? move(0.0F, -1.0F) : move(-1.0F, 0.0F);
    first.world.step(command);
    second.world.step(command);
  }
  CHECK(sameBytes(first.world, second.world));
}

// A copy of a world copies MuJoCo's own state too, so it carries on exactly
// as the original does.
TEST_CASE("A copied MuJoCo world carries on exactly like the original") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  run(scene.world, kTicksPerSecond, move(0.0F, -1.0F));
  World copy = scene.world;
  run(scene.world, kTicksPerSecond, move(0.0F, -1.0F));
  run(copy, kTicksPerSecond, move(0.0F, -1.0F));
  CHECK(sameBytes(scene.world, copy));
}

TEST_CASE("Restoring a snapshot reloads MuJoCo from it") {
  rubblesim::Scene scene = loaded("shapes_test.json");
  World &world = scene.world;
  run(world, kTicksPerSecond / 2, move(0.0F, -1.0F));
  const rubblesim::WorldState snapshot = world.state();
  run(world, kTicksPerSecond, move(0.0F, -1.0F));
  world.restore(snapshot);
  world.step({});
  // Carries on from the snapshot, not from where it was: the blade is one
  // step's drift from the snapshot's place, not 2 m further on.
  const std::uint32_t blade = world.pusher()->objectId;
  CHECK(glm::length(world.objects()[blade].transform.position -
                    snapshot.objects[blade].transform.position) < 0.05F);
  // Two worlds restored from the same snapshot agree byte for byte.
  World other = scene.world;
  other.restore(snapshot);
  world.restore(snapshot);
  run(world, kTicksPerSecond, move(-1.0F, 0.0F));
  run(other, kTicksPerSecond, move(-1.0F, 0.0F));
  CHECK(sameBytes(world, other));
}

TEST_CASE("Objects added or changed between steps are picked up") {
  World world = mujocoWorld();
  world.addObject(ball({0.0F, 0.1F, 0.0F}));
  run(world, 10);
  // A second ball, dropped in after MuJoCo's model was built.
  const std::uint32_t added = world.addObject(ball({2.0F, 1.0F, 0.0F}));
  run(world, kTicksPerSecond);
  CHECK(world.objects()[added].transform.position.y ==
        doctest::Approx(0.1F).epsilon(0.02));
  // A velocity set by hand between steps is used.
  rubblesim::WorldState changed = world.state();
  changed.objects[0].velocity = {0.0F, 0.0F, 1.0F};
  world.restore(changed);
  world.step({});
  // Not quite 1: the floor's friction already drags the ball and starts it
  // spinning (it would settle at 5/7). Not reloaded, it would be still.
  CHECK(world.objects()[0].velocity.z > 0.8F);
}

// The box engine's "nothing leaves the arena" check (P3.14), on MuJoCo: 10 s
// of erratic driving in three scenes. MuJoCo must never blow up (the backend
// throws if it does) and every loose object must stay inside the walls.
TEST_CASE("MuJoCo stays stable and inside the arena however the pusher "
          "drives") {
  for (const char *file :
       {"shapes_test.json", "blocked_doorway.json", "collision_test.json"}) {
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
      rubblesim::Scenario scenario =
          rubblesim::loadScenario(std::string(RUBBLESIM_CONFIG_DIR "/") + file);
      scenario.engine = PhysicsEngine::Mujoco;
      scenario.seed = seed;
      World world = rubblesim::buildScene(scenario).world;
      const float maxX = scenario.arena.width / 2.0F + 0.016F;
      const float maxZ = scenario.arena.depth / 2.0F + 0.016F;
      rubblesim::Random drive(seed);
      InputCommand command;
      CAPTURE(file);
      CAPTURE(seed);
      for (int tick = 0; tick < 10 * kTicksPerSecond; ++tick) {
        if (tick % 30 == 0) {
          command =
              move(drive.uniform(-1.0F, 1.0F), drive.uniform(-1.0F, 1.0F));
        }
        REQUIRE_NOTHROW(world.step(command));
      }
      for (const Object &object : world.objects()) {
        if (object.isStatic) {
          continue;
        }
        CAPTURE(object.id);
        const glm::vec3 &position = object.transform.position;
        CHECK(std::isfinite(position.x));
        CHECK(std::abs(position.x) < maxX);
        CHECK(std::abs(position.z) < maxZ);
        CHECK(position.y > -0.01F);
      }
    }
  }
}
