#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <span>

namespace rubblesim {

// What the debug overlays draw, turned into lines. No OpenGL: unit tested.

// Colours for an object's state, the same in every overlay.
namespace debugColor {
inline constexpr glm::vec3 kStatic{0.75F, 0.75F, 0.80F};  // light grey: scenery
inline constexpr glm::vec3 kPusher{1.00F, 0.30F, 0.90F};  // magenta: driven
inline constexpr glm::vec3 kAwake{0.30F, 1.00F, 0.40F};   // green: moving
inline constexpr glm::vec3 kContact{1.00F, 1.00F, 1.00F}; // white points
inline constexpr glm::vec3 kNormal{1.00F, 0.55F, 0.10F};  // orange arrows
inline constexpr glm::vec3 kAsleep{0.40F, 0.55F, 1.00F};  // blue: at rest
} // namespace debugColor

// Which colour an object's state gets: static, pusher, asleep or awake.
glm::vec3 stateColor(const Object &object);

// Each object's bounds as a wireframe box in its state's colour (P5.2): see
// at a glance what can move and what has come to rest.
void addBounds(DebugLines &lines, std::span<const Object> objects);

// How long a contact's normal arrow is for a given strength (newton-seconds
// in one step): 5 cm for a bare touch, growing with the square root of the
// strength (so a hit 100 times harder is 10 times longer, not 100), at most
// 1 m. A 10 kg crate resting on another (0.8 N s) gets about 14 cm.
float normalArrowLength(float strength);

// An arrow from `from` along the unit vector `direction`, `length` long, with
// a small two-line head at the tip.
void addArrow(DebugLines &lines, const glm::vec3 &from,
              const glm::vec3 &direction, float length, const glm::vec3 &color,
              DebugLayer layer);

// Each contact as a small white cross at its point, and an orange arrow along
// its normal (the way `second` is pushed) sized by its strength (P5.3).
// Drawn on top of everything: contacts are often hidden between objects.
void addContacts(DebugLines &lines, std::span<const Contact> contacts);

} // namespace rubblesim
