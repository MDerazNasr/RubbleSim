#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

#include <cstdint>

namespace rubblesim {

// An axis-aligned box in world space: the region an object occupies, used to
// find which objects might touch. Phase 3 adds the operations on it.
struct Bounds {
  glm::vec3 min{0.0F, 0.0F, 0.0F};
  glm::vec3 max{0.0F, 0.0F, 0.0F};
};

// Everything the simulation knows about one object. Units are metres,
// kilograms and seconds.
//
// Plain data with no pointers and no hidden padding, so a whole world of
// objects can be copied for a snapshot, saved and hashed byte by byte (Phase
// 5).
struct Object {
  // Assigned in creation order and never reused; also the object's index in the
  // world's list.
  std::uint32_t id = 0;
  Shape shape = Shape::Box;
  Transform transform;
  glm::vec3 velocity{0.0F, 0.0F, 0.0F}; // metres per second

  float mass = 1.0F;        // kilograms; ignored for static objects
  float friction = 0.5F;    // how much sliding is resisted, usually 0 to 1
  float restitution = 0.1F; // bounciness: 0 stops dead, 1 bounces back fully

  bool isStatic = false;    // never moves: floor, walls
  bool isKinematic = false; // moved by commands, not forces: the pusher
  bool isSleeping = false;  // at rest and skipped until something hits it
  // Explicit padding. Without it the compiler leaves one unnamed byte here, to
  // line `bounds` up on 4 bytes, and that byte holds whatever was in memory
  // before: two identical objects could differ byte for byte, breaking
  // comparisons and hashes of the raw bytes. Naming it lets us set it to 0.
  std::uint8_t reserved = 0;

  Bounds bounds; // kept up to date by the world each tick, from Phase 3
};

// 1 / mass, or 0 for objects nothing can push (static or kinematic). The solver
// uses this so that static objects need no special case: a push on them changes
// nothing.
float inverseMass(const Object &object);

} // namespace rubblesim
