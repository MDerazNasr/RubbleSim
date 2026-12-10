#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/SpatialHash.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

using rubblesim::Object;
using rubblesim::ObjectPair;
using rubblesim::SpatialHash;

namespace {

// A box from `low` to `high`, with the given id. Loose unless made static.
Object box(std::uint32_t id, const glm::vec3 &low, const glm::vec3 &high,
           bool isStatic = false) {
  Object object;
  object.id = id;
  object.bounds = {low, high};
  object.isStatic = isStatic;
  return object;
}

// A 1 m cube with its centre at `centre`.
Object cube(std::uint32_t id, const glm::vec3 &centre, float size = 1.0F) {
  const glm::vec3 half(size / 2.0F);
  return box(id, centre - half, centre + half);
}

std::vector<ObjectPair> pairsWith(float cellSize,
                                  const std::vector<Object> &objects) {
  SpatialHash grid(cellSize);
  return grid.findPairs(objects);
}

// `count` boxes of random sizes scattered in a cube of side `extent`.
std::vector<Object> scatter(std::uint64_t seed, int count, float extent) {
  rubblesim::Random random(seed);
  std::vector<Object> objects;
  for (int i = 0; i < count; ++i) {
    const glm::vec3 centre{random.uniform(-extent, extent),
                           random.uniform(-extent, extent),
                           random.uniform(-extent, extent)};
    const glm::vec3 half{random.uniform(0.05F, 0.8F),
                         random.uniform(0.05F, 0.8F),
                         random.uniform(0.05F, 0.8F)};
    objects.push_back(box(static_cast<std::uint32_t>(i), centre - half,
                          centre + half, random.uniform(0.0F, 1.0F) < 0.1F));
  }
  return objects;
}

} // namespace

TEST_CASE("Overlapping boxes are paired, distant ones aren't") {
  const std::vector<Object> objects{cube(0, {0.2F, 0.2F, 0.2F}),
                                    cube(1, {0.6F, 0.2F, 0.2F}),
                                    cube(2, {5.0F, 0.2F, 0.2F})};
  CHECK(pairsWith(1.0F, objects) == std::vector<ObjectPair>{{0, 1}});
}

TEST_CASE("Boxes sharing many cells are paired once") {
  // Two 3 m boxes overlapping almost entirely: they share 27 cells.
  const std::vector<Object> objects{cube(0, {0.0F, 0.0F, 0.0F}, 3.0F),
                                    cube(1, {0.1F, 0.1F, 0.1F}, 3.0F)};
  SpatialHash grid(1.0F);
  CHECK(grid.findPairs(objects) == std::vector<ObjectPair>{{0, 1}});
  CHECK(grid.stats().cellEntries > 27);
}

TEST_CASE("Boxes touching exactly on a cell boundary are paired") {
  // One ends at x = 1 and the other starts there, which is a cell edge.
  const std::vector<Object> objects{
      box(0, {0.2F, 0.0F, 0.0F}, {1.0F, 0.5F, 0.5F}),
      box(1, {1.0F, 0.0F, 0.0F}, {1.7F, 0.5F, 0.5F})};
  CHECK(pairsWith(1.0F, objects) == std::vector<ObjectPair>{{0, 1}});
}

TEST_CASE("Negative coordinates work: cells use floor, not rounding to 0") {
  const std::vector<Object> objects{
      box(0, {-1.6F, -0.4F, -2.5F}, {-1.0F, 0.2F, -2.0F}),
      box(1, {-1.0F, -0.1F, -2.2F}, {-0.3F, 0.0F, -1.5F}),
      box(2, {-0.2F, -0.5F, -1.0F}, {0.3F, 0.5F, 1.0F})};
  CHECK(pairsWith(0.5F, objects) == std::vector<ObjectPair>{{0, 1}});
}

TEST_CASE("Pairs come out sorted, lower id first") {
  // Ids out of order in the list, and in positions that put higher ids in
  // lower cells.
  const std::vector<Object> objects{
      cube(0, {9.0F, 0.0F, 0.0F}), cube(1, {0.0F, 0.0F, 0.0F}),
      cube(2, {9.5F, 0.0F, 0.0F}), cube(3, {0.5F, 0.0F, 0.0F}),
      cube(4, {9.2F, 0.3F, 0.0F})};
  const std::vector<ObjectPair> expected{{0, 2}, {0, 4}, {1, 3}, {2, 4}};
  CHECK(pairsWith(1.0F, objects) == expected);
}

TEST_CASE("Two static objects are never paired, a static and a loose one are") {
  const std::vector<Object> objects{
      box(0, {0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F}, true),
      box(1, {0.5F, 0.0F, 0.0F}, {1.5F, 1.0F, 1.0F}, true),
      box(2, {0.8F, 0.8F, 0.0F}, {1.2F, 1.5F, 1.0F})};
  CHECK(pairsWith(1.0F, objects) == std::vector<ObjectPair>{{0, 2}, {1, 2}});
}

TEST_CASE("The floor slab is kept out of the grid but still found") {
  // A 100 m x 100 m slab would fill 10,000 cells; it's checked directly
  // instead.
  const std::vector<Object> objects{
      box(0, {-50.0F, -0.1F, -50.0F}, {50.0F, 0.0F, 50.0F}, true),
      cube(1, {0.0F, 0.49F, 0.0F}), // its bottom dips into the slab
      cube(2, {3.0F, 2.0F, 0.0F})};
  SpatialHash grid(1.0F);
  CHECK(grid.findPairs(objects) == std::vector<ObjectPair>{{0, 1}});
  CHECK(grid.stats().largeObjects == 1);
  CHECK(grid.stats().cellEntries < 20);
}

TEST_CASE("Two large objects meet each other once") {
  const std::vector<Object> objects{
      box(0, {-20.0F, 0.0F, 0.0F}, {20.0F, 1.0F, 1.0F}),
      box(1, {0.0F, 0.0F, -20.0F}, {1.0F, 1.0F, 20.0F})};
  SpatialHash grid(0.5F);
  CHECK(grid.findPairs(objects) == std::vector<ObjectPair>{{0, 1}});
  CHECK(grid.stats().largeObjects == 2);
}

TEST_CASE("Objects very far away are still handled correctly") {
  // Beyond the cell coordinates' range they share the edge cells: slower,
  // never wrong.
  const std::vector<Object> objects{
      cube(0, {3.0e7F, 0.0F, 0.0F}), cube(1, {3.0e7F, 0.5F, 0.0F}),
      cube(2, {-3.0e7F, 0.0F, 0.0F}), cube(3, {4.0e7F, 0.0F, 0.0F})};
  CHECK(pairsWith(1.0F, objects) == std::vector<ObjectPair>{{0, 1}});
}

TEST_CASE("The cell size changes the speed, never the answer") {
  const std::vector<Object> objects = scatter(7, 300, 6.0F);
  const std::vector<ObjectPair> reference = bruteForcePairs(objects);
  REQUIRE(reference.size() > 50);
  for (const float cellSize : {0.1F, 0.25F, 0.5F, 1.0F, 2.0F, 8.0F, 100.0F}) {
    CAPTURE(cellSize);
    CHECK(pairsWith(cellSize, objects) == reference);
  }
}

TEST_CASE("Far fewer pairs are compared than with the brute force") {
  // 2,000 boxes spread over 40 m: the brute force compares all 1,999,000
  // pairs; the grid only those sharing a cell.
  const std::vector<Object> objects = scatter(3, 2000, 20.0F);
  SpatialHash grid(1.0F);
  CHECK(grid.findPairs(objects) == bruteForcePairs(objects));
  CHECK(grid.stats().candidates < 2000U * 1999U / 2U / 100U);
}

TEST_CASE("The same grid gives the same pairs every call") {
  // It reuses its memory between calls; nothing left over may leak through.
  const std::vector<Object> first = scatter(11, 200, 4.0F);
  const std::vector<Object> second = scatter(12, 50, 2.0F);
  SpatialHash grid(0.5F);
  const std::vector<ObjectPair> once = grid.findPairs(first);
  grid.findPairs(second);
  CHECK(grid.findPairs(first) == once);
  CHECK(grid.findPairs(second) == bruteForcePairs(second));
}

TEST_CASE("A cell size of zero or less is refused") {
  CHECK_THROWS_AS(SpatialHash(0.0F), std::invalid_argument);
  CHECK_THROWS_AS(SpatialHash(-1.0F), std::invalid_argument);
}

TEST_CASE("Boxes either side of 0 are in different cells") {
  // Rounding towards zero instead of down would put x = -0.5 and x = +0.5 in
  // the same cell 0, twice as wide as the others: never a wrong answer, but
  // extra comparisons around the origin.
  const std::vector<Object> objects{
      box(0, {-0.9F, 0.1F, 0.1F}, {-0.1F, 0.9F, 0.9F}),
      box(1, {0.1F, 0.1F, 0.1F}, {0.9F, 0.9F, 0.9F})};
  SpatialHash grid(1.0F);
  CHECK(grid.findPairs(objects).empty());
  CHECK(grid.stats().occupiedCells == 2);
  CHECK(grid.stats().candidates == 0);
}

TEST_CASE("The grid lists the cells it used, with how many objects each held") {
  // Cube 0 spans cells x = 0 and 1 (0.6 to 1.4); cube 1 sits in cell 1 with
  // it; cube 2 is in cell -3 alone, below zero on every axis.
  const std::vector<Object> objects{
      box(0, {0.6F, 0.2F, 0.2F}, {1.4F, 0.8F, 0.8F}),
      cube(1, {1.5F, 0.5F, 0.5F}, 0.4F), cube(2, {-2.5F, -2.5F, -2.5F}, 0.4F)};
  SpatialHash grid(1.0F);
  grid.findPairs(objects);
  const auto cells = grid.occupiedCells();
  REQUIRE(cells.size() == 3);
  CHECK(grid.stats().occupiedCells == cells.size());
  // In key order: by x, then y, then z.
  CHECK(cells[0].coord == glm::ivec3(-3, -3, -3));
  CHECK(cells[0].objects == 1);
  CHECK(cells[1].coord == glm::ivec3(0, 0, 0));
  CHECK(cells[1].objects == 1);
  CHECK(cells[2].coord == glm::ivec3(1, 0, 0));
  CHECK(cells[2].objects == 2);
  // Every entry is counted once.
  std::size_t total = 0;
  for (const SpatialHash::Cell &cell : cells) {
    total += cell.objects;
  }
  CHECK(total == grid.stats().cellEntries);
}

TEST_CASE(
    "Occupied cells are only the last call's; large objects are in none") {
  SpatialHash grid(1.0F);
  grid.findPairs(std::vector<Object>{cube(0, {5.5F, 0.5F, 0.5F}, 0.4F)});
  REQUIRE(grid.occupiedCells().size() == 1);
  const Object floor = box(0, {-50, -1, -50}, {50, 0, 50}); // 10,000 cells
  grid.findPairs(std::vector<Object>{floor, cube(1, {0.5F, 0.5F, 0.5F}, 0.4F)});
  REQUIRE(grid.occupiedCells().size() == 1); // the cube's; the floor's none
  CHECK(grid.occupiedCells()[0].coord == glm::ivec3(0, 0, 0));
  CHECK(grid.stats().largeObjects == 1);
}

TEST_CASE("A cell covers its coordinates times the cell size") {
  const rubblesim::Aabb cell = SpatialHash::cellBounds({-1, 0, 2}, 0.5F);
  CHECK(cell.min == glm::vec3(-0.5F, 0.0F, 1.0F));
  CHECK(cell.max == glm::vec3(0.0F, 0.5F, 1.5F));
  // Far out, the packed coordinates still come back exactly.
  SpatialHash grid(1.0F);
  grid.findPairs(std::vector<Object>{cube(0, {-900.5F, 700.5F, 0.5F}, 0.4F)});
  REQUIRE(grid.occupiedCells().size() == 1);
  CHECK(grid.occupiedCells()[0].coord == glm::ivec3(-901, 700, 0));
}
