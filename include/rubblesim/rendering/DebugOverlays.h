#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/SpatialHash.h"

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
inline constexpr glm::vec3 kVelocity{0.20F, 0.95F, 1.00F};   // cyan arrows
inline constexpr glm::vec3 kCellAlone{0.40F, 0.36F, 0.20F};  // dim: 1 object
inline constexpr glm::vec3 kCellShared{1.00F, 0.85F, 0.20F}; // yellow: 2+
inline constexpr glm::vec3 kPair{0.85F, 0.70F, 1.00F};       // lavender links
inline constexpr glm::vec3 kTrail{1.00F, 0.85F, 0.55F};      // warm: newest
inline constexpr glm::vec3 kTrailOld{0.30F, 0.28F, 0.26F};   // dim: 2 s old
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

// How far ahead a velocity arrow looks, in seconds: the arrow ends where the
// object's centre would be this long from now if it kept its velocity. Half a
// second makes walking pace (1 m/s) 50 cm long.
inline constexpr float kVelocityArrowSeconds = 0.5F;

// Slower than this (metres per second), an object gets no velocity arrow: it
// would be too short to see, and a direction from almost nothing is noise.
inline constexpr float kSlowestDrawnSpeed = 0.01F;

// A cyan arrow from the centre of each awake, movable object along its
// velocity, kVelocityArrowSeconds of travel long (P5.4). Asleep and static
// objects don't move, so they get none; the pusher does. Drawn on top: the
// arrow starts inside the object.
void addVelocities(DebugLines &lines, std::span<const Object> objects);

// The contact graph (P5.6): for each contact, a lavender line from the
// first object's centre through the contact point to the second's, so you
// can follow what touches what. Scenery (walls, floor) is big, so its end
// stops at the contact point instead of running to a centre metres away.
// Drawn on top: centres are inside objects.
void addContactGraph(DebugLines &lines, std::span<const Object> objects,
                     std::span<const Contact> contacts);

// Each occupied broadphase grid cell as a wireframe cube (P5.5): dim where
// one object was listed, yellow where two or more were (the only cells where
// the grid compares objects). In the scene layer: cells are big and many, and
// with depth they read as a 3D grid. Nothing for an engine without our grid
// (cellSize 0).
void addGridCells(DebugLines &lines, std::span<const SpatialHash::Cell> cells,
                  float cellSize);

} // namespace rubblesim
