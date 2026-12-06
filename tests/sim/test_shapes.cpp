// P4.5: balls, capsules and cylinders in scenarios, and materials per object:
// mass or density, friction, rolling friction and bounciness.
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/Shape.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

#include <string>

using rubblesim::parseScenario;
using rubblesim::Shape;
using rubblesim::shapeVolume;

namespace {

constexpr float kPi = glm::pi<float>();

// One object, written as JSON, in an otherwise empty scenario.
std::string withObject(const std::string &object) {
  return R"({"name": "x", "objects": [)" + object + "]}";
}

std::string errorFor(const std::string &object) {
  try {
    parseScenario(withObject(object), "test.json");
  } catch (const rubblesim::ScenarioError &error) {
    return error.what();
  }
  return "";
}

// The objects a scenario with this one object builds (the arena's floor and
// walls come first, so it is the last one).
rubblesim::Object built(const std::string &object) {
  const rubblesim::Scene scene =
      rubblesim::buildScene(parseScenario(withObject(object), "test.json"));
  return scene.world.objects().back();
}

} // namespace

TEST_CASE("Volumes match the textbook formulas") {
  CHECK(shapeVolume(Shape::Box, {2.0F, 3.0F, 4.0F}) == doctest::Approx(24.0F));
  // Diameter 2, so radius 1: a ball of 4/3 pi.
  CHECK(shapeVolume(Shape::Sphere, {2.0F, 2.0F, 2.0F}) ==
        doctest::Approx(4.0F / 3.0F * kPi));
  // Radius 1, length 3: pi r^2 h.
  CHECK(shapeVolume(Shape::Cylinder, {2.0F, 3.0F, 2.0F}) ==
        doctest::Approx(3.0F * kPi));
  // Radius 1, length 4 with its ends: a 2 m cylinder plus one whole ball.
  CHECK(shapeVolume(Shape::Capsule, {2.0F, 4.0F, 2.0F}) ==
        doctest::Approx(2.0F * kPi + 4.0F / 3.0F * kPi));
  // A capsule no longer than it is wide is just a ball.
  CHECK(shapeVolume(Shape::Capsule, {1.0F, 1.0F, 1.0F}) ==
        doctest::Approx(shapeVolume(Shape::Sphere, {1.0F, 1.0F, 1.0F})));
}

TEST_CASE("Spheres and capsules are read from scenarios") {
  const rubblesim::Scenario scenario = parseScenario(withObject(R"(
    { "shape": "sphere", "position": [0, 0.11, 0], "size": [0.22, 0.22, 0.22] },
    { "shape": "capsule", "position": [1, 0.1, 0], "size": [0.2, 0.8, 0.2] })"),
                                                     "test.json");
  REQUIRE(scenario.objects.size() == 2);
  CHECK(scenario.objects[0].shape == Shape::Sphere);
  CHECK(scenario.objects[1].shape == Shape::Capsule);
}

TEST_CASE("Round shapes must be round") {
  CHECK(errorFor(R"({ "shape": "sphere", "position": [0, 0, 0],
                      "size": [0.2, 0.3, 0.2] })") ==
        "test.json: /objects/0/size: a sphere's three sizes (its diameter) "
        "must be equal");
  CHECK(errorFor(R"({ "shape": "cylinder", "position": [0, 0, 0],
                      "size": [0.2, 1.0, 0.3] })") ==
        "test.json: /objects/0/size: a cylinder is round: its first and third "
        "sizes (the diameter) must be equal");
  CHECK(errorFor(R"({ "shape": "capsule", "position": [0, 0, 0],
                      "size": [0.4, 1.0, 0.2] })") ==
        "test.json: /objects/0/size: a capsule is round: its first and third "
        "sizes (the diameter) must be equal");
  CHECK(errorFor(R"({ "shape": "capsule", "position": [0, 0, 0],
                      "size": [0.4, 0.3, 0.4] })") ==
        "test.json: /objects/0/size: a capsule's length (second size) "
        "includes its rounded ends, so it can't be less than its diameter");
  // Boxes can be any size.
  CHECK(errorFor(R"({ "shape": "box", "position": [0, 0, 0],
                      "size": [0.4, 0.3, 2.0] })")
            .empty());
}

TEST_CASE("A density gives the mass from the shape's volume") {
  // A 0.5 m crate of wood at 600 kg per cubic metre: 0.125 * 600 = 75 kg.
  CHECK(built(R"({ "shape": "box", "position": [0, 0.25, 0],
                   "size": [0.5, 0.5, 0.5], "density": 600 })")
            .mass == doctest::Approx(75.0F));
  // A solid lead bar, 4 cm across and 1 m long: pi * 0.02^2 * 1 * 11340.
  CHECK(built(R"({ "shape": "cylinder", "position": [0, 0.02, 0],
                   "size": [0.04, 1.0, 0.04], "density": 11340,
                   "rotation_degrees": [90, 0, 0] })")
            .mass == doctest::Approx(kPi * 0.0004F * 11340.0F));
  // Without either, the mass is the default 1 kg.
  CHECK(built(R"({ "shape": "sphere", "position": [0, 0.1, 0],
                   "size": [0.2, 0.2, 0.2] })")
            .mass == 1.0F);
}

TEST_CASE("Mass and density can't both be given") {
  CHECK(errorFor(R"({ "shape": "box", "position": [0, 0, 0],
                      "size": [1, 1, 1], "mass": 5, "density": 600 })") ==
        "test.json: /objects/0: give \"mass\" or \"density\", not both");
  CHECK(errorFor(R"({ "shape": "box", "position": [0, 0, 0],
                      "size": [1, 1, 1], "density": 0.1 })")
            .find("/objects/0/density: must be between 1 and 25000") !=
        std::string::npos);
}

TEST_CASE("Every material setting reaches the object") {
  // A football: 22 cm, 0.43 kg, grippy, rolls a long way, bouncy.
  const rubblesim::Object ball = built(R"({
    "shape": "sphere", "position": [0, 0.11, 0], "size": [0.22, 0.22, 0.22],
    "mass": 0.43, "friction": 0.8, "rolling_friction": 0.01,
    "restitution": 0.7 })");
  CHECK(ball.shape == Shape::Sphere);
  CHECK(ball.mass == doctest::Approx(0.43F));
  CHECK(ball.friction == doctest::Approx(0.8F));
  CHECK(ball.rollingFriction == doctest::Approx(0.01F));
  CHECK(ball.restitution == doctest::Approx(0.7F));

  // Left out, rolling friction is the default 1 mm.
  CHECK(built(R"({ "shape": "box", "position": [0, 0.5, 0],
                   "size": [1, 1, 1] })")
            .rollingFriction == doctest::Approx(0.001F));
  CHECK(errorFor(R"({ "shape": "sphere", "position": [0, 0, 0],
                      "size": [1, 1, 1], "rolling_friction": 0.5 })")
            .find("/objects/0/rolling_friction: must be between 0 and 0.1") !=
        std::string::npos);
}

TEST_CASE("The shapes scenario loads, with every shape and material") {
  const rubblesim::Scenario scenario = rubblesim::loadScenario(
      std::string(RUBBLESIM_CONFIG_DIR "/") + "shapes_test.json");
  bool seen[4] = {false, false, false, false};
  for (const rubblesim::ObjectSpec &object : scenario.objects) {
    seen[static_cast<int>(object.shape)] = true;
  }
  CHECK(seen[static_cast<int>(Shape::Box)]);
  CHECK(seen[static_cast<int>(Shape::Cylinder)]);
  CHECK(seen[static_cast<int>(Shape::Sphere)]);
  CHECK(seen[static_cast<int>(Shape::Capsule)]);
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  CHECK(scene.world.objects().size() == scene.colors.size());
}
