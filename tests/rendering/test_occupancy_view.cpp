#include "rubblesim/rendering/OccupancyView.h"

#include <doctest/doctest.h>

#include <set>
#include <tuple>
#include <vector>

using rubblesim::CellState;
using rubblesim::OccupancyGrid;
using rubblesim::OccupancyMoment;

namespace {

// A 0.5 m box standing on the floor at (x, z).
rubblesim::Object crate(std::uint32_t id, float x, float z) {
  rubblesim::Object object;
  object.id = id;
  object.transform.position = {x, 0.25F, z};
  object.transform.scale = {0.5F, 0.5F, 0.5F};
  object.bounds = rubblesim::aabbFromTransform(object.transform);
  return object;
}

// A 4 x 3 m floor in 0.5 m cells: 8 columns along x, 6 rows along z.
OccupancyGrid smallGrid() {
  return OccupancyGrid({-2.0F, -1.5F}, {2.0F, 1.5F}, 0.5F);
}

} // namespace

TEST_CASE("Every cell state has its own colour, fully opaque") {
  std::set<std::tuple<int, int, int>> colours;
  for (const CellState state : {CellState::Free, CellState::Occupied,
                                CellState::Robot, CellState::Cleared}) {
    const glm::u8vec4 c = rubblesim::cellColour(state);
    colours.emplace(c.r, c.g, c.b);
    CHECK(c.a == 255);
  }
  CHECK(colours.size() == 4);
}

TEST_CASE("The map's picture: a pixel a cell, north at the top") {
  OccupancyGrid grid = smallGrid();
  // A crate in the north-west corner cell (lowest x, lowest z), the robot
  // in the south-east one.
  std::vector<rubblesim::Object> objects{crate(0, -1.75F, -1.25F),
                                         crate(1, 1.75F, 1.25F)};
  grid.update(objects, 1U);
  const rubblesim::Image now = occupancyImage(grid, OccupancyMoment::Now);
  REQUIRE(now.width == 8);
  REQUIRE(now.height == 6);
  using rubblesim::cellColour;
  CHECK(now.pixel(0, 0) == cellColour(CellState::Occupied)); // top left
  CHECK(now.pixel(7, 5) == cellColour(CellState::Robot));    // bottom right
  CHECK(now.pixel(1, 0) == cellColour(CellState::Free));
  CHECK(now.pixel(0, 1) == cellColour(CellState::Free));

  // The crate is pushed east: before shows it where it was, now shows the
  // old cell cleared and the new one occupied.
  objects[0] = crate(0, -0.75F, -1.25F);
  grid.update(objects, 1U);
  const rubblesim::Image after = occupancyImage(grid, OccupancyMoment::Now);
  const rubblesim::Image before = occupancyImage(grid, OccupancyMoment::Start);
  CHECK(after.pixel(0, 0) == cellColour(CellState::Cleared));
  CHECK(after.pixel(2, 0) == cellColour(CellState::Occupied));
  CHECK(before.pixel(0, 0) == cellColour(CellState::Occupied));
  CHECK(before.pixel(2, 0) == cellColour(CellState::Free));
  CHECK(before.pixel(7, 5) == cellColour(CellState::Robot));
}

TEST_CASE("The start map: free before any update, kept until reset") {
  OccupancyGrid grid = smallGrid();
  CHECK(grid.startAt(0, 0) == CellState::Free);
  std::vector<rubblesim::Object> objects{crate(0, -1.75F, -1.25F)};
  grid.update(objects, std::nullopt);
  objects[0] = crate(0, 1.75F, 1.25F);
  grid.update(objects, std::nullopt);
  CHECK(grid.startAt(0, 0) == CellState::Occupied);
  CHECK(grid.startAt(7, 5) == CellState::Free);
  grid.resetBaseline();
  CHECK(grid.startAt(0, 0) == CellState::Free);
  grid.update(objects, std::nullopt); // the new start
  CHECK(grid.startAt(7, 5) == CellState::Occupied);
  CHECK(grid.startAt(0, 0) == CellState::Free);
}

TEST_CASE("On the floor: a square per cell that isn't free, cleared crossed") {
  OccupancyGrid grid = smallGrid();
  std::vector<rubblesim::Object> objects{crate(0, -1.75F, -1.25F),
                                         crate(1, 1.75F, 1.25F)};
  grid.update(objects, 1U);
  rubblesim::DebugLines lines;
  rubblesim::addOccupancy(lines, grid);
  CHECK(lines.lineCount() == 8); // two squares, nothing for free cells

  objects[0] = crate(0, -0.75F, -1.25F); // one cleared cell now
  grid.update(objects, 1U);
  lines.clear();
  rubblesim::addOccupancy(lines, grid);
  CHECK(lines.lineCount() == 4 + 4 + 5);

  // Just above the floor, inside its cell, in the cell's colour.
  const glm::vec3 cleared =
      glm::vec3(rubblesim::cellColour(CellState::Cleared)) / 255.0F;
  int clearedVertices = 0;
  for (const rubblesim::DebugVertex &vertex : lines.data()) {
    CHECK(vertex.position.y == doctest::Approx(0.02F));
    if (vertex.color == cleared) {
      ++clearedVertices;
      // The cleared cell spans x -2..-1.5, z -1.5..-1, inset 10%.
      CHECK(vertex.position.x >= -1.96F);
      CHECK(vertex.position.x <= -1.54F);
      CHECK(vertex.position.z >= -1.46F);
      CHECK(vertex.position.z <= -1.04F);
    }
  }
  CHECK(clearedVertices == 10);
}
