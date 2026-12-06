#pragma once

#include <string_view>

namespace rubblesim {

// Which physics engine moves a world's objects (decision D38). A scenario picks
// one with "physics": "box" or "physics": "mujoco".
enum class PhysicsEngine {
  // RubbleSim's own engine (Phase 3): every object collides as an upright box
  // and never turns.
  Box,
  // MuJoCo (Phase 4): real shapes and rotation, so things roll and tip.
  Mujoco,
};

// The name used in scenario files: "box" or "mujoco".
std::string_view engineName(PhysicsEngine engine);

} // namespace rubblesim
