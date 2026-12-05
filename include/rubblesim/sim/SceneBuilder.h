#pragma once

#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <string>
#include <vector>

namespace rubblesim {

// A world ready to run, and the colour to draw each object (by id). Colours are
// only for drawing, so the world doesn't hold them.
struct Scene {
  World world;
  std::vector<glm::vec3> colors;
  // Each object's texture name, by id (P7.2); missing or empty: none.
  std::vector<std::string> textures;
  // Problems worth telling the user, such as rubble that found no room.
  std::vector<std::string> warnings;
};

// Builds the world a scenario describes: floor, four walls, the listed objects,
// the generated objects (placed from the seed), then the pusher. The same
// scenario always builds the same world.
Scene buildScene(const Scenario &scenario);

} // namespace rubblesim
