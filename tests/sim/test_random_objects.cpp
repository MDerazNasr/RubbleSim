#include "rubblesim/sim/Generator.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <map>
#include <set>
#include <string>

using rubblesim::drawObjectSet;
using rubblesim::Footprint;
using rubblesim::ObjectSpec;
using rubblesim::Random;
using rubblesim::RandomObjectsRule;

namespace {

RandomObjectsRule everyKind(int minCount, int maxCount, int perKind = 3) {
  RandomObjectsRule rule;
  rule.minCount = minCount;
  rule.maxCount = maxCount;
  rule.areaMin = {-3.0F, -3.0F};
  rule.areaMax = {3.0F, 3.0F};
  rule.kinds = rubblesim::defaultCatalogue().kinds;
  rule.maxPerKind = perKind;
  return rule;
}

std::vector<ObjectSpec> draw(const RandomObjectsRule &rule,
                             std::uint64_t seed) {
  Random random(seed);
  std::vector<Footprint> occupied;
  return drawObjectSet(rule, random, occupied);
}

// What a set is, for comparing two of them: each object's kind and place.
std::string describe(const std::vector<ObjectSpec> &set) {
  std::string text;
  for (const ObjectSpec &object : set) {
    text += object.kind + "@" + std::to_string(object.position.x) + "," +
            std::to_string(object.position.z) + ";";
  }
  return text;
}

} // namespace

TEST_CASE("The same seed draws the same set; another seed another set") {
  const RandomObjectsRule rule = everyKind(8, 14);
  CHECK(describe(draw(rule, 42)) == describe(draw(rule, 42)));
  std::set<std::string> different;
  for (std::uint64_t seed = 1; seed <= 20; ++seed) {
    different.insert(describe(draw(rule, seed)));
  }
  CHECK(different.size() == 20); // 20 seeds, 20 different rooms
}

TEST_CASE("Sets vary in size within the range, and in their kinds") {
  const RandomObjectsRule rule = everyKind(8, 14);
  std::set<std::size_t> sizes;
  std::set<std::string> kinds;
  std::set<float> toyColours; // their red parts: enough to tell them apart
  for (std::uint64_t seed = 1; seed <= 200; ++seed) {
    const std::vector<ObjectSpec> set = draw(rule, seed);
    CHECK(set.size() >= 8);
    CHECK(set.size() <= 14);
    sizes.insert(set.size());
    for (const ObjectSpec &object : set) {
      kinds.insert(object.kind);
      if (object.kind == "toy_block") {
        toyColours.insert(object.color->r);
      }
    }
  }
  CHECK(sizes.size() == 7);      // every count from 8 to 14 happened
  CHECK(kinds.size() == 14);     // and every kind
  CHECK(toyColours.size() >= 6); // toy blocks in many of their 9 colours
}

TEST_CASE("Each object is a proper catalogue object, placed clear") {
  const RandomObjectsRule rule = everyKind(14, 14, 2);
  for (std::uint64_t seed = 1; seed <= 50; ++seed) {
    CAPTURE(seed);
    const std::vector<ObjectSpec> set = draw(rule, seed);
    std::map<std::string, int> perKind;
    std::vector<Footprint> footprints;
    for (const ObjectSpec &object : set) {
      const rubblesim::ObjectKind *kind =
          rubblesim::defaultCatalogue().find(object.kind);
      REQUIRE(kind != nullptr);
      // Its physics are the kind's.
      CHECK(object.size == kind->size);
      CHECK(object.mass == kind->mass);
      CHECK(object.texture == kind->texture);
      // Standing on the floor, upright (only turned about y), but balls
      // turned any way.
      CHECK(object.position.y == doctest::Approx(kind->size.y / 2.0F));
      if (kind->shape != rubblesim::Shape::Sphere) {
        CHECK(object.rotationRadians.x == 0.0F);
      }
      // A toy block in one of its colours.
      if (!kind->colours.empty()) {
        REQUIRE(object.color.has_value());
        bool listed = false;
        for (const glm::vec3 &colour : kind->colours) {
          listed = listed || colour == *object.color;
        }
        CHECK(listed);
      }
      ++perKind[object.kind];
      footprints.push_back(rubblesim::footprintOf(
          object.position, object.rotationRadians, object.size));
    }
    for (const auto &[name, count] : perKind) {
      CHECK(count <= 2);
    }
    // Inside the area, and no two overlapping.
    for (std::size_t i = 0; i < footprints.size(); ++i) {
      CHECK(footprints[i].min.x >= -3.0F);
      CHECK(footprints[i].max.y <= 3.0F);
      for (std::size_t j = i + 1; j < footprints.size(); ++j) {
        CHECK_FALSE(rubblesim::overlaps(footprints[i], footprints[j], 0.0F));
      }
    }
  }
}

TEST_CASE("A crowded area skips objects rather than stacking them") {
  RandomObjectsRule rule = everyKind(14, 14, 3);
  rule.areaMin = {-0.5F, -0.5F};
  rule.areaMax = {0.5F, 0.5F}; // 1 m square: not room for 14
  const std::vector<ObjectSpec> set = draw(rule, 7);
  CHECK(set.size() < 14);
  CHECK(!set.empty());
}

TEST_CASE("Only the kinds listed, and no more of each than allowed") {
  const rubblesim::Scenario scenario = rubblesim::parseScenario(R"({
      "name": "x", "seed": 3,
      "random_objects": { "count": [6, 6], "area": { "min": [-3, -3], "max": [3, 3] },
                          "kinds": ["crate", "barrel"], "max_per_kind": 3 }
    })",
                                                                "test.json");
  REQUIRE(scenario.randomObjects.has_value());
  CHECK(scenario.randomObjects->kinds.size() == 2);
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  // 5 arena pieces, then 3 crates and 3 barrels in some order.
  REQUIRE(scene.world.objects().size() == 11);
  int crates = 0;
  for (std::size_t id = 5; id < 11; ++id) {
    crates += scene.textures.at(id) == "objects/crate.png" ? 1 : 0;
  }
  CHECK(crates == 3);
}

TEST_CASE("A fresh seed is marked for the app to choose; mistakes are named") {
  const rubblesim::Scenario fresh =
      rubblesim::parseScenario(R"({"name": "x", "seed": "fresh"})", "t.json");
  CHECK(fresh.freshSeed);
  CHECK_FALSE(rubblesim::parseScenario(R"({"name": "x", "seed": 5})", "t.json")
                  .freshSeed);
  const auto error = [](const std::string &text) {
    try {
      rubblesim::parseScenario(text, "t.json");
    } catch (const rubblesim::ScenarioError &e) {
      return std::string(e.what());
    }
    return std::string();
  };
  CHECK(error(R"({"name": "x", "seed": "random"})") ==
        "t.json: /seed: expected a whole number or \"fresh\"");
  CHECK(error(R"({"name": "x", "random_objects": {"count": [9, 3],
      "area": {"min": [0, 0], "max": [1, 1]}}})") ==
        "t.json: /random_objects/count: expected two whole numbers [min, max], "
        "min <= max");
  CHECK(error(R"({"name": "x", "random_objects": {"count": [1, 3],
      "area": {"min": [0, 0], "max": [1, 1]}, "kinds": ["piano"]}})") ==
        "t.json: /random_objects/kinds/0: no kind \"piano\"");
  CHECK(error(R"({"name": "x", "random_objects": {"count": [1, 3]}})")
            .find("need a \"count\" [min, max] and an \"area\"") !=
        std::string::npos);
}

TEST_CASE("The random room builds a different mix for each seed") {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/random_room.json");
  CHECK(scenario.freshSeed);
  std::set<std::size_t> sizes;
  for (std::uint64_t seed : {1U, 2U, 3U, 4U, 5U, 6U}) {
    scenario.seed = seed;
    const rubblesim::Scene scene = rubblesim::buildScene(scenario);
    const std::size_t objects =
        scene.world.objects().size() - 9; // arena 5, furniture 3, robot
    CHECK(objects >= 8);
    CHECK(objects <= 14);
    sizes.insert(objects);
  }
  CHECK(sizes.size() > 1);
}
