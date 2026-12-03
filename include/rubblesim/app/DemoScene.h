#pragma once

#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <vector>

namespace rubblesim {

// A fixed scene to look at: a floor, four walls and one of each kind of object,
// some of them sliding, and the pusher. Used when no scenario file is given,
// and by the screenshot test.
Scene makeDemoScene();

// Camera presets for the demo scene, and a view straight down that every
// scene gets.
std::vector<CameraSpec> demoCameras();
CameraSpec topCamera();

// A short drive around the arena for screenshots and clips: forward, right,
// forward, then diagonally back.
ScriptedInput demoDrive();

// What to draw for one frame of the world.
std::vector<DrawItem> drawList(const FrameSnapshot &frame,
                               const std::vector<glm::vec3> &colors);

} // namespace rubblesim
