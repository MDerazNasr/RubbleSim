#include "rubblesim/sim/ContactHeatmap.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace rubblesim {

ContactHeatmap::ContactHeatmap(glm::vec2 min, glm::vec2 max, float cellSize)
    : low(min), size(cellSize) {
  if (!(cellSize > 0.0F) || !(max.x > min.x) || !(max.y > min.y)) {
    throw std::invalid_argument("ContactHeatmap: the cell size and area must "
                                "be positive");
  }
  columns = static_cast<int>(std::ceil((max.x - min.x) / cellSize - 1e-4F));
  rows = static_cast<int>(std::ceil((max.y - min.y) / cellSize - 1e-4F));
  cells.assign(
      static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), 0.0);
}

void ContactHeatmap::add(std::span<const Contact> contacts) {
  for (const Contact &contact : contacts) {
    const float cx = (contact.point.x - low.x) / size;
    const float cz = (contact.point.z - low.y) / size;
    if (!(cx >= 0.0F && cz >= 0.0F)) {
      continue; // before the area (or NaN)
    }
    const auto column = static_cast<int>(cx);
    const auto row = static_cast<int>(cz);
    if (column >= columns || row >= rows) {
      continue; // past it
    }
    cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) +
          static_cast<std::size_t>(column)] +=
        std::max(0.0F, contact.normalImpulse);
  }
}

void ContactHeatmap::clear() { std::fill(cells.begin(), cells.end(), 0.0); }

double ContactHeatmap::at(int column, int row) const {
  return cells[static_cast<std::size_t>(row) *
                   static_cast<std::size_t>(columns) +
               static_cast<std::size_t>(column)];
}

double ContactHeatmap::largest() const {
  return cells.empty() ? 0.0 : *std::max_element(cells.begin(), cells.end());
}

double ContactHeatmap::total() const {
  return std::accumulate(cells.begin(), cells.end(), 0.0);
}

} // namespace rubblesim
