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

FrameSnapshot World::frame() const {
  FrameSnapshot snapshot;
  snapshot.tick = current.tick;
  snapshot.timeSeconds = static_cast<double>(current.tick) * timestep;
  snapshot.objects = current.objects;
  if (current.pusher) {
    snapshot.pusherId = current.pusher->objectId;
  }
  return snapshot;
}

void World::setPusher(std::uint32_t objectId, float maxSpeed) {
  Object &blade = current.objects.at(objectId); // throws if there is no such id
  blade.isKinematic = true;
  blade.isStatic = false;
  current.pusher = Pusher{objectId, maxSpeed};
}

void World::step(const InputCommand &command) {
  // The command drives the pusher. Its velocity is set, not accelerated: a
  // kinematic body goes exactly where it is told.
  if (current.pusher) {
    Object &blade = current.objects[current.pusher->objectId];
    blade.velocity =
        pusherVelocity(command.pusherMove, current.pusher->maxSpeed);
    blade.transform.rotationRadians.y =
        pusherHeading(command.pusherMove, blade.transform.rotationRadians.y);
  }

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
