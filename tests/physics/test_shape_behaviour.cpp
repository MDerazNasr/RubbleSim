// P4.10: everyday shapes behave like the real thing on MuJoCo. Each test is a
// small experiment with a textbook answer or a clear yes/no:
// - a ball rolls and slows by rolling friction (and the distance matches the
//   formula);
// - a ball balanced on a crate stays there until the crate is pushed, then
//   rolls off;
// - a pipe rolls when pushed across its length, slides and stops when pushed
//   along it;
// - crates stack and stay stacked;
// - the same run twice is identical, bit for bit, every tick.
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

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
constexpr float kGravity = 9.81F;

World mujocoWorld() {
  rubblesim::PhysicsSettings settings;
  settings.engine = PhysicsEngine::Mujoco;
  return World(kStep, settings);
}

Object ball(const glm::vec3 &position, float diameter, float mass) {
  Object object;
  object.shape = Shape::Sphere;
  object.transform.position = position;
  object.transform.scale = glm::vec3(diameter);
  object.mass = mass;
  return object;
}

Object crate(const glm::vec3 &position, float size, float mass) {
  Object object;
  object.transform.position = position;
  object.transform.scale = glm::vec3(size);
  object.mass = mass;
  return object;
}

// A pipe 1 m long and 0.2 m across, lying on the floor along x (a cylinder
// stands along y; turned a quarter turn about z it lies down).
Object pipe() {
  Object object;
  object.shape = Shape::Cylinder;
  object.transform.position = {0.0F, 0.1F, 0.0F};
  object.transform.scale = {0.2F, 1.0F, 0.2F};
  object.transform.rotation =
      glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F));
  object.mass = 8.0F;
  return object;
}

void run(World &world, int ticks, const InputCommand &command = {}) {
  for (int tick = 0; tick < ticks; ++tick) {
    world.step(command);
  }
}

// Rolls a ball already rolling at `speed` (spinning to match, so it doesn't
// slide first) until it stops; returns how far it went, and how fast it
// slowed down between 1 s and 2.5 s (m/s per second).
float rollingDistance(float rollingFriction, float speed, float &slowing) {
  World world = mujocoWorld();
  constexpr float diameter = 0.22F;
  Object rolling = ball({0.0F, diameter / 2.0F, 0.0F}, diameter, 0.4F);
  rolling.rollingFriction = rollingFriction;
  rolling.velocity = {speed, 0.0F, 0.0F};
  // Rolling along +x without sliding: spin about -z at v / r.
  rolling.angularVelocity = {0.0F, 0.0F, -speed / (diameter / 2.0F)};
  world.addObject(rolling);
  float previousSpeed = speed;
  float atOne = 0.0F;
  float atLater = 0.0F;
  for (int tick = 1; tick <= 30 * kTicksPerSecond; ++tick) {
    world.step({});
    const float now = glm::length(world.objects()[0].velocity);
    atOne = tick == kTicksPerSecond ? now : atOne;
    atLater = tick == 5 * kTicksPerSecond / 2 ? now : atLater;
    // It only ever slows down.
    REQUIRE(now <= previousSpeed + 1e-3F);
    previousSpeed = now;
    if (now < 0.01F) {
      break;
    }
  }
  slowing = (atOne - atLater) / 1.5F;
  return world.objects()[0].transform.position.x;
}

} // namespace

// Rolling friction is a torque against the spin of at most mu_roll x N. For
// a solid ball (I = 2/5 m r^2) that slows it by a = mu_roll g / (r (1 + 2/5)),
// so from speed v it rolls v^2 / (2 a). MuJoCo's contacts are slightly soft,
// so it slows about 4% less than that while rolling and creeps for a moment
// at the very end: about 9% further in all.
TEST_CASE("A rolling ball slows down and stops where the formula says") {
  constexpr float speed = 2.0F;
  constexpr float radius = 0.11F;
  constexpr float rollingFriction = 0.005F;
  const float expected = rollingFriction * kGravity / (radius * 1.4F);
  float slowing = 0.0F;
  const float distance = rollingDistance(rollingFriction, speed, slowing);
  CHECK(slowing == doctest::Approx(expected).epsilon(0.05));
  CHECK(distance ==
        doctest::Approx(speed * speed / (2.0F * expected)).epsilon(0.12));

  // Twice the rolling friction: half as far.
  float slowingRougher = 0.0F;
  const float rougher =
      rollingDistance(2.0F * rollingFriction, speed, slowingRougher);
  CHECK(slowingRougher == doctest::Approx(2.0F * slowing).epsilon(0.05));
  CHECK(rougher == doctest::Approx(distance / 2.0F).epsilon(0.1));
}

// The P4.5 vision: a ball on a crate rolls off when the crate is pushed. The
// blade is lower than the crate so the ball can't end up resting on it.
TEST_CASE("A ball balanced on a crate rolls off when the crate is pushed") {
  const auto ballHeightAfter = [](bool push) {
    World world = mujocoWorld();
    world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
    const std::uint32_t top =
        world.addObject(ball({0.0F, 0.6F, 0.0F}, 0.2F, 0.4F));
    Object blade;
    blade.transform.position = {-0.6F, 0.15F, 0.0F};
    blade.transform.scale = {0.15F, 0.3F, 1.4F};
    world.setPusher(world.addObject(blade), 2.0F);
    InputCommand forward;
    forward.pusherMove = {push ? 1.0F : 0.0F, 0.0F};
    run(world, 3 * kTicksPerSecond / 2, forward);
    run(world, 3 * kTicksPerSecond);
    return world.objects()[top].transform.position.y;
  };
  // Left alone it stays balanced on top (centre at 0.5 + 0.1).
  CHECK(ballHeightAfter(false) == doctest::Approx(0.6F).epsilon(0.01));
  // Pushed, the crate moves out from under it: it ends below the top.
  CHECK(ballHeightAfter(true) < 0.45F);
}

// A solid cylinder launched sliding across its length spins up until it
// rolls at v / (1 + 1/2) = 2/3 of its speed (I = 1/2 m r^2), then rolls on.
// Launched along its length it can't roll that way: it slides and friction
// stops it within v^2 / (2 mu g).
TEST_CASE("A pipe rolls across its length and slides along it") {
  constexpr float speed = 2.0F;
  World across = mujocoWorld();
  Object rolling = pipe();
  rolling.velocity = {0.0F, 0.0F, speed}; // across: the pipe lies along x
  across.addObject(rolling);
  World along = mujocoWorld();
  Object sliding = pipe();
  sliding.velocity = {speed, 0.0F, 0.0F};
  along.addObject(sliding);

  run(across, kTicksPerSecond);
  run(along, kTicksPerSecond);
  const Object &roller = across.objects()[0];
  CHECK(roller.velocity.z ==
        doctest::Approx(speed * 2.0F / 3.0F).epsilon(0.03));
  // Rolling, spinning about its own axis (world x) at v / r.
  CHECK(roller.angularVelocity.x ==
        doctest::Approx(roller.velocity.z / 0.1F).epsilon(0.03));
  const Object &slider = along.objects()[0];
  CHECK(glm::length(slider.velocity) < 0.01F);
  CHECK(slider.transform.position.x ==
        doctest::Approx(speed * speed / (2.0F * 0.5F * kGravity)).epsilon(0.1));

  run(across, 2 * kTicksPerSecond);
  // Three seconds in, still rolling, far past where the slider stopped.
  CHECK(roller.transform.position.z > 3.0F);
  CHECK(roller.velocity.z > 1.0F);
}

// Five crates stacked: they settle and stay put for 10 s, level and in line.
TEST_CASE("Crates stack and stay stacked") {
  World world = mujocoWorld();
  for (int level = 0; level < 5; ++level) {
    world.addObject(crate(
        {0.0F, 0.25F + 0.5F * static_cast<float>(level), 0.0F}, 0.5F, 10.0F));
  }
  run(world, 10 * kTicksPerSecond);
  for (const Object &object : world.objects()) {
    CAPTURE(object.id);
    CHECK(std::abs(object.transform.position.x) < 0.005F);
    CHECK(std::abs(object.transform.position.z) < 0.005F);
    CHECK(object.transform.position.y ==
          doctest::Approx(0.25F + 0.5F * static_cast<float>(object.id))
              .epsilon(0.01));
    // Still level: its up axis still points up.
    const glm::vec3 up = object.transform.rotation * glm::vec3(0, 1, 0);
    CHECK(up.y > 0.9999F);
  }
}

TEST_CASE("A crate dropped onto another lands on top, level") {
  World world = mujocoWorld();
  world.addObject(crate({0.0F, 0.25F, 0.0F}, 0.5F, 20.0F));
  const std::uint32_t dropped =
      world.addObject(crate({0.1F, 1.5F, 0.05F}, 0.5F, 10.0F));
  run(world, 3 * kTicksPerSecond);
  const Object &top = world.objects()[dropped];
  CHECK(top.transform.position.y == doctest::Approx(0.75F).epsilon(0.01));
  CHECK(top.transform.position.x == doctest::Approx(0.1F).epsilon(0.05));
  CHECK((top.transform.rotation * glm::vec3(0, 1, 0)).y > 0.9999F);
}

namespace {

// Every number that describes where the objects are and how they move.
bool sameBits(const std::vector<Object> &a, const std::vector<Object> &b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    const auto same = [](const auto &x, const auto &y) {
      return std::memcmp(&x, &y, sizeof(x)) == 0;
    };
    if (!same(a[i].transform.position, b[i].transform.position) ||
        !same(a[i].transform.rotation, b[i].transform.rotation) ||
        !same(a[i].velocity, b[i].velocity) ||
        !same(a[i].angularVelocity, b[i].angularVelocity) ||
        a[i].isSleeping != b[i].isSleeping) {
      return false;
    }
  }
  return true;
}

} // namespace

// The shapes scene with a drive that knocks into everything, twice side by
// side: every object identical to the last bit at every one of 1,200 ticks.
TEST_CASE("The shapes scene run twice is identical at every tick") {
  const auto load = [] {
    rubblesim::Scenario scenario = rubblesim::loadScenario(
        std::string(RUBBLESIM_CONFIG_DIR "/") + "shapes_test.json");
    return rubblesim::buildScene(scenario).world;
  };
  World first = load();
  World second = load();
  int differing = 0;
  for (int tick = 0; tick < 10 * kTicksPerSecond; ++tick) {
    InputCommand command;
    const int phase = tick / 120;
    command.pusherMove = phase % 3 == 0   ? glm::vec2(0.0F, -1.0F)
                         : phase % 3 == 1 ? glm::vec2(1.0F, 0.3F)
                                          : glm::vec2(-1.0F, 0.6F);
    first.step(command);
    second.step(command);
    differing += sameBits(first.objects(), second.objects()) ? 0 : 1;
  }
  CHECK(differing == 0);
}
