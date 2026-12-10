#pragma once

#include "rubblesim/sim/Contact.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace rubblesim {

// Where the pushing happened (P9.6): the floor seen from above in square
// cells, like the occupancy grid, each adding up the impulse (newton-
// seconds, the solver's push) of every contact whose point lies over it,
// step after step. A step's impulse is force x time, so the total is the
// force a cell saw, summed over the run: resting weight adds up slowly,
// a hard shove quickly.
class ContactHeatmap {
public:
  // Over the floor from `min` to `max` (x, z) in `cellSize` cells, laid out
  // like OccupancyGrid. Throws std::invalid_argument for a bad size or area.
  ContactHeatmap(glm::vec2 min, glm::vec2 max, float cellSize);

  // Adds one step's contacts. Points outside the area are skipped.
  void add(std::span<const Contact> contacts);
  void clear();

  int width() const { return columns; }
  int depth() const { return rows; }
  float cellSize() const { return size; }
  glm::vec2 origin() const { return low; }
  // The impulse added up in a cell, newton-seconds.
  double at(int column, int row) const;
  double largest() const; // the hottest cell
  double total() const;   // every cell together

private:
  glm::vec2 low;
  float size;
  int columns;
  int rows;
  std::vector<double> cells;
};

} // namespace rubblesim
