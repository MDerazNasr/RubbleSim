#pragma once

#include "rubblesim/physics/PhysicsEngine.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/Sleep.h"
#include "rubblesim/sim/Solver.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace rubblesim {

// Everything in the world that changes over time, in one copyable value.
// Copying it is a complete snapshot; assigning it back restores the world.
struct WorldState {
  std::uint64_t tick = 0; // steps taken since the start
  std::vector<Object> objects;
  InputCommand lastCommand;     // the command of the most recent step
  std::optional<Pusher> pusher; // empty until setPusher is called
  // The contacts found and solved in the most recent step, in pair order.
  ContactSet contacts;
};

// The physical constants of a world. The defaults are plain Earth gravity, no
// damping and a floor at y = 0; a scenario file can change them.
struct PhysicsSettings {
  // Which engine moves the objects (see PhysicsEngine.h).
  PhysicsEngine engine = PhysicsEngine::Box;
  // Acceleration on every free object, in metres per second squared.
  glm::vec3 gravity{0.0F, -9.81F, 0.0F};
  // How quickly free objects lose speed on their own, as a rate per second:
  // each step multiplies velocity by 1 / (1 + linearDamping x timestep).
  // 0 keeps speed forever; 0.05 loses about 5% a second.
  float linearDamping = 0.0F;
  // The height of the ground plane. No free object's bounding box goes below
  // it.
  float floorHeight = 0.0F;
  // The broadphase grid's cell size in metres (see SpatialHash.h).
  float cellSize = 1.0F;
  SolverSettings solver;
  SleepSettings sleep;
};

} // namespace rubblesim
