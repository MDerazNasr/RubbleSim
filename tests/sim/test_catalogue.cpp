#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <string>

using rubblesim::ObjectCatalogue;
using rubblesim::parseCatalogue;
using rubblesim::parseScenario;
using rubblesim::ScenarioError;

namespace {

std::string errorFor(const std::string &text, bool scenario = false) {
  try {
    if (scenario) {
      parseScenario(text, "test.json");
    } else {
      parseCatalogue(text, "kinds.json");
    }
  } catch (const ScenarioError &error) {
    return error.what();
  }
  return "";
}

// A two-kind catalogue for the scenario tests.
const ObjectCatalogue &smallCatalogue() {
  static const ObjectCatalogue catalogue = parseCatalogue(R"({"kinds": [
      { "name": "ball", "label": "Ball", "shape": "sphere",
        "size": [0.2, 0.2, 0.2], "mass": 0.5, "friction": 0.4,
        "rolling_friction": 0.002, "restitution": 0.6,
        "texture": "objects/ball.png" },
      { "name": "block", "shape": "box", "size": [0.3, 0.4, 0.5],
        "mass": 2, "texture": "objects/block.png",
        "colours": [[1, 0, 0], [0, 0, 1]] }
    ]})",
                                                          "kinds.json");
  return catalogue;
}

} // namespace

TEST_CASE("The project's catalogue has the 14 reviewed kinds") {
  const ObjectCatalogue &catalogue = rubblesim::defaultCatalogue();
  REQUIRE(catalogue.kinds.size() == 14);
  for (const char *name :
       {"soccer_ball", "basketball", "tennis_ball", "beach_ball", "eight_ball",
        "baseball", "rubber_ball", "barrel", "drum", "crate", "drawer_box",
        "bench", "toy_block", "ice_cube"}) {
    CAPTURE(name);
    const rubblesim::ObjectKind *kind = catalogue.find(name);
    REQUIRE(kind != nullptr);
    CHECK_FALSE(kind->label.empty());
    CHECK(kind->texture == "objects/" + std::string(name) + ".png");
    CHECK(kind->mass > 0.0F);
  }
  // Real values: a soccer ball is 22 cm and 430 g; ice is slippery and
  // dense (25 kg for 30 cm); the beach ball is big and light.
  const auto &soccer = *catalogue.find("soccer_ball");
  CHECK(soccer.shape == rubblesim::Shape::Sphere);
  CHECK(soccer.size.x == doctest::Approx(0.22F));
  CHECK(soccer.mass == doctest::Approx(0.43F));
  const auto &ice = *catalogue.find("ice_cube");
  CHECK(ice.friction < 0.1F);
  CHECK(ice.mass / (ice.size.x * ice.size.y * ice.size.z) ==
        doctest::Approx(917.0F).epsilon(0.02));
  const auto &beach = *catalogue.find("beach_ball");
  CHECK(beach.mass / (beach.size.x * beach.size.x * beach.size.x) < 5.0F);
  CHECK(catalogue.find("toy_block")->colours.size() == 9);
  CHECK(catalogue.find("barrel")->shape == rubblesim::Shape::Cylinder);
  CHECK(catalogue.find("missing") == nullptr);
}

TEST_CASE("A catalogue refuses mistakes, saying where") {
  CHECK(errorFor(R"({"kinds": [
      {"name": "a", "shape": "box", "size": [1, 1, 1], "mass": 1, "texture": "t.png"},
      {"name": "a", "shape": "box", "size": [1, 1, 1], "mass": 1, "texture": "t.png"}]})") ==
        "kinds.json: /kinds/1/name: \"a\" is listed twice");
  CHECK(errorFor(R"({"kinds": [{"name": "a", "shape": "box", "size": [1, 1, 1],
      "mass": 1}]})") == "kinds.json: /kinds/0: every kind needs \"texture\"");
  CHECK(errorFor(R"({"kinds": [{"name": "a", "shape": "sphere",
      "size": [1, 2, 1], "mass": 1, "texture": "t.png"}]})")
            .find("a sphere's three sizes") != std::string::npos);
  CHECK(errorFor(R"({"kinds": [{"name": "a", "shape": "box", "size": [1, 1, 1],
      "mass": 1, "texture": "t.png", "colour": [1, 0, 0]}]})")
            .find("/kinds/0/colour: unknown setting") != std::string::npos);
  CHECK(errorFor(R"({"things": []})").find("unknown setting") !=
        std::string::npos);
}

TEST_CASE("A scenario places a kind by name; the kind fills in the rest") {
  const rubblesim::Scenario scenario =
      parseScenario(R"({"name": "x",
      "objects": [
        { "kind": "ball", "position": [1, 2] },
        { "kind": "block", "position": [0, 1.5, -1], "rotation_degrees": [0, 90, 0],
          "color": [0, 1, 0], "static": true }
      ]})",
                    "test.json", &smallCatalogue());
  REQUIRE(scenario.objects.size() == 2);
  const rubblesim::ObjectSpec &ball = scenario.objects[0];
  CHECK(ball.kind == "ball");
  CHECK(ball.shape == rubblesim::Shape::Sphere);
  CHECK(ball.size == glm::vec3(0.2F));
  CHECK(ball.mass == 0.5F);
  CHECK(ball.friction == 0.4F);
  CHECK(ball.rollingFriction == 0.002F);
  CHECK(ball.restitution == 0.6F);
  CHECK(ball.texture == "objects/ball.png");
  // Two numbers: [x, z], standing on the floor (half its height up).
  CHECK(ball.position == glm::vec3(1.0F, 0.1F, 2.0F));
  CHECK_FALSE(ball.color.has_value()); // its texture's own colours

  const rubblesim::ObjectSpec &block = scenario.objects[1];
  CHECK(block.position == glm::vec3(0.0F, 1.5F, -1.0F)); // three: as given
  CHECK(block.rotationRadians.y == doctest::Approx(1.5707963F));
  CHECK(block.color == glm::vec3(0.0F, 1.0F, 0.0F)); // the scenario's tint
  CHECK(block.isStatic);
}

TEST_CASE("A kind's first colour is its tint unless the scenario gives one") {
  const rubblesim::Scenario scenario = parseScenario(
      R"({"name": "x", "objects": [{ "kind": "block", "position": [0, 0] }]})",
      "test.json", &smallCatalogue());
  CHECK(scenario.objects[0].color == glm::vec3(1.0F, 0.0F, 0.0F));
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  CHECK(scene.colors.back() == glm::vec3(1.0F, 0.0F, 0.0F));
  CHECK(scene.textures.back() == "objects/block.png");
}

TEST_CASE("Scenario mistakes with kinds are named") {
  const auto error = [](const std::string &text) {
    try {
      parseScenario(text, "test.json", &smallCatalogue());
    } catch (const ScenarioError &e) {
      return std::string(e.what());
    }
    return std::string();
  };
  CHECK(
      error(
          R"({"name": "x", "objects": [{ "kind": "piano", "position": [0, 0] }]})") ==
      "test.json: /objects/0/kind: no kind \"piano\" (kinds: ball, block)");
  // The kind decides the physics: a scenario can't change the mass.
  CHECK(error(R"({"name": "x", "objects": [{ "kind": "ball", "position": [0, 0],
      "mass": 3 }]})")
            .find("/objects/0/mass: unknown setting") != std::string::npos);
  CHECK(error(R"({"name": "x", "objects": [{ "kind": "ball" }]})") ==
        "test.json: /objects/0: an object needs a \"position\"");
}

TEST_CASE("The everyday-objects scenario builds with one of every kind") {
  const rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/everyday_objects.json");
  std::size_t kinds = 0;
  for (const rubblesim::ObjectKind &kind :
       rubblesim::defaultCatalogue().kinds) {
    for (const rubblesim::ObjectSpec &spec : scenario.objects) {
      if (spec.kind == kind.name) {
        ++kinds;
        break;
      }
    }
  }
  CHECK(kinds == 14);
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  CHECK(scene.world.objects().size() == 5 + 15 + 1); // arena, objects, robot
}

TEST_CASE("Ice glides further than a crate given the same push") {
  // The catalogue's frictions mean something: on the box engine, each starts
  // at 1 m/s along x and slides to a stop.
  const auto slide = [](const char *name) {
    const rubblesim::Scenario scenario = parseScenario(
        std::string(R"({"name": "x", "damping": {"linear": 0, "angular": 0},
            "objects": [{ "kind": ")") +
            name + R"(", "position": [0, 0] }]})",
        "test.json");
    rubblesim::Scene scene = rubblesim::buildScene(scenario);
    const std::uint32_t id = 5; // after the arena's 5 pieces
    rubblesim::WorldState state = scene.world.state();
    state.objects[id].velocity = {1.0F, 0.0F, 0.0F};
    scene.world.restore(state);
    for (int i = 0; i < 600; ++i) {
      scene.world.step({});
    }
    return scene.world.objects()[id].transform.position.x;
  };
  const float ice = slide("ice_cube");
  const float crate = slide("crate");
  // v^2 / (2 mu g), where mu combines the object's friction with the
  // floor's (0.5) as sqrt(a b): ice sqrt(0.05 x 0.5) = 0.158 -> 0.32 m;
  // crate sqrt(0.6 x 0.5) = 0.548 -> 0.093 m.
  CHECK(ice == doctest::Approx(0.322F).epsilon(0.05));
  CHECK(crate == doctest::Approx(0.093F).epsilon(0.1));
  CHECK(ice > 3.0F * crate);
}

TEST_CASE("Every kind settles calmly on MuJoCo") {
  // Dropped 5 cm onto the floor, each kind comes to rest within 2 s
  // without being flung about: the sizes and masses are physically sane.
  for (const rubblesim::ObjectKind &kind :
       rubblesim::defaultCatalogue().kinds) {
    CAPTURE(kind.name);
    const rubblesim::Scenario scenario = parseScenario(
        R"({"name": "x", "physics": "mujoco", "objects": [{ "kind": ")" +
            kind.name + R"(", "position": [0, )" +
            std::to_string(kind.size.y / 2.0F + 0.05F) + R"(, 0] }]})",
        "test.json");
    rubblesim::Scene scene = rubblesim::buildScene(scenario);
    for (int i = 0; i < 240; ++i) {
      scene.world.step({});
    }
    const rubblesim::Object &object = scene.world.objects()[5];
    CHECK(glm::length(object.velocity) < 0.02F);
    CHECK(std::abs(object.transform.position.x) < 0.05F);
    CHECK(object.bounds.min.y > -0.01F);
    CHECK(object.bounds.min.y < 0.02F); // resting on the floor
  }
}
