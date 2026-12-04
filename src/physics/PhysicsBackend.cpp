#include "rubblesim/physics/PhysicsBackend.h"

#include "rubblesim/physics/BoxBackend.h"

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
    break;
  }
  throw std::invalid_argument("the MuJoCo engine isn't built yet (P4.6)");
}

} // namespace rubblesim
