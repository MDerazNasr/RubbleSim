#pragma once

#include "rubblesim/sim/Broadphase.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rubblesim {

// How two overlapping objects touch: the narrowphase's answer for one pair.
// Every shape collides as its bounding box, so a contact comes from the region
// where the two boxes overlap.
struct Contact {
  std::uint32_t first = 0; // the pair's ids, lower first
  std::uint32_t second = 0;
  // Unit vector along x, y or z, pointing from `first` towards `second`. Moving
  // `second` along it (or `first` against it) separates them.
  glm::vec3 normal{0.0F, 1.0F, 0.0F};
  // How far they overlap along the normal, in metres; 0 when just touching.
  float penetration = 0.0F;
  // The centre of the overlap region, in world space.
  glm::vec3 point{0.0F, 0.0F, 0.0F};
  // The total push the solver gave the pair along the normal this step, in
  // newton-seconds (kg m/s); 0 until solved. Also how hard they hit.
  float normalImpulse = 0.0F;
  // The total friction impulse on `second` this step, across the normal
  // (`first` got the opposite). Never longer than friction x normalImpulse.
  glm::vec3 frictionImpulse{0.0F, 0.0F, 0.0F};
};

// The contact between two objects from their bounds, or nothing if the bounds
// don't overlap. The normal is the axis of smallest overlap: the shortest way
// to push them apart.
std::optional<Contact> makeContact(const Object &first, const Object &second);

// One contact per pair that still overlaps, in the pairs' order.
std::vector<Contact> makeContacts(std::span<const Object> objects,
                                  std::span<const ObjectPair> pairs);

} // namespace rubblesim
