#pragma once

#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <vector>

namespace rubblesim {

// A fixed scene to look at: a floor, four walls and one of each kind of object,
// some of them sliding. Colours are only for drawing, so they live beside the
// world, one per object id. P2.8 loads scenes from files instead.
struct DemoScene {
  World world;
  std::vector<glm::vec3> colors;
};

DemoScene makeDemoScene();

// A short drive around the arena for screenshots and clips: forward, right,
// forward, then diagonally back.
ScriptedInput demoDrive();

// What to draw for one frame of the world.
std::vector<DrawItem> drawList(const FrameSnapshot &frame,
                               const std::vector<glm::vec3> &colors);

} // namespace rubblesim
