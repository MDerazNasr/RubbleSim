#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <span>

namespace rubblesim {

// When objects fall asleep. An object that has moved slower than speedLimit
// for secondsToSleep in a row sleeps: it isn't moved, pulled down by gravity or
// pushed by contacts until something wakes it. A settled pile then costs
// almost nothing and can't drift or jitter.
struct SleepSettings {
  bool enabled = true;
  float speedLimit = 0.05F;    // metres per second
  float secondsToSleep = 0.5F; // how long it must stay that slow
  float supportGap = 0.01F;    // how close to the floor still counts as on it
};

// Wakes sleeping objects that something will move this step:
// - a contact with an awake, non-static object moving faster than speedLimit
//   (a crate sliding into it, the pusher driving into it);
// - lost support: nothing under it any more (no floor, no contact below).
// `contacts` are this step's contacts, found before any velocity changes.
void wakeObjects(std::span<Object> objects, std::span<const Contact> contacts,
                 float floorHeight, const SleepSettings &settings);

// At the end of a step: counts how long each awake free object has been
// slower than speedLimit, and puts it to sleep (velocity zeroed) once that is
// secondsToSleep.
void updateSleep(std::span<Object> objects, float timestep,
                 const SleepSettings &settings);

} // namespace rubblesim
