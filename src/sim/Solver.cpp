#include "rubblesim/sim/Solver.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace rubblesim {

namespace {

// Bounds this close to the floor count as resting on it: rounding can leave a
// resting object a hair above.
constexpr float kFloorTouch = 1e-4F;

// Free objects respond to contacts. Static, kinematic and sleeping ones keep
// their velocity (sleeping ones are woken first in P3.9).
float responseInverseMass(const Object &object) {
  return object.isSleeping ? 0.0F : inverseMass(object);
}

// The speed the pair should separate at after the solve: a bounce if they
// were closing fast enough, else 0.
float bounceSpeed(float closingVelocity, float restitution,
                  const SolverSettings &settings) {
  return closingVelocity < -settings.restitutionThreshold
             ? -restitution * closingVelocity
             : 0.0F;
}

// Last step's impulse for each contact that persists: same pair, same normal.
// Both lists are sorted by pair, so one walk through them finds every match.
void copyPreviousImpulses(std::span<Contact> contacts,
                          std::span<const Contact> previous) {
  std::size_t p = 0;
  for (Contact &contact : contacts) {
    const ObjectPair pair{contact.first, contact.second};
    while (p < previous.size() &&
           ObjectPair{previous[p].first, previous[p].second} < pair) {
      ++p;
    }
    contact.normalImpulse = 0.0F;
    contact.frictionImpulse = glm::vec3(0.0F);
    if (p < previous.size() && previous[p].first == contact.first &&
        previous[p].second == contact.second &&
        previous[p].normal == contact.normal) {
      contact.normalImpulse = previous[p].normalImpulse;
      contact.frictionImpulse = previous[p].frictionImpulse;
    }
  }
}

void copyPreviousImpulses(std::span<FloorContact> floor,
                          std::span<const FloorContact> previous) {
  std::size_t p = 0;
  for (FloorContact &support : floor) {
    while (p < previous.size() && previous[p].id < support.id) {
      ++p;
    }
    if (p < previous.size() && previous[p].id == support.id) {
      support.impulse = previous[p].impulse;
      support.frictionImpulse = previous[p].frictionImpulse;
    } else {
      support.impulse = 0.0F;
      support.frictionImpulse = glm::vec3(0.0F);
    }
  }
}

// Applies the change from `oldTotal` to a clamped new total and returns the
// new total. Clamping the running total, not each pass's part, at 0 lets a
// later pass take back an earlier overshoot while the contact overall only
// pushes.
float accumulate(float oldTotal, float wanted) {
  return std::max(oldTotal + wanted, 0.0F);
}

// The new total friction impulse: the one that would stop all sliding, cut
// down to at most `limit` (friction x normal impulse) long. Like the normal
// impulse, the running total is clamped, not each pass's part.
glm::vec3 accumulateFriction(const glm::vec3 &oldTotal,
                             const glm::vec3 &sliding, float inverseSum,
                             float limit) {
  glm::vec3 total = oldTotal - sliding / inverseSum;
  const float length = glm::length(total);
  if (length > limit) {
    total *= limit / length;
  }
  return total;
}

// The part of a relative velocity that slides across a surface with this
// normal (the rest moves along the normal).
glm::vec3 slidingPart(const glm::vec3 &relative, const glm::vec3 &normal) {
  return relative - normal * glm::dot(relative, normal);
}

// Friction coefficient of two surfaces together (Box2D's rule): either one
// being frictionless makes the pair frictionless.
float mixFriction(float a, float b) { return std::sqrt(a * b); }

} // namespace

void solveContacts(std::span<Object> objects, ContactSet &found,
                   const ContactSet &previous, float floorHeight,
                   const SolverSettings &settings) {
  std::vector<Contact> &contacts = found.contacts;

  // Before any pushes: each contact's target separating speed.
  std::vector<float> targetSpeed(contacts.size(), 0.0F);
  for (std::size_t i = 0; i < contacts.size(); ++i) {
    const Object &a = objects[contacts[i].first];
    const Object &b = objects[contacts[i].second];
    const float closing = glm::dot(b.velocity - a.velocity, contacts[i].normal);
    targetSpeed[i] =
        bounceSpeed(closing, std::max(a.restitution, b.restitution), settings);
  }

  // Free objects resting on the floor, in id order.
  found.floor.clear();
  for (const Object &object : objects) {
    if (responseInverseMass(object) > 0.0F &&
        object.bounds.min.y <= floorHeight + kFloorTouch) {
      found.floor.push_back({object.id, 0.0F, glm::vec3(0.0F)});
    }
  }

  // Warm start: apply last step's impulses up front. A resting stack then
  // starts each step already holding itself up, instead of rebuilding the
  // support from nothing in 8 passes.
  if (settings.warmStart) {
    copyPreviousImpulses(contacts, previous.contacts);
    copyPreviousImpulses(found.floor, previous.floor);
  } else {
    for (Contact &contact : contacts) {
      contact.normalImpulse = 0.0F;
      contact.frictionImpulse = glm::vec3(0.0F);
    }
  }
  for (const FloorContact &support : found.floor) {
    Object &object = objects[support.id];
    object.velocity +=
        (glm::vec3(0.0F, support.impulse, 0.0F) + support.frictionImpulse) *
        responseInverseMass(object);
  }
  for (const Contact &contact : contacts) {
    Object &a = objects[contact.first];
    Object &b = objects[contact.second];
    const glm::vec3 impulse =
        contact.normal * contact.normalImpulse + contact.frictionImpulse;
    a.velocity -= impulse * responseInverseMass(a);
    b.velocity += impulse * responseInverseMass(b);
  }

  for (int pass = 0; pass < settings.iterations; ++pass) {
    // The floor: stop downward motion of the objects lying on it. The floor
    // is immovable, so the object takes the whole impulse.
    // Friction first in each pass, using the normal impulse so far: the
    // normal step then has the last word, so nothing ends up sinking.
    for (FloorContact &support : found.floor) {
      Object &object = objects[support.id];
      const float inverse = responseInverseMass(object);

      const glm::vec3 up{0.0F, 1.0F, 0.0F};
      const float limit = mixFriction(object.friction, settings.floorFriction) *
                          support.impulse;
      const glm::vec3 friction =
          accumulateFriction(support.frictionImpulse,
                             slidingPart(object.velocity, up), inverse, limit);
      object.velocity += (friction - support.frictionImpulse) * inverse;
      support.frictionImpulse = friction;

      const float total =
          accumulate(support.impulse, -object.velocity.y / inverse);
      object.velocity.y += (total - support.impulse) * inverse;
      support.impulse = total;
    }

    for (std::size_t i = 0; i < contacts.size(); ++i) {
      Contact &contact = contacts[i];
      Object &a = objects[contact.first];
      Object &b = objects[contact.second];
      const float inverseA = responseInverseMass(a);
      const float inverseB = responseInverseMass(b);
      const float inverseSum = inverseA + inverseB;
      if (inverseSum == 0.0F) {
        // Neither can move (both asleep, or a sleeper and a wall). The
        // impulse carried over from last step stays on the contact: they
        // still press on each other as hard as when they fell asleep, and
        // contact records report that.
        continue;
      }

      // Friction: resist b sliding across a, up to friction x the normal
      // impulse so far.
      const float limit =
          mixFriction(a.friction, b.friction) * contact.normalImpulse;
      const glm::vec3 friction = accumulateFriction(
          contact.frictionImpulse,
          slidingPart(b.velocity - a.velocity, contact.normal), inverseSum,
          limit);
      const glm::vec3 frictionApplied = friction - contact.frictionImpulse;
      contact.frictionImpulse = friction;
      a.velocity -= frictionApplied * inverseA;
      b.velocity += frictionApplied * inverseB;

      // How fast b moves away from a along the normal (negative: closing).
      const float separating =
          glm::dot(b.velocity - a.velocity, contact.normal);
      // The impulse that would make it exactly the target speed. Dividing by
      // the sum of inverse masses shares it: each body's velocity changes by
      // impulse x its own inverse mass.
      const float wanted = (targetSpeed[i] - separating) / inverseSum;
      const float total = accumulate(contact.normalImpulse, wanted);
      const float applied = total - contact.normalImpulse;
      contact.normalImpulse = total;

      a.velocity -= contact.normal * (applied * inverseA);
      b.velocity += contact.normal * (applied * inverseB);
    }
  }
}

void correctPositions(std::span<Object> objects,
                      std::span<const Contact> contacts,
                      const SolverSettings &settings) {
  for (const Contact &solved : contacts) {
    Object &a = objects[solved.first];
    Object &b = objects[solved.second];
    const float inverseA = responseInverseMass(a);
    const float inverseB = responseInverseMass(b);
    const float inverseSum = inverseA + inverseB;
    if (inverseSum == 0.0F) {
      continue;
    }
    // Measure again: the objects have moved since the contact was found, and
    // earlier corrections in this pass may have moved them too.
    const std::optional<Contact> now = makeContact(a, b);
    if (!now || now->penetration <= settings.slop) {
      continue;
    }
    // Remove part of the excess, not all of it: a full correction in one step
    // overshoots in piles, where pushing one pair apart squeezes another.
    const float correction =
        (now->penetration - settings.slop) * settings.correctionRate;
    // Shared like an impulse: the lighter object moves further; static and
    // kinematic ones don't move at all.
    if (inverseA > 0.0F) {
      a.transform.position -=
          now->normal * (correction * inverseA / inverseSum);
      a.bounds = aabbFromTransform(a.transform);
    }
    if (inverseB > 0.0F) {
      b.transform.position +=
          now->normal * (correction * inverseB / inverseSum);
      b.bounds = aabbFromTransform(b.transform);
    }
  }
}

} // namespace rubblesim
