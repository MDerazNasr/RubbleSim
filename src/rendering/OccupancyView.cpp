#include "rubblesim/rendering/OccupancyView.h"

namespace rubblesim {

glm::u8vec4 cellColour(CellState state) {
  switch (state) {
  case CellState::Free:
    return {38, 36, 40, 255};
  case CellState::Occupied:
    return {214, 128, 52, 255};
  case CellState::Robot:
    return {70, 150, 240, 255};
  case CellState::Cleared:
    return {90, 220, 110, 255};
  }
  return {255, 0, 255, 255}; // unreachable: -Wall warns if a state is missing
}

Image occupancyImage(const OccupancyGrid &grid, OccupancyMoment moment) {
  Image image(grid.width(), grid.depth(), cellColour(CellState::Free));
  for (int row = 0; row < grid.depth(); ++row) {
    for (int column = 0; column < grid.width(); ++column) {
      const CellState state = moment == OccupancyMoment::Now
                                  ? grid.at(column, row)
                                  : grid.startAt(column, row);
      image.setPixel(column, row, cellColour(state));
    }
  }
  return image;
}

void addOccupancy(DebugLines &lines, const OccupancyGrid &grid) {
  // 2 cm up: on the floor the lines would flicker against it (z-fighting),
  // and the rug lies at 5 mm.
  constexpr float kHeight = 0.02F;
  const float half = grid.cellSize() * 0.4F; // 10% gap each side
  for (int row = 0; row < grid.depth(); ++row) {
    for (int column = 0; column < grid.width(); ++column) {
      const CellState state = grid.at(column, row);
      if (state == CellState::Free) {
        continue;
      }
      const glm::vec3 colour = glm::vec3(cellColour(state)) / 255.0F;
      const glm::vec2 c = grid.centre(column, row);
      const glm::vec3 a{c.x - half, kHeight, c.y - half};
      const glm::vec3 b{c.x + half, kHeight, c.y - half};
      const glm::vec3 d{c.x - half, kHeight, c.y + half};
      const glm::vec3 e{c.x + half, kHeight, c.y + half};
      lines.line(a, b, colour);
      lines.line(b, e, colour);
      lines.line(e, d, colour);
      lines.line(d, a, colour);
      if (state == CellState::Cleared) {
        lines.line(a, e, colour);
      }
    }
  }
}

void addPathOutline(DebugLines &lines, glm::vec2 min, glm::vec2 max) {
  constexpr float kHeight = 0.025F; // just above the cells' squares
  const glm::vec3 white{1.0F, 1.0F, 1.0F};
  const glm::vec3 a{min.x, kHeight, min.y};
  const glm::vec3 b{max.x, kHeight, min.y};
  const glm::vec3 c{max.x, kHeight, max.y};
  const glm::vec3 d{min.x, kHeight, max.y};
  lines.line(a, b, white);
  lines.line(b, c, white);
  lines.line(c, d, white);
  lines.line(d, a, white);
}

} // namespace rubblesim
