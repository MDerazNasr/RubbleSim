#include "rubblesim/physics/PhysicsBackend.h"

#include "rubblesim/physics/BoxBackend.h"
#include "rubblesim/physics/MujocoBackend.h"

#include <stdexcept>

namespace rubblesim {

std::string_view engineName(PhysicsEngine engine) {
  switch (engine) {
  case PhysicsEngine::Box:
    return "box";
  case PhysicsEngine::Mujoco:
    return "mujoco";
  }
  return "unknown"; // unreachable; -Wall warns if an engine is missing above
}

std::unique_ptr<PhysicsBackend>
makePhysicsBackend(const PhysicsSettings &settings, float timestepSeconds) {
  switch (settings.engine) {
  case PhysicsEngine::Box:
    return std::make_unique<BoxBackend>(settings, timestepSeconds);
  case PhysicsEngine::Mujoco:
    return std::make_unique<MujocoBackend>(settings, timestepSeconds);
  }
  throw std::invalid_argument("unknown physics engine");
}

} // namespace rubblesim
