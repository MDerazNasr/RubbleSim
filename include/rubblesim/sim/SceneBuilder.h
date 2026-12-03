#pragma once

#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <vector>

namespace rubblesim {

// A world ready to run, and the colour to draw each object (by id). Colours are
// only for drawing, so the world doesn't hold them.
struct Scene {
  World world;
  std::vector<glm::vec3> colors;
};

// Builds the world a scenario describes: floor, four walls, the listed objects,
// then the pusher. Generation rules are added in P2.9.
Scene buildScene(const Scenario &scenario);

} // namespace rubblesim
