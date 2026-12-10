#include "rubblesim/app/DemoScene.h"
#include "rubblesim/rendering/SensorView.h"

#include "rubblesim/rendering/OccupancyView.h"

#include "rubblesim/rendering/RobotModel.h"

#include "rubblesim/rendering/DebugOverlays.h"

#include <glm/gtc/constants.hpp>

namespace rubblesim {

Scene makeDemoScene() {
  Scene scene;
  const auto add = [&scene](Shape shape, const Transform &transform,
                            const glm::vec3 &color, bool isStatic,
                            const glm::vec3 &velocity = {0.0F, 0.0F, 0.0F}) {
    Object object;
    object.shape = shape;
    object.transform = transform;
    object.isStatic = isStatic;
    object.velocity = velocity;
    scene.world.addObject(object);
    scene.colors.push_back(color);
  };
  const glm::vec3 none{0.0F, 0.0F, 0.0F};
  // Position, turn (angles in radians, X then Y then Z) and size.
  const auto place = [](const glm::vec3 &position, const glm::vec3 &angles,
                        const glm::vec3 &size) {
    return Transform{position, rotationFromEulerRadians(angles), size};
  };
  const glm::vec3 wallColor{0.34F, 0.36F, 0.40F};

  // Floor, reaching under the walls. Its top is 1 cm below the grid at y = 0:
  // at the same height the two would flicker (z-fighting).
  add(Shape::Box, place({0.0F, -0.06F, 0.0F}, none, {10.4F, 0.1F, 10.4F}),
      {0.16F, 0.18F, 0.20F}, true);

  // Walls, 1 m high and 0.2 m thick, around a 10 x 10 m area. They stand 1 cm
  // outside it so the grid's outer lines don't flicker against them.
  add(Shape::Box, place({0.0F, 0.5F, -5.11F}, none, {10.42F, 1.0F, 0.2F}),
      wallColor, true);
  add(Shape::Box, place({0.0F, 0.5F, 5.11F}, none, {10.42F, 1.0F, 0.2F}),
      wallColor, true);
  add(Shape::Box, place({-5.11F, 0.5F, 0.0F}, none, {0.2F, 1.0F, 10.02F}),
      wallColor, true);
  add(Shape::Box, place({5.11F, 0.5F, 0.0F}, none, {0.2F, 1.0F, 10.02F}),
      wallColor, true);

  // Crate, plank, pipe (a cylinder laid down by a quarter turn) and drum. All
  // but the crate slide slowly, and the tilted plank drops to the floor.
  // Objects don't collide with each other or the walls yet (P3.4 onwards), so
  // after about ten seconds they pass through the walls.
  add(Shape::Box, place({0.0F, 0.5F, 0.0F}, none, {1.0F, 1.0F, 1.0F}),
      {0.85F, 0.45F, 0.20F}, false);
  add(Shape::Box,
      place({-1.3F, 0.45F, 0.9F}, {0.0F, 0.5F, 0.4F}, {1.6F, 0.2F, 0.5F}),
      {0.35F, 0.55F, 0.75F}, false, {0.0F, 0.0F, 0.3F});
  add(Shape::Cylinder,
      place({-2.6F, 0.2F, -1.0F}, {glm::half_pi<float>(), 0.6F, 0.0F},
            {0.4F, 1.8F, 0.4F}),
      {0.55F, 0.60F, 0.62F}, false, {-0.25F, 0.0F, 0.2F});
  add(Shape::Cylinder, place({1.3F, 0.4F, -2.3F}, none, {0.6F, 0.8F, 0.6F}),
      {0.75F, 0.25F, 0.22F}, false, {0.4F, 0.0F, 0.3F});

  // The robot pusher: a yellow blade 1.4 m wide, 0.5 m high and 0.15 m thick,
  // near the front wall, facing into the arena. It drives at up to 2 m/s.
  add(Shape::Box, place({0.0F, 0.25F, 3.5F}, none, {1.4F, 0.5F, 0.15F}),
      {0.95F, 0.75F, 0.15F}, false);
  scene.world.setPusher(
      static_cast<std::uint32_t>(scene.world.objects().size() - 1), 2.0F);
  return scene;
}

std::vector<CameraSpec> demoCameras() {
  CameraSpec start{"start", {0.0F, 0.5F, 0.0F}, 0.6435F, 0.4636F, 3.354F};
  CameraSpec overview{"overview", {0.0F, 0.0F, 0.0F}, 0.44F, 0.7F, 10.0F};
  return {start, overview, topCamera()};
}

CameraSpec topCamera() {
  // 89 degrees: straight down would make "up" undefined for the camera.
  return {"top",
          {0.0F, 0.0F, 0.0F},
          0.0F,
          89.0F * glm::pi<float>() / 180.0F,
          13.0F};
}

ScriptedInput demoDrive() {
  const auto move = [](float x, float z) {
    InputCommand command;
    command.pusherMove = {x, z};
    return ScriptKey{0, command};
  };
  std::vector<ScriptKey> keys{move(0.0F, -1.0F), move(1.0F, 0.0F),
                              move(0.0F, -1.0F), move(-1.0F, 1.0F)};
  // Forward 0.5 s, right 0.75 s, forward 0.75 s, then back and left.
  keys[1].tick = 60;
  keys[2].tick = 150;
  keys[3].tick = 240;
  return ScriptedInput(keys);
}

void debugLinesFor(const FrameSnapshot &frame, const TrajectoryTrails &trails,
                   const OverlaySettings &overlays, DebugLines &lines,
                   const OccupancyGrid *floorMap, const PathSpec *path,
                   const SensorSpec *sensor) {
  lines.clear();
  const auto on = [&overlays](Overlay overlay) {
    return overlays.isOn(overlay);
  };
  if (on(Overlay::Occupancy) && floorMap != nullptr) {
    addOccupancy(lines, *floorMap); // first: on the floor, under the rest
    if (path != nullptr) {
      addPathOutline(lines, path->min, path->max);
    }
  }
  if (on(Overlay::GridCells)) {
    addGridCells(lines, frame.gridCells, frame.gridCellSize);
  }
  if (on(Overlay::Bounds)) {
    addBounds(lines, frame.objects);
  }
  if (on(Overlay::Trails)) {
    addTrails(lines, trails, frame.objects.size());
  }
  if (on(Overlay::ContactGraph)) {
    addContactGraph(lines, frame.objects, frame.contacts);
  }
  if (on(Overlay::Contacts)) {
    addContacts(lines, frame.contacts);
  }
  if (on(Overlay::Velocities)) {
    addVelocities(lines, frame.objects);
  }
  if (on(Overlay::Sensor) && sensor != nullptr) {
    addSensorFrustum(lines, *sensor); // P9.10
  }
  if (on(Overlay::Axes)) {
    // 1 cm above the floor: a line exactly on the floor fights it for the
    // same depth and flickers ("z-fighting"). 1.5 m long, so the axes reach
    // out past the demo crate at the origin.
    addAxes(lines, {0.0F, 0.01F, 0.0F}, 1.5F);
  }
}

std::vector<DrawItem> drawList(const FrameSnapshot &frame, const Scene &scene,
                               const RobotPose &robotPose) {
  std::vector<DrawItem> items;
  items.reserve(frame.objects.size() + scene.decals.size());
  for (const Object &object : frame.objects) {
    DrawItem item;
    item.shape = object.shape;
    item.transform = object.transform;
    item.color = scene.colors.at(object.id);
    if (object.id < scene.textures.size()) {
      item.texture = scene.textures[object.id];
    }
    if (object.id < scene.tileMetres.size()) {
      item.tileMetres = scene.tileMetres[object.id];
    }
    item.maskId = object.id + 1;
    items.push_back(std::move(item));
  }
  // The robot behind the blade (P7.7): drawn only.
  if (scene.drawRobot && frame.pusherId) {
    for (const ModelPart &part :
         robotModel(frame.objects[*frame.pusherId].transform, robotPose)) {
      DrawItem item;
      item.shape = part.shape;
      item.transform = part.transform;
      item.color = part.color;
      item.texture = part.texture;
      item.maskId = *frame.pusherId + 1; // the robot is the pusher
      items.push_back(std::move(item));
    }
  }
  // Pictures and the rug (P7.6): drawn only, never simulated.
  for (const Scene::Decal &decal : scene.decals) {
    DrawItem item{Shape::Box, decal.transform, glm::vec3(1.0F), decal.texture};
    item.flat = true;
    items.push_back(std::move(item));
  }
  return items;
}

} // namespace rubblesim
