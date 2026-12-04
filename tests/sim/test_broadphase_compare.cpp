// P3.12: the spatial hash must find exactly the pairs the brute force finds,
// in the same order, in every kind of scene. The brute force is too simple to
// be wrong, so it is the reference.
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/SpatialHash.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::ObjectPair;
using rubblesim::Random;
using rubblesim::SpatialHash;

namespace {

constexpr float kCellSizes[] = {0.25F, 0.5F, 1.0F, 2.0F};

// "missing (3,7) (4,9); extra (1,2)": what differs, for a readable failure.
std::string difference(const std::vector<ObjectPair> &expected,
                       const std::vector<ObjectPair> &found) {
  std::vector<ObjectPair> missing;
  std::vector<ObjectPair> extra;
  std::set_difference(expected.begin(), expected.end(), found.begin(),
                      found.end(), std::back_inserter(missing));
  std::set_difference(found.begin(), found.end(), expected.begin(),
                      expected.end(), std::back_inserter(extra));
  std::ostringstream text;
  text << "missing";
  for (const ObjectPair &pair : missing) {
    text << " (" << pair.first << "," << pair.second << ")";
  }
  text << "; extra";
  for (const ObjectPair &pair : extra) {
    text << " (" << pair.first << "," << pair.second << ")";
  }
  return text.str();
}

// Checks the grid against the brute force for one set of objects.
void checkSame(SpatialHash &grid, const std::vector<Object> &objects) {
  const std::vector<ObjectPair> expected = bruteForcePairs(objects);
  const std::vector<ObjectPair> found = grid.findPairs(objects);
  INFO(difference(expected, found));
  CHECK(found == expected);
}

// Objects placed and sized at random, many of them turned, some static or
// kinematic, now and then a huge one (kept out of the grid).
std::vector<Object> randomScene(Random &random) {
  const int count = static_cast<int>(random.uniform(1.0F, 400.0F));
  const float extent = random.uniform(1.0F, 15.0F);
  std::vector<Object> objects;
  for (int i = 0; i < count; ++i) {
    Object object;
    object.id = static_cast<std::uint32_t>(i);
    object.transform.position = {random.uniform(-extent, extent),
                                 random.uniform(-extent, extent),
                                 random.uniform(-extent, extent)};
    const float kind = random.uniform(0.0F, 1.0F);
    const float scale = kind < 0.02F  ? random.uniform(5.0F, 40.0F) // huge
                        : kind < 0.2F ? random.uniform(0.01F, 0.1F) // tiny
                                      : random.uniform(0.2F, 2.0F);
    object.transform.scale = {scale * random.uniform(0.2F, 1.0F),
                              scale * random.uniform(0.2F, 1.0F),
                              scale * random.uniform(0.2F, 1.0F)};
    if (random.uniform(0.0F, 1.0F) < 0.5F) {
      object.transform.rotationRadians = {random.uniform(-3.2F, 3.2F),
                                          random.uniform(-3.2F, 3.2F),
                                          random.uniform(-3.2F, 3.2F)};
    }
    const float role = random.uniform(0.0F, 1.0F);
    object.isStatic = role < 0.1F;
    object.isKinematic = role >= 0.1F && role < 0.15F;
    object.isSleeping = role >= 0.15F && role < 0.3F;
    object.bounds = rubblesim::aabbFromTransform(object.transform);
    objects.push_back(object);
  }
  return objects;
}

// Boxes whose sides lie exactly on cell edges, often touching: the cases where
// rounding and "touching counts" matter most.
std::vector<Object> snappedScene(Random &random, float cellSize) {
  std::vector<Object> objects;
  const auto onEdge = [&random, cellSize](float low, float high) {
    return std::round(random.uniform(low, high)) * cellSize;
  };
  for (std::uint32_t id = 0; id < 150; ++id) {
    Object object;
    object.id = id;
    const glm::vec3 min{onEdge(-6.0F, 6.0F), onEdge(-2.0F, 2.0F),
                        onEdge(-6.0F, 6.0F)};
    const glm::vec3 size{onEdge(0.5F, 3.0F), onEdge(0.5F, 3.0F),
                         onEdge(0.5F, 3.0F)};
    object.bounds = {min, min + size};
    objects.push_back(object);
  }
  return objects;
}

} // namespace

TEST_CASE("Random scenes: the grid finds exactly the brute force's pairs") {
  // 300 scenes of 1 to 400 objects, each checked with four cell sizes.
  std::size_t pairsChecked = 0;
  for (std::uint64_t seed = 1; seed <= 300; ++seed) {
    Random random(seed);
    const std::vector<Object> objects = randomScene(random);
    pairsChecked += bruteForcePairs(objects).size();
    for (const float cellSize : kCellSizes) {
      CAPTURE(seed);
      CAPTURE(cellSize);
      SpatialHash grid(cellSize);
      checkSame(grid, objects);
    }
  }
  CHECK(pairsChecked > 10000); // the scenes really were crowded
}

TEST_CASE("Boxes lying exactly on cell edges: the same pairs") {
  for (std::uint64_t seed = 1; seed <= 100; ++seed) {
    for (const float cellSize : kCellSizes) {
      CAPTURE(seed);
      CAPTURE(cellSize);
      Random random(seed);
      SpatialHash grid(cellSize);
      checkSame(grid, snappedScene(random, cellSize));
    }
  }
}

TEST_CASE("Generated doorway scenes, while the pusher drives through them") {
  // The real thing: the doorway scenario with 15 different seeds (different
  // rubble), simulated for 3 s with a random drive, compared every 10 steps.
  // Piles, resting contacts, sleeping objects, the floor slab and the walls.
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  int comparisons = 0;
  for (std::uint64_t seed = 1; seed <= 15; ++seed) {
    scenario.seed = seed;
    rubblesim::World world = rubblesim::buildScene(scenario).world;
    Random drive(seed + 1000);
    InputCommand command;
    SpatialHash grid(scenario.cellSize);
    for (int tick = 0; tick < 360; ++tick) {
      if (tick % 30 == 0) {
        command.pusherMove = {drive.uniform(-1.0F, 1.0F),
                              drive.uniform(-1.0F, 1.0F)};
      }
      world.step(command);
      if (tick % 10 == 0) {
        CAPTURE(seed);
        CAPTURE(tick);
        checkSame(grid, world.objects());
        ++comparisons;
      }
    }
  }
  CHECK(comparisons == 15 * 36);
}

TEST_CASE("The world's pairs are the brute force's pairs, step by step") {
  // The contacts the world records come from the grid; they must be exactly
  // the contacts the brute force's pairs would give.
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/collision_test.json");
  rubblesim::World world = rubblesim::buildScene(scenario).world;
  InputCommand forward;
  forward.pusherMove = {0.0F, -1.0F};
  for (int tick = 0; tick < 240; ++tick) {
    // Contacts are made from the objects at the start of the step.
    const std::vector<Object> before = world.objects();
    world.step(forward);
    const std::vector<rubblesim::Contact> expected =
        rubblesim::makeContacts(before, bruteForcePairs(before));
    REQUIRE(world.contacts().size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
      CAPTURE(tick);
      CHECK(world.contacts()[i].first == expected[i].first);
      CHECK(world.contacts()[i].second == expected[i].second);
    }
  }
}
