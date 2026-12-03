#include "rubblesim/sim/World.h"

namespace rubblesim {

World::World(float timestepSeconds) : timestep(timestepSeconds) {}

std::uint32_t World::addObject(Object object) {
  // Ids are given in creation order and never reused, so an id is always the
  // object's index.
  object.id = static_cast<std::uint32_t>(current.objects.size());
  current.objects.push_back(object);
  return object.id;
}

void World::step(const InputCommand &command) {
  // Objects are visited in id order, every tick, so the result never depends on
  // anything but the state and the command.
  for (Object &object : current.objects) {
    if (object.isStatic || object.isSleeping) {
      continue;
    }
    // Distance = velocity x time. Phase 3 adds forces such as gravity first.
    object.transform.position += object.velocity * timestep;
  }

  current.lastCommand = command;
  ++current.tick;
}

} // namespace rubblesim
