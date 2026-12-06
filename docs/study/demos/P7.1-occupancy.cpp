// P7.1: the doorway's floor map at the start and after 5 s of the demo
// drive, written as two PPM pictures (one pixel per 10 cm cell, scaled up 4
// times). Built against build/librubblesim_core.a, like P6.7's experiment.
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/SceneBuilder.h"

#include <cstdio>
#include <fstream>
#include <string>

using namespace rubblesim;

namespace {

void save(const OccupancyGrid &grid, const std::string &path) {
  constexpr int kScale = 4;
  std::ofstream file(path, std::ios::binary);
  file << "P6\n"
       << grid.width() * kScale << " " << grid.depth() * kScale << "\n255\n";
  // Row 0 is the far side (most negative z): drawn at the top, as seen
  // from above with +z towards the viewer.
  for (int row = 0; row < grid.depth(); ++row) {
    for (int dy = 0; dy < kScale; ++dy) {
      for (int column = 0; column < grid.width(); ++column) {
        unsigned char rgb[3] = {32, 36, 40}; // free: dark floor
        switch (grid.at(column, row)) {
        case CellState::Occupied:
          rgb[0] = 214, rgb[1] = 120, rgb[2] = 48; // orange
          break;
        case CellState::Robot:
          rgb[0] = 230, rgb[1] = 60, rgb[2] = 200; // magenta, like its box
          break;
        case CellState::Cleared:
          rgb[0] = 60, rgb[1] = 200, rgb[2] = 110; // green
          break;
        case CellState::Free:
          break;
        }
        for (int dx = 0; dx < kScale; ++dx) {
          file.write(reinterpret_cast<const char *>(rgb), 3);
        }
      }
    }
  }
}

} // namespace

int main() {
  const Scenario scenario = loadScenario("configs/blocked_doorway.json");
  Scene scene = buildScene(scenario);
  const glm::vec2 half{scenario.arena.width / 2.0F,
                       scenario.arena.depth / 2.0F};
  OccupancyGrid grid(-half, half, 0.1F);
  const auto robot = scene.world.state().pusher->objectId;
  grid.update(scene.world.objects(), robot);
  save(grid, "build/p411/occ_start.ppm");
  // The demo drive: forwards, right, forwards, then back left (as headless).
  for (int tick = 0; tick < 600; ++tick) {
    const glm::vec2 move = tick < 60    ? glm::vec2(0, -1)
                           : tick < 150 ? glm::vec2(1, 0)
                           : tick < 240 ? glm::vec2(0, -1)
                                        : glm::vec2(-1, 1);
    scene.world.step({move});
  }
  grid.update(scene.world.objects(), robot);
  save(grid, "build/p411/occ_end.ppm");
  const OccupancyCounts counts = grid.counts();
  std::printf("free %zu occupied %zu robot %zu cleared %zu\n", counts.free,
              counts.occupied, counts.robot, counts.cleared);
}
