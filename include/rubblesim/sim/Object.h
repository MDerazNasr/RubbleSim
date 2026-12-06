#pragma once

#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

#include <cstdint>

namespace rubblesim {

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
  // How fast it spins, in radians per second, as a vector: its direction is
  // the axis it turns about (right-hand rule) and its length the rate, in
  // world axes. The box engine keeps it at zero; MuJoCo sets it.
  glm::vec3 angularVelocity{0.0F, 0.0F, 0.0F};

  float mass = 1.0F;     // kilograms; ignored for static objects
  float friction = 0.5F; // how much sliding is resisted, usually 0 to 1
  // Bounciness: 0 stops dead, 1 bounces back fully. Only the box engine uses
  // it; MuJoCo's contacts don't bounce (P4.6 lesson).
  float restitution = 0.1F;
  // How much rolling is resisted, in metres: the resisting turning force is
  // this times how hard the object presses down. 0 rolls on for ever; a
  // football on grass is about 0.01. Only MuJoCo uses it: the box engine
  // doesn't roll anything.
  float rollingFriction = 0.001F;

  bool isStatic = false;    // never moves: floor, walls
  bool isKinematic = false; // moved by commands, not forces: the pusher
  bool isSleeping = false;  // at rest and skipped until something hits it
  // Explicit padding. Without it the compiler leaves one unnamed byte here, to
  // line `bounds` up on 4 bytes, and that byte holds whatever was in memory
  // before: two identical objects could differ byte for byte, breaking
  // comparisons and hashes of the raw bytes. Naming it lets us set it to 0.
  std::uint8_t reserved = 0;

  Aabb bounds; // the region it occupies; the world keeps it up to date
  // How long it has been slower than the sleep speed limit, in seconds; it
  // falls asleep when this reaches the limit (see Sleep.h).
  float restSeconds = 0.0F;
};

// 1 / mass, or 0 for objects nothing can push (static or kinematic). The solver
// uses this so that static objects need no special case: a push on them changes
// nothing.
float inverseMass(const Object &object);

} // namespace rubblesim
