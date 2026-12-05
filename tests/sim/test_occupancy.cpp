#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <doctest/doctest.h>

#include <stdexcept>

using rubblesim::CellState;
using rubblesim::Object;
using rubblesim::OccupancyGrid;

namespace {

// A box standing on the floor: centre (x, z), size along x and z.
Object box(std::uint32_t id, float x, float z, float sizeX, float sizeZ,
           bool isStatic = false) {
  Object object;
  object.id = id;
  object.isStatic = isStatic;
  object.transform.position = {x, 0.25F, z};
  object.transform.scale = {sizeX, 0.5F, sizeZ};
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

// The cells in a state, as (column, row) pairs, for exact comparisons.
std::vector<glm::ivec2> cellsIn(const OccupancyGrid &grid, CellState state) {
  std::vector<glm::ivec2> found;
  for (int row = 0; row < grid.depth(); ++row) {
    for (int column = 0; column < grid.width(); ++column) {
      if (grid.at(column, row) == state) {
        found.emplace_back(column, row);
      }
    }
  }
  return found;
}

} // namespace

TEST_CASE("A grid covers its area in whole cells") {
  const OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  CHECK(grid.width() == 20);
  CHECK(grid.depth() == 20);
  CHECK(grid.counts().free == 400);
  CHECK(grid.counts().total() == 400);
  // A size that doesn't divide: the last cell reaches past the edge.
  const OccupancyGrid odd({0.0F, 0.0F}, {1.0F, 0.25F}, 0.3F);
  CHECK(odd.width() == 4);
  CHECK(odd.depth() == 1);

  CHECK_THROWS_AS(OccupancyGrid({0, 0}, {1, 1}, 0.0F), std::invalid_argument);
  CHECK_THROWS_AS(OccupancyGrid({0, 0}, {0, 1}, 0.5F), std::invalid_argument);
}

TEST_CASE("Points map to cells, and cells have centres") {
  const OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  CHECK(grid.cellAt({-5.0F, -5.0F}) == glm::ivec2(0, 0));
  CHECK(grid.cellAt({0.0F, 0.0F}) == glm::ivec2(10, 10));
  CHECK(grid.cellAt({-0.01F, 0.26F}) == glm::ivec2(9, 10));
  CHECK(grid.cellAt({4.99F, 4.99F}) == glm::ivec2(19, 19));
  CHECK_FALSE(grid.cellAt({5.0F, 0.0F}).has_value()); // the far edge is out
  CHECK_FALSE(grid.cellAt({0.0F, -5.01F}).has_value());
  CHECK(grid.centre(10, 10) == glm::vec2(0.25F, 0.25F));
  CHECK(grid.centre(0, 19) == glm::vec2(-4.75F, 4.75F));
}

TEST_CASE("An object covers the cells whose centres it stands over") {
  OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  // A 1 m crate centred on the origin covers x and z from -0.5 to 0.5: the
  // centres -0.25 and 0.25 in each direction, 2 x 2 cells.
  const Object crate = box(0, 0.0F, 0.0F, 1.0F, 1.0F);
  grid.update(std::span(&crate, 1), std::nullopt);
  CHECK(cellsIn(grid, CellState::Occupied) ==
        std::vector<glm::ivec2>{{9, 9}, {10, 9}, {9, 10}, {10, 10}});
  CHECK(grid.counts().occupied == 4);
  CHECK(grid.counts().free == 396);

  // Over a cell edge but missing every centre (x and z from 0.3 to 0.6;
  // centres at 0.25 and 0.75): covers nothing. Counting any overlap would
  // claim two cells in each direction.
  OccupancyGrid thin({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  const Object rod = box(0, 0.45F, 0.45F, 0.3F, 0.3F);
  thin.update(std::span(&rod, 1), std::nullopt);
  CHECK(thin.counts().occupied == 0);
}

TEST_CASE("Two objects that touch don't both claim their shared edge") {
  OccupancyGrid grid({0.0F, 0.0F}, {4.0F, 1.0F}, 0.5F);
  // Side by side, touching at x = 1.25, which is a cell centre: the low edge
  // counts, the high edge doesn't, so the centre goes to the right-hand one.
  const std::vector<Object> pair = {box(0, 0.75F, 0.5F, 1.0F, 1.0F),
                                    box(1, 1.75F, 0.5F, 1.0F, 1.0F)};
  grid.update(pair, std::nullopt);
  CHECK(grid.counts().occupied == 8); // 2 x 2 each, none counted twice
  OccupancyGrid one({0.0F, 0.0F}, {4.0F, 1.0F}, 0.5F);
  one.update(std::span(&pair[0], 1), std::nullopt);
  CHECK(one.counts().occupied == 4);
  CHECK(one.at(2, 0) == CellState::Free); // centre 1.25: not the left box's
}

TEST_CASE("The floor covers nothing; walls do; the area clips") {
  OccupancyGrid grid({-2.0F, -2.0F}, {2.0F, 2.0F}, 0.5F);
  Object floor = box(0, 0.0F, 0.0F, 10.0F, 10.0F, true);
  floor.transform.position.y = -0.06F;
  floor.transform.scale.y = 0.1F; // top at -0.01
  floor.bounds = rubblesim::aabbFromTransform(floor.transform);
  const Object wall = box(1, 0.0F, 1.75F, 10.0F, 0.5F, true); // across the top
  grid.update(std::vector<Object>{floor, wall}, std::nullopt);
  CHECK(grid.counts().occupied == 8); // one row of 8 inside the area
  CHECK(cellsIn(grid, CellState::Occupied).front() == glm::ivec2(0, 7));
}

TEST_CASE("The robot's cells say Robot, even over a crate") {
  OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  const std::vector<Object> objects = {box(0, 0.0F, 0.0F, 1.0F, 1.0F),
                                       box(1, 0.5F, 0.0F, 1.0F, 0.5F)};
  grid.update(objects, 1u);
  // The robot (id 1) covers x 0 to 1 and z -0.25 to 0.25: centres x 0.25
  // and 0.75, and z -0.25 only (0.25 is its high edge, not included). Two
  // cells, one of them over the crate.
  CHECK(cellsIn(grid, CellState::Robot) ==
        std::vector<glm::ivec2>{{10, 9}, {11, 9}});
  CHECK(grid.counts().robot == 2);
  CHECK(grid.counts().occupied == 3); // the crate's 4, less the shared one
}

TEST_CASE("Cells blocked by rubble at the start and free now are Cleared") {
  OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  std::vector<Object> objects = {box(0, 0.0F, 0.0F, 1.0F, 1.0F),
                                 box(1, 3.0F, 3.0F, 1.0F, 1.0F, true),
                                 box(2, -3.0F, -3.0F, 0.5F, 0.5F)};
  grid.update(objects, 2u); // the baseline
  CHECK(grid.counts().cleared == 0);

  // The crate is pushed 1 m along x: from x -0.5..0.5 to 0.5..1.5, so its
  // 4 old cells are all left behind. The robot moved onto one of them.
  objects[0] = box(0, 1.0F, 0.0F, 1.0F, 1.0F);
  objects[2] = box(2, -0.25F, -0.25F, 0.5F, 0.5F);
  grid.update(objects, 2u);
  CHECK(grid.at(9, 9) == CellState::Robot); // cleared, but the robot is here
  CHECK(grid.at(10, 9) == CellState::Cleared);
  CHECK(grid.at(9, 10) == CellState::Cleared);
  CHECK(grid.at(10, 10) == CellState::Cleared);
  CHECK(grid.at(11, 9) == CellState::Occupied); // where the crate is now
  CHECK(grid.counts().cleared == 3);
  // The robot's old cell wasn't rubble: just free again.
  CHECK(grid.at(3, 3) == CellState::Free);
  // A static object never moves, so it never clears.
  CHECK(grid.at(16, 16) == CellState::Occupied);

  grid.resetBaseline();
  grid.update(objects, 2u); // now the start
  CHECK(grid.counts().cleared == 0);
}

TEST_CASE("Counting inside a rectangle") {
  OccupancyGrid grid({-5.0F, -5.0F}, {5.0F, 5.0F}, 0.5F);
  const Object crate = box(0, 0.0F, 0.0F, 1.0F, 1.0F);
  grid.update(std::span(&crate, 1), std::nullopt);
  const auto doorway = grid.countsIn({-0.5F, -1.0F}, {0.5F, 1.0F});
  CHECK(doorway.total() == 8); // 2 columns x 4 rows
  CHECK(doorway.occupied == 4);
  CHECK(doorway.free == 4);
}

TEST_CASE("The doorway scenario's map") {
  rubblesim::Scenario scenario =
      rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json");
  const rubblesim::Scene scene = rubblesim::buildScene(scenario);
  const float halfWidth = scenario.arena.width / 2.0F;
  const float halfDepth = scenario.arena.depth / 2.0F;
  OccupancyGrid grid({-halfWidth, -halfDepth}, {halfWidth, halfDepth}, 0.1F);
  grid.update(scene.world.objects(), scene.world.state().pusher->objectId);
  const auto counts = grid.counts();
  CHECK(counts.total() == 100 * 100);
  CHECK(counts.robot > 0);
  CHECK(counts.occupied > counts.robot);
  CHECK(counts.free > counts.occupied); // mostly open floor
  CHECK(counts.cleared == 0);
  // The two half walls of the doorway are static and inside the area.
  const auto wall = grid.cellAt({-2.9F, 0.0F});
  REQUIRE(wall.has_value());
  CHECK(grid.at(wall->x, wall->y) == CellState::Occupied);
}
