#include "rubblesim/sim/World.h"

#include <stdexcept>
#include <utility>

namespace rubblesim {

World::World(float timestepSeconds, const PhysicsSettings &physics)
    : World(timestepSeconds, physics,
            makePhysicsBackend(physics, timestepSeconds)) {}

World::World(float timestepSeconds, const PhysicsSettings &physics,
             std::unique_ptr<PhysicsBackend> engine)
    : timestep(timestepSeconds), settings(physics), backend(std::move(engine)) {
  if (!backend) {
    throw std::invalid_argument("a World needs a physics engine");
  }
}

World::World(const World &other)
    : timestep(other.timestep), settings(other.settings),
      current(other.current), backend(other.backend->clone()) {}

World &World::operator=(const World &other) {
  if (this != &other) {
    // Clone first: if it throws, this World is left unchanged.
    std::unique_ptr<PhysicsBackend> engine = other.backend->clone();
    timestep = other.timestep;
    settings = other.settings;
    current = other.current;
    backend = std::move(engine);
  }
  return *this;
}

std::uint32_t World::addObject(Object object) {
  // Ids are given in creation order and never reused, so an id is always the
  // object's index.
  object.id = static_cast<std::uint32_t>(current.objects.size());
  object.bounds = backend->boundsOf(object);
  current.objects.push_back(object);
  return object.id;
}

FrameSnapshot World::frame() const {
  FrameSnapshot snapshot;
  snapshot.tick = current.tick;
  snapshot.timeSeconds = static_cast<double>(current.tick) * timestep;
  snapshot.objects = current.objects;
  snapshot.contacts = current.contacts.contacts;
  if (const SpatialHash *grid = backend->broadphaseGrid()) {
    snapshot.gridCells = grid->occupiedCells();
    snapshot.gridCellSize = grid->cellSize();
    snapshot.candidatePairs = grid->stats().candidates;
  }
  if (current.pusher) {
    snapshot.pusherId = current.pusher->objectId;
  }
  return snapshot;
}

void World::setPusher(std::uint32_t objectId, float maxSpeed) {
  Object &blade = current.objects.at(objectId); // throws if there is no such id
  blade.isKinematic = true;
  blade.isStatic = false;
  current.pusher =
      Pusher{objectId, maxSpeed, headingOf(blade.transform.rotation)};
}

std::vector<ContactRecord> World::contactRecords() const {
  if (current.tick == 0) {
    return {};
  }
  // The contacts were found and solved in the step that ended at this tick.
  return makeRecords(current.tick - 1, current.contacts.contacts);
}

void World::step(const InputCommand &command) {
  // The command drives the pusher. Its velocity is set, not accelerated: a
  // kinematic body goes exactly where it is told.
  if (current.pusher) {
    Object &blade = current.objects[current.pusher->objectId];
    blade.velocity =
        pusherVelocity(command.pusherMove, current.pusher->maxSpeed);
    current.pusher->headingRadians =
        pusherHeading(command.pusherMove, current.pusher->headingRadians);
    blade.transform.rotation = headingRotation(current.pusher->headingRadians);
  }

  // Everything else is the engine's job: contacts, forces and movement.
  backend->step(current);

  current.lastCommand = command;
  ++current.tick;
}

} // namespace rubblesim
