#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::pusherHeading;
using rubblesim::pusherVelocity;
using rubblesim::World;

namespace {

InputCommand move(float x, float z) {
  InputCommand command;
  command.pusherMove = {x, z};
  return command;
}

// A world whose only object, id 0, is a pusher with the given top speed.
World worldWithPusher(float maxSpeed) {
  World world;
  world.addObject(Object{});
  world.setPusher(0, maxSpeed);
  return world;
}

} // namespace

TEST_CASE("Full stick drives at the top speed") {
  const glm::vec3 velocity = pusherVelocity({1.0F, 0.0F}, 2.0F);

  CHECK(velocity.x == doctest::Approx(2.0F));
  CHECK(velocity.y == 0.0F);
  CHECK(velocity.z == 0.0F);
}

TEST_CASE("Half stick drives at half speed") {
  CHECK(pusherVelocity({0.0F, -0.5F}, 2.0F).z == doctest::Approx(-1.0F));
}

TEST_CASE("No command can exceed the top speed") {
  const glm::vec3 velocity = pusherVelocity({30.0F, 40.0F}, 2.0F);

  CHECK(glm::length(velocity) == doctest::Approx(2.0F));
  CHECK(velocity.x == doctest::Approx(1.2F)); // still 3 : 4
}

TEST_CASE("The blade turns to face the way it moves") {
  const float pi = glm::pi<float>();

  CHECK(pusherHeading({0.0F, -1.0F}, 1.0F) == doctest::Approx(0.0F));
  CHECK(pusherHeading({-1.0F, 0.0F}, 0.0F) == doctest::Approx(pi / 2.0F));
  CHECK(pusherHeading({1.0F, 0.0F}, 0.0F) == doctest::Approx(-pi / 2.0F));
}

TEST_CASE("Standing still keeps the heading") {
  CHECK(pusherHeading({0.0F, 0.0F}, 0.7F) == 0.7F);
}

TEST_CASE("Becoming the pusher makes an object kinematic and unpushable") {
  const World world = worldWithPusher(2.0F);

  REQUIRE(world.pusher().has_value());
  CHECK(world.objects()[0].isKinematic);
  CHECK(rubblesim::inverseMass(world.objects()[0]) == 0.0F);
}

TEST_CASE("Commands drive the pusher through the world") {
  World world = worldWithPusher(2.0F);
  for (int i = 0; i < 60; ++i) { // half a second right
    world.step(move(1.0F, 0.0F));
  }
  for (int i = 0; i < 60; ++i) { // half a second stopped
    world.step(move(0.0F, 0.0F));
  }

  const glm::vec3 position = world.objects()[0].transform.position;
  CHECK(position.x == doctest::Approx(1.0F));
  CHECK(position.z == doctest::Approx(0.0F));
  CHECK(world.objects()[0].velocity.x == 0.0F);
}

TEST_CASE("Making a missing object the pusher is an error") {
  World world;

  CHECK_THROWS(world.setPusher(5, 2.0F));
}
