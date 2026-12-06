#include "rubblesim/sim/Pusher.h"

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <deque>
#include <optional>
#include <vector>

namespace rubblesim {

namespace {
// Smaller moves count as standing still, so tiny noise doesn't spin the blade.
constexpr float kDeadZone = 1e-3F;

// The direction from object `from` to the other object of a contact.
glm::vec3 directionFrom(const Contact &contact, std::uint32_t from) {
  return contact.first == from ? contact.normal : -contact.normal;
}

// True if `start` can't move along `direction`: following touching objects in
// that direction (never back through the pusher) reaches a static object.
// Breadth-first over the contacts, each object visited once, so long piles
// cost no more than their contacts.
bool isBlocked(std::span<const Object> objects,
               std::span<const Contact> contacts, std::uint32_t start,
               std::uint32_t pusherId, const glm::vec3 &direction) {
  std::vector<bool> visited(objects.size(), false);
  std::deque<std::uint32_t> queue{start};
  visited[start] = true;
  while (!queue.empty()) {
    const std::uint32_t id = queue.front();
    queue.pop_front();
    for (const Contact &contact : contacts) {
      if (contact.first != id && contact.second != id) {
        continue;
      }
      const std::uint32_t other =
          contact.first == id ? contact.second : contact.first;
      // Normals are along x, y or z, so "the same direction" is exact.
      if (other == pusherId ||
          glm::dot(directionFrom(contact, id), direction) < 0.5F) {
        continue;
      }
      if (objects[other].isStatic) {
        return true;
      }
      if (!visited[other]) {
        visited[other] = true;
        queue.push_back(other);
      }
    }
  }
  return false;
}

// Removes the part of `velocity` going along `direction` (if it goes that way).
void stopGoing(glm::vec3 &velocity, const glm::vec3 &direction) {
  const float along = glm::dot(velocity, direction);
  if (along > 0.0F) {
    velocity -= direction * along;
  }
}
} // namespace

glm::vec3 pusherVelocity(const glm::vec2 &move, float maxSpeed) {
  glm::vec2 capped = move;
  const float length = glm::length(move);
  if (length > 1.0F) {
    capped /= length;
  }
  // The move is on the floor: its second part is z, and the blade never climbs.
  return {capped.x * maxSpeed, 0.0F, capped.y * maxSpeed};
}

float pusherHeading(const glm::vec2 &move, float currentHeading) {
  if (glm::length(move) < kDeadZone) {
    return currentHeading;
  }
  // Turning by angle a about y takes the front (0, 0, -1) to (-sin a, 0, -cos
  // a). Setting that equal to the move gives a = atan2(-x, -z).
  return std::atan2(-move.x, -move.y);
}

float headingOf(const glm::quat &rotation) {
  // Where the front ends up, flattened onto the floor; the same atan2 as
  // pusherHeading.
  const glm::vec3 front = rotation * glm::vec3(0.0F, 0.0F, -1.0F);
  return std::atan2(-front.x, -front.z);
}

glm::quat headingRotation(float headingRadians) {
  return glm::angleAxis(headingRadians, glm::vec3(0.0F, 1.0F, 0.0F));
}

glm::vec3 unblockedPusherVelocity(std::span<const Object> objects,
                                  std::span<const Contact> contacts,
                                  std::uint32_t pusherId) {
  const Object &blade = objects[pusherId];
  glm::vec3 velocity = blade.velocity;

  // Walls it touches directly. The broadphase never pairs the pusher with
  // static objects (no impulse could change either), so check them here.
  for (const Object &other : objects) {
    if (other.isStatic) {
      if (const std::optional<Contact> contact = makeContact(blade, other)) {
        stopGoing(velocity, contact->normal);
      }
    }
  }
  // Objects it pushes that are pinned, directly or through others, against a
  // wall in the direction of the push.
  for (const Contact &contact : contacts) {
    if (contact.first != pusherId && contact.second != pusherId) {
      continue;
    }
    const std::uint32_t other =
        contact.first == pusherId ? contact.second : contact.first;
    const glm::vec3 direction = directionFrom(contact, pusherId);
    if (glm::dot(velocity, direction) > 0.0F &&
        isBlocked(objects, contacts, other, pusherId, direction)) {
      stopGoing(velocity, direction);
    }
  }
  return velocity;
}

void keepPusherOutOfStatics(std::span<Object> objects, std::uint32_t pusherId) {
  Object &blade = objects[pusherId];
  for (const Object &other : objects) {
    if (!other.isStatic) {
      continue;
    }
    if (const std::optional<Contact> contact = makeContact(blade, other)) {
      // The normal points from the blade into the wall: back out against it.
      blade.transform.position -= contact->normal * contact->penetration;
      blade.bounds = aabbFromTransform(blade.transform);
    }
  }
}

} // namespace rubblesim
