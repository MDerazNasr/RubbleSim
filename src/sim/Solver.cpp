#include "rubblesim/sim/Solver.h"

#include <glm/geometric.hpp>

#include <algorithm>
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
    if (p < previous.size() && previous[p].first == contact.first &&
        previous[p].second == contact.second &&
        previous[p].normal == contact.normal) {
      contact.normalImpulse = previous[p].normalImpulse;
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
    support.impulse = p < previous.size() && previous[p].id == support.id
                          ? previous[p].impulse
                          : 0.0F;
  }
}

// Applies the change from `oldTotal` to a clamped new total and returns the
// new total. Clamping the running total, not each pass's part, at 0 lets a
// later pass take back an earlier overshoot while the contact overall only
// pushes.
float accumulate(float oldTotal, float wanted) {
  return std::max(oldTotal + wanted, 0.0F);
}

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
      found.floor.push_back({object.id, 0.0F});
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
    }
  }
  for (const FloorContact &support : found.floor) {
    Object &object = objects[support.id];
    object.velocity.y += support.impulse * responseInverseMass(object);
  }
  for (const Contact &contact : contacts) {
    Object &a = objects[contact.first];
    Object &b = objects[contact.second];
    a.velocity -=
        contact.normal * (contact.normalImpulse * responseInverseMass(a));
    b.velocity +=
        contact.normal * (contact.normalImpulse * responseInverseMass(b));
  }

  for (int pass = 0; pass < settings.iterations; ++pass) {
    // The floor: stop downward motion of the objects lying on it. The floor
    // is immovable, so the object takes the whole impulse.
    for (FloorContact &support : found.floor) {
      Object &object = objects[support.id];
      const float inverse = responseInverseMass(object);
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
        continue; // neither can move
      }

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
