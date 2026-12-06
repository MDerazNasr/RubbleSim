#include "rubblesim/sim/Occupancy.h"

#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace rubblesim {

OccupancyGrid::OccupancyGrid(glm::vec2 min, glm::vec2 max, float cellSize,
                             float floorHeight)
    : low(min), size(cellSize), floor(floorHeight) {
  if (!(cellSize > 0.0F) || !(max.x > min.x) || !(max.y > min.y)) {
    throw std::invalid_argument(
        "an occupancy grid needs a cell size above 0 and an area");
  }
  // Round up: a partial cell at the far edge is still a cell.
  columns = static_cast<int>(std::ceil((max.x - min.x) / cellSize));
  rows = static_cast<int>(std::ceil((max.y - min.y) / cellSize));
  cells.assign(static_cast<std::size_t>(columns) *
                   static_cast<std::size_t>(rows),
               CellState::Free);
}

std::size_t OccupancyGrid::index(int column, int row) const {
  return static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) +
         static_cast<std::size_t>(column);
}

CellState OccupancyGrid::at(int column, int row) const {
  return cells[index(column, row)];
}

glm::vec2 OccupancyGrid::centre(int column, int row) const {
  return low + glm::vec2((static_cast<float>(column) + 0.5F) * size,
                         (static_cast<float>(row) + 0.5F) * size);
}

std::optional<glm::ivec2> OccupancyGrid::cellAt(glm::vec2 point) const {
  const glm::vec2 local = (point - low) / size;
  const int column = static_cast<int>(std::floor(local.x));
  const int row = static_cast<int>(std::floor(local.y));
  if (column < 0 || row < 0 || column >= columns || row >= rows) {
    return std::nullopt;
  }
  return glm::ivec2(column, row);
}

namespace {

// The columns (or rows) whose centres lie in [from, to): centre c is at
// origin + (i + 0.5) * size, so i is from ceil((from - origin) / size - 0.5)
// up to, but not including, ceil((to - origin) / size - 0.5). Clamped to the
// grid.
void span(float from, float to, float origin, float size, int count, int &first,
          int &end) {
  first = static_cast<int>(std::ceil((from - origin) / size - 0.5F));
  end = static_cast<int>(std::ceil((to - origin) / size - 0.5F));
  first = std::clamp(first, 0, count);
  end = std::clamp(end, 0, count);
}

} // namespace

void OccupancyGrid::update(std::span<const Object> objects,
                           std::optional<std::uint32_t> robotId) {
  std::vector<bool> blockedNow(cells.size(), false); // by movable objects
  std::vector<CellState> next(cells.size(), CellState::Free);

  // Two passes, robot last, so the robot's cells say Robot even where its
  // bounds overlap a crate's.
  for (int pass = 0; pass < 2; ++pass) {
    for (const Object &object : objects) {
      const bool isRobot = robotId && object.id == *robotId;
      if (isRobot != (pass == 1)) {
        continue;
      }
      if (object.bounds.max.y <= floor + 0.005F) {
        continue; // lying in the floor: the floor itself
      }
      int x0 = 0;
      int x1 = 0;
      int z0 = 0;
      int z1 = 0;
      span(object.bounds.min.x, object.bounds.max.x, low.x, size, columns, x0,
           x1);
      span(object.bounds.min.z, object.bounds.max.z, low.y, size, rows, z0, z1);
      for (int row = z0; row < z1; ++row) {
        for (int column = x0; column < x1; ++column) {
          const std::size_t i = index(column, row);
          next[i] = isRobot ? CellState::Robot : CellState::Occupied;
          if (!isRobot && !object.isStatic) {
            blockedNow[i] = true;
          }
        }
      }
    }
  }

  if (blockedAtStart.empty()) {
    blockedAtStart = blockedNow; // the first update is the start
    startCells = next;           // and its map, for "before" (P7.10)
  }
  for (std::size_t i = 0; i < next.size(); ++i) {
    if (next[i] == CellState::Free && blockedAtStart[i]) {
      next[i] = CellState::Cleared;
    }
  }
  cells = std::move(next);
}

void OccupancyGrid::resetBaseline() {
  blockedAtStart.clear();
  startCells.clear();
}

CellState OccupancyGrid::startAt(int column, int row) const {
  return startCells.empty() ? CellState::Free : startCells[index(column, row)];
}

namespace {

void add(OccupancyCounts &counts, CellState state) {
  switch (state) {
  case CellState::Free:
    ++counts.free;
    break;
  case CellState::Occupied:
    ++counts.occupied;
    break;
  case CellState::Robot:
    ++counts.robot;
    break;
  case CellState::Cleared:
    ++counts.cleared;
    break;
  }
}

} // namespace

OccupancyCounts OccupancyGrid::counts() const {
  OccupancyCounts counts;
  for (const CellState state : cells) {
    add(counts, state);
  }
  return counts;
}

OccupancyCounts OccupancyGrid::countsIn(glm::vec2 min, glm::vec2 max) const {
  OccupancyCounts counts;
  int x0 = 0;
  int x1 = 0;
  int z0 = 0;
  int z1 = 0;
  span(min.x, max.x, low.x, size, columns, x0, x1);
  span(min.y, max.y, low.y, size, rows, z0, z1);
  for (int row = z0; row < z1; ++row) {
    for (int column = x0; column < x1; ++column) {
      add(counts, at(column, row));
    }
  }
  return counts;
}

PathClearance OccupancyGrid::clearance(glm::vec2 min, glm::vec2 max) const {
  PathClearance path;
  int x0 = 0;
  int x1 = 0;
  int z0 = 0;
  int z1 = 0;
  span(min.x, max.x, low.x, size, columns, x0, x1);
  span(min.y, max.y, low.y, size, rows, z0, z1);
  for (int row = z0; row < z1; ++row) {
    for (int column = x0; column < x1; ++column) {
      ++path.cells;
      path.blockedAtStart += startAt(column, row) == CellState::Occupied;
      path.blockedNow += at(column, row) == CellState::Occupied;
      path.cleared += at(column, row) == CellState::Cleared;
    }
  }
  return path;
}

std::string describeClearance(const std::string &name,
                              const PathClearance &path) {
  char line[160];
  std::snprintf(line, sizeof(line),
                "%.1f%% free (was %.1f%%), cleared %zu of %zu blocked cells "
                "(%.1f%%)",
                path.freePercent(), path.freeAtStartPercent(), path.cleared,
                path.blockedAtStart, path.clearedPercent());
  return "path       " + name + ": " + line;
}

double PathClearance::percentOf(std::size_t part, std::size_t whole) {
  return whole == 0
             ? 100.0
             : 100.0 * static_cast<double>(part) / static_cast<double>(whole);
}

} // namespace rubblesim
