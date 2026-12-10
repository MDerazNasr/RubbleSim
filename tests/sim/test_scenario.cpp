#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <string>

using rubblesim::parseScenario;
using rubblesim::Scenario;
using rubblesim::ScenarioError;

namespace {

// The error message parseScenario gives for this text, or "" if none.
std::string errorFor(const std::string &json) {
  try {
    parseScenario(json, "test.json");
  } catch (const ScenarioError &error) {
    return error.what();
  }
  return "";
}

} // namespace

TEST_CASE("A scenario with only a name gets the defaults") {
  const Scenario scenario = parseScenario(R"({"name": "Empty"})", "test.json");

  CHECK(scenario.name == "Empty");
  CHECK(scenario.stepsPerSecond == 120);
  CHECK(scenario.gravity.y == doctest::Approx(-9.81F));
  CHECK(scenario.arena.width == 10.0F);
  CHECK_FALSE(scenario.pusher.has_value());
  CHECK(scenario.objects.empty());
}

TEST_CASE("Objects are read with degrees turned into radians") {
  const Scenario scenario = parseScenario(R"({
    "name": "One",
    // comments are allowed
    "objects": [{"shape": "cylinder", "position": [1, 2, 3],
                 "size": [0.5, 1, 0.5], "rotation_degrees": [90, 0, 0],
                 "mass": 4, "static": true, "color": [1, 0, 0]}]
  })",
                                          "test.json");

  REQUIRE(scenario.objects.size() == 1);
  const rubblesim::ObjectSpec &object = scenario.objects[0];
  CHECK(object.shape == rubblesim::Shape::Cylinder);
  CHECK(object.position.z == 3.0F);
  CHECK(object.rotationRadians.x == doctest::Approx(1.5708F));
  CHECK(object.mass == 4.0F);
  CHECK(object.isStatic);
  REQUIRE(object.color.has_value());
  CHECK(object.color->r == 1.0F);
}

TEST_CASE("Broken JSON reports the line and column") {
  const std::string error = errorFor("{\n  \"name\": \"x\",\n}");

  CHECK(error.find("test.json: not valid JSON") == 0);
  CHECK(error.find("line 3") != std::string::npos);
}

TEST_CASE("A misspelt setting is an error, not ignored") {
  CHECK(
      errorFor(R"({"name": "x", "gravty": [0, -9.81, 0]})") ==
      "test.json: /gravty: unknown setting (allowed: name, seed, "
      "steps_per_second, physics, gravity, damping, cell_size, arena, pusher, "
      "objects, generate, random_objects, room, look, path, drive, "
      "run_seconds, sensor, cameras, outputs)");
}

TEST_CASE("Errors point at the exact place in the file") {
  CHECK(errorFor(R"({"name": "x", "objects": [
          {"shape": "box", "position": [0, 0, 0], "size": [1, 1, 1]},
          {"shape": "box", "position": [0, 0, 0], "size": [1, 1]}]})") ==
        "test.json: /objects/1/size: expected 3 numbers [..], got array [1,1]");
}

TEST_CASE("Values out of range are rejected") {
  CHECK(errorFor(R"({"name": "x", "objects": [{"shape": "box",
          "position": [0, 0, 0], "size": [1, -1, 1]}]})")
            .find("/objects/0/size/1: must be between 0.01") !=
        std::string::npos);
  CHECK(errorFor(R"({"name": "x", "steps_per_second": 0})")
            .find("/steps_per_second: must be between 10 and 10000") !=
        std::string::npos);
}

TEST_CASE("Wrong types and unknown shapes are rejected") {
  CHECK(errorFor(R"({"name": 5})") ==
        "test.json: /name: expected text \"...\", got number 5");
  CHECK(errorFor(R"({"name": "x", "objects": [{"shape": "cone",
          "position": [0, 0, 0], "size": [1, 1, 1]}]})") ==
        "test.json: /objects/0/shape: expected \"box\", \"cylinder\", "
        "\"sphere\" or \"capsule\", got \"cone\"");
  CHECK(errorFor(R"({"seed": 1})") == "test.json: /: a scenario needs a "
                                      "\"name\"");
}

TEST_CASE("A missing file is reported by name") {
  CHECK_THROWS_WITH_AS(rubblesim::loadScenario("no/such/file.json"),
                       "no/such/file.json: can't open the file", ScenarioError);
}

TEST_CASE("The blocked doorway scenario loads and builds") {
  const Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  CHECK(scenario.name == "Blocked doorway");
  CHECK(scenario.seed == 42);
  REQUIRE(scenario.pusher.has_value());
  CHECK(scenario.generate.size() == 3);
  CHECK(scenario.cameras.size() == 2);

  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  CHECK(scene.warnings.empty()); // every generated object found room
  // Floor and 4 walls, the listed objects, the generated ones, then the pusher.
  std::size_t generated = 0;
  for (const rubblesim::GenerationRule &rule : scenario.generate) {
    generated += static_cast<std::size_t>(rule.count);
  }
  const std::size_t expected = 5 + scenario.objects.size() + generated + 1;
  CHECK(scene.world.objects().size() == expected);
  CHECK(scene.colors.size() == expected);
  REQUIRE(scene.world.pusher().has_value());
  CHECK(scene.world.pusher()->objectId == expected - 1);
  CHECK(scene.world.timestepSeconds() == doctest::Approx(1.0 / 120.0));
}

TEST_CASE("The arena's walls enclose its floor area") {
  rubblesim::Scenario scenario;
  scenario.arena.width = 6.0F;
  scenario.arena.depth = 4.0F;
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);

  // Objects 1 to 4 are the walls: back, front, left, right.
  CHECK(scene.world.objects()[1].transform.position.z < -2.0F);
  CHECK(scene.world.objects()[2].transform.position.z > 2.0F);
  CHECK(scene.world.objects()[3].transform.position.x < -3.0F);
  CHECK(scene.world.objects()[4].transform.position.x > 3.0F);
  for (int i = 0; i < 5; ++i) {
    CHECK(scene.world.objects()[i].isStatic);
  }
}

TEST_CASE("An object can have a texture, drawn untinted unless coloured") {
  const Scenario scenario = parseScenario(R"({
    "name": "Textured",
    "objects": [
      { "shape": "box", "position": [0, 0.5, 0], "size": [1, 1, 1],
        "texture": "objects/crate.png" },
      { "shape": "box", "position": [2, 0.5, 0], "size": [1, 1, 1],
        "texture": "checker", "color": [1, 0.5, 0.5] },
      { "shape": "box", "position": [-2, 0.5, 0], "size": [1, 1, 1] }
    ]
  })",
                                          "test.json");
  REQUIRE(scenario.objects.size() == 3);
  CHECK(scenario.objects[0].texture == "objects/crate.png");
  CHECK(scenario.objects[2].texture.empty());

  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  // 5 arena pieces (floor and 4 walls) come first: ids 5, 6, 7.
  REQUIRE(scene.colors.size() == 8);
  REQUIRE(scene.textures.size() >= 7);
  CHECK(scene.textures[5] == "objects/crate.png");
  CHECK(scene.colors[5] == glm::vec3(1.0F)); // no tint
  CHECK(scene.textures[6] == "checker");
  CHECK(scene.colors[6] == glm::vec3(1.0F, 0.5F, 0.5F)); // the tint given
  CHECK((scene.textures.size() == 7 || scene.textures[7].empty()));
  CHECK(scene.textures[0].empty()); // the floor
}

TEST_CASE("A texture must be a name") {
  CHECK_THROWS_AS(parseScenario(R"({"name": "x", "objects": [
      { "shape": "box", "position": [0, 0.5, 0], "size": [1, 1, 1],
        "texture": "" }]})",
                                "test.json"),
                  ScenarioError);
  CHECK_THROWS_AS(parseScenario(R"({"name": "x", "objects": [
      { "shape": "box", "position": [0, 0.5, 0], "size": [1, 1, 1],
        "texture": 5 }]})",
                                "test.json"),
                  ScenarioError);
}

TEST_CASE("The look: a pixel height, or full resolution by default") {
  const std::string base = R"({"name": "L", "seed": 1,
    "arena": {"width": 4, "depth": 4}, "objects": [])";
  CHECK(rubblesim::parseScenario(base + "}", "l.json").pixelHeight == 0);
  CHECK(rubblesim::parseScenario(base + R"(, "look": {"pixel_height": 240}})",
                                 "l.json")
            .pixelHeight == 240);
  CHECK_THROWS_WITH(rubblesim::parseScenario(
                        base + R"(, "look": {"pixel_height": -1}})", "l.json"),
                    doctest::Contains("/look/pixel_height"));
  CHECK_THROWS_WITH(rubblesim::parseScenario(
                        base + R"(, "look": {"pixels": 240}})", "l.json"),
                    doctest::Contains("pixels"));
}

TEST_CASE("A generation rule may name a texture (P10.1)") {
  const rubblesim::Scenario scenario = rubblesim::parseScenario(R"({
    "name": "t", "generate": [
      { "kind": "rubble", "count": 2, "area": { "min": [-1, -1], "max": [1, 1] },
        "texture": "rubble/concrete.png" } ] })",
                                                                "t.json");
  CHECK(scenario.generate[0].texture == "rubble/concrete.png");
  CHECK_THROWS(rubblesim::parseScenario(R"({
    "name": "t", "generate": [
      { "kind": "rubble", "count": 2, "area": { "min": [-1, -1], "max": [1, 1] },
        "texture": "" } ] })",
                                        "t.json"));
}
