#include "rubblesim/sim/Generator.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <glm/gtc/constants.hpp>

#include <cstring>
#include <string>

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

TEST_CASE("A rule's texture changes the looks, not the objects (P10.1)") {
  const rubblesim::Scenario plain = scenarioWithSeed(7);
  rubblesim::Scenario textured = scenarioWithSeed(7);
  for (GenerationRule &r : textured.generate) {
    r.texture = "rubble/concrete.png";
  }
  const rubblesim::Scene a = rubblesim::buildScene(plain);
  const rubblesim::Scene b = rubblesim::buildScene(textured);
  // The same seed's draws, so the same world, byte for byte.
  CHECK(sameObjects(a.world, b.world));
  // Every generated object has the picture, tinted lighter than its shade.
  REQUIRE(b.textures.size() == b.colors.size());
  std::size_t textured_count = 0;
  for (std::size_t id = 0; id < b.colors.size(); ++id) {
    if (b.textures[id] == "rubble/concrete.png") {
      ++textured_count;
      CHECK(b.colors[id].r > a.colors[id].r);
    }
  }
  CHECK(textured_count == 27);
}

TEST_CASE("The demo scenarios' retro look leaves their worlds unchanged") {
  // P10.1 dressed the demos in textures, a room and the robot. Strip all of
  // it again: the worlds built must match byte for byte.
  for (const char *name :
       {"blocked_doorway", "stack_collapse", "narrow_path", "pipe_plank_jam",
        "everyday_objects", "random_room"}) {
    CAPTURE(name);
    rubblesim::Scenario dressed = rubblesim::loadScenario(
        std::string(RUBBLESIM_CONFIG_DIR) + "/" + name + ".json");
    if (dressed.seed == 0) {
      dressed.seed = 3; // random_room asks for a fresh seed
    }
    rubblesim::Scenario plain = dressed;
    plain.pixelHeight = 0;
    if (plain.room) { // keep only what shapes the world: furniture, walls
      rubblesim::RoomSpec bare;
      bare.furniture = plain.room->furniture;
      bare.cutaway = plain.room->cutaway;
      bare.cutawayHeight = plain.room->cutawayHeight;
      plain.room = bare;
    }
    for (ObjectSpec &object : plain.objects) {
      object.texture.clear();
    }
    for (GenerationRule &r : plain.generate) {
      r.texture.clear();
    }
    if (plain.pusher) {
      plain.pusher->robot = false;
    }
    CHECK(sameObjects(rubblesim::buildScene(dressed).world,
                      rubblesim::buildScene(plain).world));
  }
}
