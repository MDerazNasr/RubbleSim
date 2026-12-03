#include "rubblesim/sim/Generator.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

#include <cstring>

using rubblesim::Footprint;
using rubblesim::footprintOf;
using rubblesim::GenerationRule;
using rubblesim::ObjectSpec;
using rubblesim::Random;

namespace {

GenerationRule rule(const char *kind, int count) {
  GenerationRule result;
  result.kind = kind;
  result.count = count;
  result.areaMin = {-3.0F, -3.0F};
  result.areaMax = {3.0F, 3.0F};
  return result;
}

rubblesim::Scenario scenarioWithSeed(std::uint64_t seed) {
  rubblesim::Scenario scenario;
  scenario.seed = seed;
  scenario.generate = {rule("rubble", 20), rule("plank", 4), rule("pipe", 3)};
  return scenario;
}

bool sameObjects(const rubblesim::World &a, const rubblesim::World &b) {
  return a.objects().size() == b.objects().size() &&
         std::memcmp(a.objects().data(), b.objects().data(),
                     a.objects().size() * sizeof(rubblesim::Object)) == 0;
}

} // namespace

TEST_CASE("A turned object's footprint grows to contain it") {
  const Footprint straight = footprintOf({0, 0, 0}, {0, 0, 0}, {2, 1, 1});
  CHECK(straight.max.x == doctest::Approx(1.0F));
  CHECK(straight.max.y == doctest::Approx(0.5F));

  // A quarter turn about y swaps the x and z reach.
  const Footprint turned =
      footprintOf({0, 0, 0}, {0, glm::half_pi<float>(), 0}, {2, 1, 1});
  CHECK(turned.max.x == doctest::Approx(0.5F));
  CHECK(turned.max.y == doctest::Approx(1.0F));

  // A pipe laid down (a quarter turn about x) reaches along z by its length.
  const Footprint pipe =
      footprintOf({0, 0, 0}, {glm::half_pi<float>(), 0, 0}, {0.2F, 1.5F, 0.2F});
  CHECK(pipe.max.y == doctest::Approx(0.75F));
}

TEST_CASE("Each kind makes the right shape, resting on the floor") {
  Random random(1);
  const ObjectSpec pipe = rubblesim::randomObject("pipe", random);
  CHECK(pipe.shape == rubblesim::Shape::Cylinder);
  CHECK(pipe.position.y == doctest::Approx(pipe.size.x / 2.0F));

  const ObjectSpec crate = rubblesim::randomObject("crate", random);
  CHECK(crate.shape == rubblesim::Shape::Box);
  CHECK(crate.size.x == crate.size.y);
  CHECK(crate.position.y == doctest::Approx(crate.size.y / 2.0F));
  CHECK(crate.mass > 0.0F);
}

TEST_CASE("Generated objects are inside the area and don't overlap") {
  Random random(5);
  std::vector<Footprint> occupied;
  const std::vector<ObjectSpec> placed =
      rubblesim::generateObjects(rule("rubble", 30), random, occupied);

  CHECK(placed.size() == 30);
  for (std::size_t i = 0; i < placed.size(); ++i) {
    const Footprint a = footprintOf(placed[i].position,
                                    placed[i].rotationRadians, placed[i].size);
    CHECK(a.min.x >= -3.0F);
    CHECK(a.max.y <= 3.0F);
    for (std::size_t j = i + 1; j < placed.size(); ++j) {
      const Footprint b = footprintOf(
          placed[j].position, placed[j].rotationRadians, placed[j].size);
      CHECK_FALSE(rubblesim::overlaps(a, b, 0.0F));
    }
  }
}

TEST_CASE("Objects keep clear of what is already there") {
  Random random(9);
  // Everything but a thin strip at the right is taken.
  std::vector<Footprint> occupied{{{-3.0F, -3.0F}, {2.0F, 3.0F}}};
  const std::vector<ObjectSpec> placed =
      rubblesim::generateObjects(rule("rubble", 5), random, occupied);

  for (const ObjectSpec &object : placed) {
    CHECK(object.position.x > 2.0F);
  }
}

TEST_CASE("A full area places fewer objects and the scene warns") {
  rubblesim::Scenario scenario;
  GenerationRule crowded = rule("barrier", 50);
  crowded.areaMin = {-1.0F, -1.0F};
  crowded.areaMax = {1.0F, 1.0F};
  scenario.generate = {crowded};
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);

  REQUIRE(scene.warnings.size() == 1);
  CHECK(scene.warnings[0].find("of 50 barrier") != std::string::npos);
}

TEST_CASE("The same seed builds the same world, byte for byte") {
  const rubblesim::Scene first = rubblesim::buildScene(scenarioWithSeed(42));
  const rubblesim::Scene second = rubblesim::buildScene(scenarioWithSeed(42));

  CHECK(first.world.objects().size() == 5 + 27);
  CHECK(sameObjects(first.world, second.world));
}

TEST_CASE("A different seed builds a different layout") {
  const rubblesim::Scene first = rubblesim::buildScene(scenarioWithSeed(42));
  const rubblesim::Scene other = rubblesim::buildScene(scenarioWithSeed(43));

  CHECK_FALSE(sameObjects(first.world, other.world));
}
