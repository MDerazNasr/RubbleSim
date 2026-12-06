#include "rubblesim/sim/Sleep.h"

#include <glm/geometric.hpp>

#include <cstdint>
#include <vector>

namespace rubblesim {

namespace {

void wake(Object &object) {
  object.isSleeping = false;
  object.restSeconds = 0.0F;
}

// Moving fast enough to disturb a sleeping object it touches.
bool disturbs(const Object &other, float speedLimit) {
  return !other.isStatic && !other.isSleeping &&
         glm::length(other.velocity) > speedLimit;
}

} // namespace

void wakeObjects(std::span<Object> objects, std::span<const Contact> contacts,
                 float floorHeight, const SleepSettings &settings) {
  if (!settings.enabled) {
    return;
  }
  // Decide for every sleeper from the state at the start of the step, then
  // wake them all, so the order of the contacts doesn't matter.
  std::vector<bool> supported(objects.size(), false);
  std::vector<bool> disturbed(objects.size(), false);
  for (const Object &object : objects) {
    supported[object.id] =
        object.bounds.min.y <= floorHeight + settings.supportGap;
  }
  for (const Contact &contact : contacts) {
    const Object &a = objects[contact.first];
    const Object &b = objects[contact.second];
    // The normal points from a to b: if it points up, a is under b.
    if (contact.normal.y > 0.5F) {
      supported[b.id] = true;
    } else if (contact.normal.y < -0.5F) {
      supported[a.id] = true;
    }
    disturbed[a.id] = disturbed[a.id] || disturbs(b, settings.speedLimit);
    disturbed[b.id] = disturbed[b.id] || disturbs(a, settings.speedLimit);
  }
  for (Object &object : objects) {
    if (object.isSleeping && (disturbed[object.id] || !supported[object.id])) {
      wake(object);
    }
  }
}

void updateSleep(std::span<Object> objects, float timestep,
                 const SleepSettings &settings) {
  if (!settings.enabled) {
    return;
  }
  for (Object &object : objects) {
    if (object.isStatic || object.isKinematic || object.isSleeping) {
      continue;
    }
    if (glm::length(object.velocity) >= settings.speedLimit) {
      object.restSeconds = 0.0F;
      continue;
    }
    object.restSeconds += timestep;
    if (object.restSeconds >= settings.secondsToSleep) {
      object.isSleeping = true;
      object.restSeconds = 0.0F;
      // Exactly still: whatever speed was left can't build up while asleep.
      object.velocity = glm::vec3(0.0F);
    }
  }
}

} // namespace rubblesim
