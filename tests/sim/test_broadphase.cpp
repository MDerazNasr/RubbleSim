#include "rubblesim/sim/Broadphase.h"
#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <algorithm>

using rubblesim::bruteForcePairs;
using rubblesim::Object;
using rubblesim::ObjectPair;

namespace {

// A 1 m box centred at `position`, with its id and bounds filled in as the
// world would.
Object box(std::uint32_t id, const glm::vec3 &position) {
  Object object;
  object.id = id;
  object.transform.position = position;
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

Object wall(std::uint32_t id, const glm::vec3 &position) {
  Object object = box(id, position);
  object.isStatic = true;
  return object;
}

Object pusher(std::uint32_t id, const glm::vec3 &position) {
  Object object = box(id, position);
  object.isKinematic = true;
  return object;
}

} // namespace

TEST_CASE("No objects or one object give no pairs") {
  CHECK(bruteForcePairs({}).empty());
  const std::vector<Object> one{box(0, {0.0F, 0.0F, 0.0F})};
  CHECK(bruteForcePairs(one).empty()); // never paired with itself
}

TEST_CASE("Overlapping boxes form one pair, lower id first") {
  const std::vector<Object> objects{box(0, {0.0F, 0.0F, 0.0F}),
                                    box(1, {0.5F, 0.0F, 0.0F})};
  CHECK(bruteForcePairs(objects) == std::vector<ObjectPair>{{0, 1}});
}

TEST_CASE("Separated boxes form no pair; touching boxes do") {
  const std::vector<Object> apart{box(0, {0.0F, 0.0F, 0.0F}),
                                  box(1, {1.5F, 0.0F, 0.0F})};
  CHECK(bruteForcePairs(apart).empty());
  const std::vector<Object> touching{box(0, {0.0F, 0.0F, 0.0F}),
                                     box(1, {1.0F, 0.0F, 0.0F})};
  CHECK(bruteForcePairs(touching).size() == 1);
}

TEST_CASE("Only pairs where something can respond are kept") {
  const glm::vec3 here{0.0F, 0.0F, 0.0F};
  using rubblesim::canInteract;
  CHECK(canInteract(box(0, here), box(1, here)));    // two loose objects
  CHECK(canInteract(box(0, here), wall(1, here)));   // loose and wall
  CHECK(canInteract(pusher(0, here), box(1, here))); // pusher and loose
  CHECK_FALSE(canInteract(wall(0, here), wall(1, here)));
  CHECK_FALSE(canInteract(pusher(0, here), wall(1, here)));
  CHECK_FALSE(canInteract(pusher(0, here), pusher(1, here)));

  Object sleeper = box(1, here);
  sleeper.isSleeping = true; // a hit must be able to wake it
  CHECK(canInteract(pusher(0, here), sleeper));

  // All overlapping: only the pairs with the loose box (id 2) are found.
  const std::vector<Object> objects{wall(0, here), pusher(1, here),
                                    box(2, here), wall(3, here)};
  CHECK(bruteForcePairs(objects) ==
        std::vector<ObjectPair>{{0, 2}, {1, 2}, {2, 3}});
}

TEST_CASE("A pile where everything overlaps gives n(n-1)/2 pairs") {
  std::vector<Object> pile;
  for (std::uint32_t id = 0; id < 10; ++id) {
    pile.push_back(box(id, {0.05F * static_cast<float>(id), 0.0F, 0.0F}));
  }
  CHECK(bruteForcePairs(pile).size() == 45);
}

TEST_CASE("Pairs come out sorted and without duplicates") {
  rubblesim::Random random(7);
  std::vector<Object> objects;
  for (std::uint32_t id = 0; id < 60; ++id) {
    objects.push_back(box(
        id, {random.uniform(-3.0F, 3.0F), 0.5F, random.uniform(-3.0F, 3.0F)}));
  }
  const std::vector<ObjectPair> pairs = bruteForcePairs(objects);

  REQUIRE(!pairs.empty());
  CHECK(std::is_sorted(pairs.begin(), pairs.end()));
  CHECK(std::adjacent_find(pairs.begin(), pairs.end()) == pairs.end());
  for (const ObjectPair &pair : pairs) {
    CHECK(pair.first < pair.second);
    CHECK(rubblesim::overlaps(objects[pair.first].bounds,
                              objects[pair.second].bounds));
  }
}

TEST_CASE("Pairs use the stored bounds") {
  // The broadphase reads `bounds`, which the world keeps up to date; it never
  // recomputes them from the transform.
  Object far = box(1, {10.0F, 0.0F, 0.0F});
  far.bounds = box(1, {0.0F, 0.0F, 0.0F}).bounds;
  const std::vector<Object> objects{box(0, {0.0F, 0.0F, 0.0F}), far};
  CHECK(bruteForcePairs(objects).size() == 1);
}

TEST_CASE("In the doorway scene the walls never pair with each other") {
  const rubblesim::Scene scene = rubblesim::buildScene(
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json"));
  const auto &objects = scene.world.objects();
  for (const ObjectPair &pair : bruteForcePairs(objects)) {
    CHECK(rubblesim::canInteract(objects[pair.first], objects[pair.second]));
  }
  // The 4 rubble pairs whose boxes overlap at the start (seen in P3.1).
  const std::vector<ObjectPair> pairs = bruteForcePairs(objects);
  CHECK(std::count_if(pairs.begin(), pairs.end(), [&](const ObjectPair &p) {
          return !objects[p.first].isStatic && !objects[p.second].isStatic;
        }) == 4);
}
