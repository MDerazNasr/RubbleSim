#pragma once

#include "rubblesim/sim/Broadphase.h"
#include "rubblesim/sim/Object.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rubblesim {

// How two overlapping objects touch: one pair's contact in one step. In the
// box engine every shape collides as its bounding box, so a contact comes from
// the region where the two boxes overlap; MuJoCo's (P4.8) combine all the
// points where the two true shapes touch.
struct Contact {
  std::uint32_t first = 0; // the pair's ids, lower first
  std::uint32_t second = 0;
  // Unit vector pointing from `first` towards `second`. Moving `second` along
  // it (or `first` against it) separates them. Along x, y or z in the box
  // engine; any direction in MuJoCo.
  glm::vec3 normal{0.0F, 1.0F, 0.0F};
  // How far they overlap along the normal, in metres; 0 when just touching.
  float penetration = 0.0F;
  // The centre of the overlap region, in world space.
  glm::vec3 point{0.0F, 0.0F, 0.0F};
  // second's velocity minus first's when the contact was found, before the
  // solver changed anything: how they were moving relative to each other.
  // Its part along the normal is negative when they are closing.
  glm::vec3 relativeVelocity{0.0F, 0.0F, 0.0F};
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

// One contact as the outside world sees it: for the debug view, exports and
// metrics. A record is a copy, so it stays valid after the world moves on.
struct ContactRecord {
  std::uint64_t tick = 0;  // the step it happened in (0 = the first step)
  std::uint32_t first = 0; // the pair's ids, lower first
  std::uint32_t second = 0;
  glm::vec3 point{0.0F, 0.0F, 0.0F};  // where, in world space
  glm::vec3 normal{0.0F, 1.0F, 0.0F}; // from first towards second
  // second's velocity minus first's before the step's solve, in m/s.
  glm::vec3 relativeVelocity{0.0F, 0.0F, 0.0F};
  // How hard they pressed or hit: the pair's total normal impulse that step,
  // in newton-seconds (docs/PLAN.md, "Contact strength proxy"). Resting
  // contacts carry about weight x timestep; hits carry much more.
  float strength = 0.0F;
};

// How fast the pair was closing along the normal (m/s): 0 if moving apart.
float closingSpeed(const ContactRecord &record);

// Records for solved contacts found in step `tick`, in the same order.
std::vector<ContactRecord> makeRecords(std::uint64_t tick,
                                       std::span<const Contact> contacts);

} // namespace rubblesim
