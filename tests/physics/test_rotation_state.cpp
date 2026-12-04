// P4.4: every object carries a rotation (a quaternion) and an angular
// velocity. The box engine keeps them fixed; the state stays plain data.
#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

#include <cstring>
#include <type_traits>

using rubblesim::Object;
using rubblesim::rotationFromEulerRadians;
using rubblesim::World;

// Snapshots copy and hash objects byte by byte (Phase 6), so the new members
// must not add hidden padding: the size must be exactly the sum of the parts.
static_assert(std::is_trivially_copyable_v<Object>);
static_assert(sizeof(Object) ==
                  sizeof(Object::id) + sizeof(Object::shape) +
                      sizeof(Object::transform) + sizeof(Object::velocity) +
                      sizeof(Object::angularVelocity) + sizeof(Object::mass) +
                      sizeof(Object::friction) + sizeof(Object::restitution) +
                      sizeof(Object::rollingFriction) +
                      sizeof(Object::isStatic) + sizeof(Object::isKinematic) +
                      sizeof(Object::isSleeping) + sizeof(Object::reserved) +
                      sizeof(Object::bounds) + sizeof(Object::restSeconds),
              "Object has hidden padding bytes");
static_assert(sizeof(rubblesim::Transform) == 10 * sizeof(float),
              "a Transform is 3 + 4 + 3 floats");

TEST_CASE("A new object faces the default way and isn't spinning") {
  const Object object;
  CHECK(object.transform.rotation == glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
  CHECK(object.angularVelocity == glm::vec3(0.0F));
}

TEST_CASE("The box engine keeps rotations as they are and stops any spin") {
  World world;
  Object tilted;
  tilted.transform.position = {0.0F, 2.0F, 0.0F};
  tilted.transform.rotation = rotationFromEulerRadians({0.3F, 0.7F, -0.2F});
  tilted.angularVelocity = {0.0F, 5.0F, 0.0F}; // asked to spin
  world.addObject(tilted);
  const glm::quat start = world.objects()[0].transform.rotation;

  for (int i = 0; i < 240; ++i) {
    world.step({});
  }
  // Exactly the same rotation, bit for bit, after falling and landing.
  CHECK(world.objects()[0].transform.rotation == start);
  CHECK(world.objects()[0].angularVelocity == glm::vec3(0.0F));
  CHECK(world.objects()[0].transform.position.y < 2.0F); // it did fall
}

TEST_CASE("Snapshots and byte copies carry rotation and spin") {
  World world;
  Object box;
  box.transform.rotation = rotationFromEulerRadians({0.1F, 0.2F, 0.3F});
  box.angularVelocity = {1.0F, 2.0F, 3.0F};
  world.addObject(box);
  const rubblesim::WorldState snapshot = world.state();
  world.step({}); // the box engine zeroes the spin
  world.restore(snapshot);
  CHECK(world.objects()[0].transform.rotation == box.transform.rotation);
  CHECK(world.objects()[0].angularVelocity == glm::vec3(1.0F, 2.0F, 3.0F));

  Object copy;
  std::memcpy(&copy, &world.objects()[0], sizeof(Object));
  CHECK(copy.transform.rotation == box.transform.rotation);
  CHECK(copy.angularVelocity == box.angularVelocity);
}

TEST_CASE("Scenario rotations in degrees become quaternions") {
  const rubblesim::Scenario scenario = rubblesim::parseScenario(R"({
    "name": "Turned",
    "objects": [{ "shape": "box", "position": [0, 0.5, 0], "size": [2, 1, 1],
                  "rotation_degrees": [0, 90, 0] }]
  })",
                                                                "test.json");
  const World world = rubblesim::buildScene(scenario).world;
  const Object &plank = world.objects().back();
  const glm::quat expected =
      rotationFromEulerRadians({0.0F, glm::half_pi<float>(), 0.0F});
  CHECK(plank.transform.rotation.w == doctest::Approx(expected.w));
  CHECK(plank.transform.rotation.y == doctest::Approx(expected.y));
  // Turned a quarter, the 2 m plank now lies along z.
  CHECK(plank.bounds.max.z - plank.bounds.min.z ==
        doctest::Approx(2.0F).epsilon(1e-5));
  CHECK(plank.bounds.max.x - plank.bounds.min.x ==
        doctest::Approx(1.0F).epsilon(1e-5));
}

TEST_CASE("Headings and rotations convert both ways") {
  for (float heading : {0.0F, 0.5F, -1.2F, 2.9F, -3.0F}) {
    CAPTURE(heading);
    CHECK(rubblesim::headingOf(rubblesim::headingRotation(heading)) ==
          doctest::Approx(heading).epsilon(1e-5));
  }
  CHECK(rubblesim::headingOf(glm::quat(1.0F, 0.0F, 0.0F, 0.0F)) == 0.0F);
}

TEST_CASE("The pusher's rotation follows its heading") {
  World world;
  Object blade;
  blade.transform.rotation = rubblesim::headingRotation(0.4F); // pre-turned
  const std::uint32_t id = world.addObject(blade);
  world.setPusher(id, 2.0F);
  // The heading starts from how the blade was placed...
  CHECK(world.pusher()->headingRadians == doctest::Approx(0.4F));
  world.step({}); // ...and standing still keeps it.
  CHECK(world.pusher()->headingRadians == doctest::Approx(0.4F));

  rubblesim::InputCommand right;
  right.pusherMove = {1.0F, 0.0F};
  world.step(right);
  // Driving along +x turns the front (-z) to +x: a quarter turn clockwise
  // seen from above, heading -90 degrees.
  CHECK(world.pusher()->headingRadians ==
        doctest::Approx(-glm::half_pi<float>()));
  const glm::vec3 front =
      world.objects()[id].transform.rotation * glm::vec3(0.0F, 0.0F, -1.0F);
  CHECK(front.x == doctest::Approx(1.0F));
  CHECK(front.z == doctest::Approx(0.0F).epsilon(1e-6));
}
