#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/rendering/Overlays.h"
#include "rubblesim/rendering/RobotModel.h"
#include "rubblesim/rendering/TrajectoryTrails.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <glm/vec3.hpp>

#include <string>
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
// The robot model (P7.7) stands as `robotPose` says (P7.8).
std::vector<DrawItem> drawList(const FrameSnapshot &frame, const Scene &scene,
                               const RobotPose &robotPose = {});

// The debug lines for one frame, replacing what `lines` held: each overlay
// that is on, of the occupied broadphase cells (box engine), every object's
// bounds coloured by state, recent trails of moving objects, the contact
// graph, contacts with their normals, velocity arrows on moving objects, and
// the world's axes. (Object ids are text, drawn by the panel.)
void debugLinesFor(const FrameSnapshot &frame, const TrajectoryTrails &trails,
                   const OverlaySettings &overlays, DebugLines &lines,
                   const OccupancyGrid *floorMap = nullptr,
                   const PathSpec *path = nullptr,
                   const SensorSpec *sensor = nullptr);

} // namespace rubblesim
