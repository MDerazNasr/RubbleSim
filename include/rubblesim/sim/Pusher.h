#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

namespace rubblesim {

// The robot pusher: a blade object that the commands drive. It is kinematic:
// its motion comes from the commands, not from forces, and nothing can push it
// back (it has infinite mass, like a wall that moves).
struct Pusher {
  std::uint32_t objectId = 0; // the blade, in the world's objects
  float maxSpeed = 2.0F;      // metres per second
  // Its turn about the vertical axis, in radians; 0 faces -z. The blade's
  // rotation is always exactly this turn.
  float headingRadians = 0.0F;
};

// The blade's velocity for a command's move: the move's direction at up to
// maxSpeed. Moves longer than 1 are shortened to 1, so no command can go
// faster.
glm::vec3 pusherVelocity(const glm::vec2 &move, float maxSpeed);

// The turn about the vertical axis that points the blade's front (-z in its
// own space) along the move. Standing still keeps the current heading.
float pusherHeading(const glm::vec2 &move, float currentHeading);

// The heading (as pusherHeading measures it) of an object turned by
// `rotation`: which way its front (-z in its own space) points, seen from
// above. Tilts are ignored.
float headingOf(const glm::quat &rotation);

// The rotation of a blade with this heading: a turn about the vertical axis.
glm::quat headingRotation(float headingRadians);

// The pusher's velocity with every part removed that would drive it into
// something it can't move: a static object it touches, or a chain of touching
// objects that ends in a static one in the same direction (a crate pinned
// against a wall). What's left lets it slide along walls. Everything else it
// touches is pushed with infinite mass by the solver. `contacts` are this
// step's contacts (they never pair the pusher with static objects).
glm::vec3 unblockedPusherVelocity(std::span<const Object> objects,
                                  std::span<const Contact> contacts,
                                  std::uint32_t pusherId);

// Moves the pusher straight out of any static object it went into this step
// (along the shortest way out), and updates its bounds.
void keepPusherOutOfStatics(std::span<Object> objects, std::uint32_t pusherId);

} // namespace rubblesim
