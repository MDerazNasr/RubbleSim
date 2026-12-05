#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <span>

namespace rubblesim {

// What the debug overlays draw, turned into lines. No OpenGL: unit tested.

// Colours for an object's state, the same in every overlay.
namespace debugColor {
inline constexpr glm::vec3 kStatic{0.75F, 0.75F, 0.80F}; // light grey: scenery
inline constexpr glm::vec3 kPusher{1.00F, 0.30F, 0.90F}; // magenta: driven
inline constexpr glm::vec3 kAwake{0.30F, 1.00F, 0.40F};  // green: moving
inline constexpr glm::vec3 kAsleep{0.40F, 0.55F, 1.00F}; // blue: at rest
} // namespace debugColor

// Which colour an object's state gets: static, pusher, asleep or awake.
glm::vec3 stateColor(const Object &object);

// Each object's bounds as a wireframe box in its state's colour (P5.2): see
// at a glance what can move and what has come to rest.
void addBounds(DebugLines &lines, std::span<const Object> objects);

} // namespace rubblesim
