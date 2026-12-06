#pragma once

#include "rubblesim/sim/Object.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// What a cell of the top-down map holds (P7.1).
enum class CellState : std::uint8_t {
  Free,     // nothing on it
  Occupied, // something stands on it: rubble, a wall
  Robot,    // the pusher is on it
  Cleared,  // rubble stood on it at the start and doesn't any more
};

// How many cells are in each state.
struct OccupancyCounts {
  std::size_t free = 0;
  std::size_t occupied = 0;
  std::size_t robot = 0;
  std::size_t cleared = 0;
  std::size_t total() const { return free + occupied + robot + cleared; }
};

// How clear a stretch of floor is (P7.11): its cells, how many something
// stood on at the start and stands on now, and how many were cleared
// (blocked by rubble at the start, free now). The robot doesn't block.
struct PathClearance {
  std::size_t cells = 0;
  std::size_t blockedAtStart = 0;
  std::size_t blockedNow = 0;
  std::size_t cleared = 0;

  // The share of the path free of anything but the robot, now and at the
  // start, and the share of the start's blocked cells cleared, in percent
  // (100 when there's nothing to share out).
  double freePercent() const { return percentOf(cells - blockedNow, cells); }
  double freeAtStartPercent() const {
    return percentOf(cells - blockedAtStart, cells);
  }
  double clearedPercent() const { return percentOf(cleared, blockedAtStart); }

  static double percentOf(std::size_t part, std::size_t whole);
};

// One line for the headless report and the panel, e.g. "path       Doorway:
// 92.3% free (was 41.0%), cleared 48 of 59 blocked cells (81.4%)".
std::string describeClearance(const std::string &name,
                              const PathClearance &path);

// A top-down map of the floor in square cells (P7.1): which cells something
// stands on, where the robot is, and which cells were blocked at the start
// but are free now. It is how the scenarios measure "path cleared" (P7.3),
// and the kind of map a robot's planner works from.
//
// Rasterizing: an object covers a cell when the cell's centre lies inside
// the object's bounds seen from above (its x and z extent), with the low
// edge included and the high edge not, so two objects that touch never both
// claim the cell on their shared edge. Bounds are axis-aligned, so a turned
// plank covers its bounding rectangle, a little more than the plank.
//
// Objects lying flat at or below `floorHeight` (the floor itself) cover
// nothing.
class OccupancyGrid {
public:
  // A grid over the floor from `min` to `max` (x and z, metres), in cells of
  // `cellSize` metres; the last row and column reach past `max` when the
  // size doesn't divide evenly. Throws std::invalid_argument for a cell size
  // of 0 or less or an empty area.
  OccupancyGrid(glm::vec2 min, glm::vec2 max, float cellSize,
                float floorHeight = 0.0F);

  // Marks the cells from these objects: the robot's (if `robotId` names one)
  // as Robot, any other object's as Occupied, cells blocked by movable
  // objects in the first update but not now as Cleared, the rest Free. The
  // first update is the baseline every later one is compared with.
  void update(std::span<const Object> objects,
              std::optional<std::uint32_t> robotId);
  // Forgets the baseline: the next update becomes the new start.
  void resetBaseline();

  int width() const { return columns; } // cells along x
  int depth() const { return rows; }    // cells along z
  float cellSize() const { return size; }
  glm::vec2 origin() const { return low; } // the corner at min x, min z

  CellState at(int column, int row) const;
  // The cell at the baseline (the first update): the "before" map (P7.10).
  // Free everywhere before any update.
  CellState startAt(int column, int row) const;
  // The cell holding a point, or nothing outside the grid.
  std::optional<glm::ivec2> cellAt(glm::vec2 point) const;
  // A cell's centre on the floor (x, z).
  glm::vec2 centre(int column, int row) const;

  OccupancyCounts counts() const;
  // The same, inside a rectangle of the floor only (cells whose centre is in
  // it): for measuring one corridor or doorway.
  OccupancyCounts countsIn(glm::vec2 min, glm::vec2 max) const;
  // How clear the rectangle is (cells whose centre is in it), compared with
  // the baseline (P7.11).
  PathClearance clearance(glm::vec2 min, glm::vec2 max) const;

private:
  std::size_t index(int column, int row) const;

  glm::vec2 low;
  float size;
  float floor;
  int columns;
  int rows;
  std::vector<CellState> cells;
  // Cells that movable objects covered at the baseline, one per cell; empty
  // until the first update.
  std::vector<bool> blockedAtStart;
  std::vector<CellState> startCells; // the baseline's map
};

} // namespace rubblesim
