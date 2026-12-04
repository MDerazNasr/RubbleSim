#include "rubblesim/sim/World.h"

#include "rubblesim/sim/Support.h"

#include <utility>

namespace rubblesim {

namespace {

// A free object is one forces act on: not static, not kinematic, not asleep.
bool isFree(const Object &object) {
  return !object.isStatic && !object.isKinematic && !object.isSleeping;
}

// Changes the velocity for one step: gravity first, then damping.
void accelerate(Object &object, const PhysicsSettings &physics, float dt) {
  // Velocity changes by acceleration x time. Gravity is the same acceleration
  // for every mass, so mass doesn't appear here.
  object.velocity += physics.gravity * dt;
  // Damping: divide rather than subtract, so the result shrinks towards 0 but
  // never overshoots past it, whatever the rate or timestep.
  object.velocity *= 1.0F / (1.0F + physics.linearDamping * dt);
}

// Floor contact: if the object's box went below the floor, lift it back to
// rest on it. If it hit faster than the threshold it bounces at its
// restitution; otherwise it stops moving down. It may still move sideways.
void resolveFloor(Object &object, float floorHeight,
                  float restitutionThreshold) {
  const float depth = floorHeight - object.bounds.min.y;
  if (depth <= 0.0F) {
    return;
  }
  object.transform.position.y += depth;
  // Recompute rather than add `depth` to the bounds: rounding could make the
  // two differ in the last digit, and bounds must always equal exactly what
  // aabbFromTransform gives for the transform.
  object.bounds = aabbFromTransform(object.transform);
  if (object.velocity.y < -restitutionThreshold) {
    object.velocity.y *= -object.restitution;
  } else if (object.velocity.y < 0.0F) {
    object.velocity.y = 0.0F;
  }
}

} // namespace

World::World(float timestepSeconds, const PhysicsSettings &physics)
    : timestep(timestepSeconds), settings(physics), grid(physics.cellSize) {}

std::uint32_t World::addObject(Object object) {
  // Ids are given in creation order and never reused, so an id is always the
  // object's index.
  object.id = static_cast<std::uint32_t>(current.objects.size());
  object.bounds = aabbFromTransform(object.transform);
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
    blade.transform.rotationRadians.y =
        pusherHeading(command.pusherMove, blade.transform.rotationRadians.y);
  }

  // Contacts from where everything is now (bounds are up to date), for the
  // pairs the grid finds. They are found before gravity, so a sleeper's
  // neighbours are judged by how they moved last step, not by this step's pull
  // of gravity.
  ContactSet found;
  found.contacts =
      makeContacts(current.objects, grid.findPairs(current.objects));
  wakeObjects(current.objects, found.contacts, settings.floorHeight,
              settings.sleep);

  // Objects are visited in id order, every tick, so the result never depends on
  // anything but the state and the command.
  //
  // Semi-implicit Euler: update velocities first (forces, then contacts), then
  // move by the NEW velocity. (Moving by the old one is explicit Euler, which
  // gains energy: bouncing and orbiting things fly further apart every time.)
  for (Object &object : current.objects) {
    if (isFree(object)) {
      accelerate(object, settings, timestep);
    }
  }

  // Contacts are solved in sorted pair order, starting from last step's
  // impulses.
  // The pusher has infinite mass, so nothing it touches slows it, except what
  // can't move at all: walls, and crates pinned against them. Stop it going
  // that way (it can still slide along) before the solver uses its velocity.
  if (current.pusher) {
    current.objects[current.pusher->objectId].velocity =
        unblockedPusherVelocity(current.objects, found.contacts,
                                current.pusher->objectId);
  }
  solveContacts(current.objects, found, current.contacts, settings.floorHeight,
                settings.solver);
  current.contacts = std::move(found);

  for (Object &object : current.objects) {
    if (object.isStatic || object.isSleeping) {
      continue;
    }
    // Distance = velocity x time. The pusher moves too, at its set velocity.
    object.transform.position += object.velocity * timestep;
    object.bounds = aabbFromTransform(object.transform);
  }

  // A step can end with the pusher slightly inside a wall it just reached (it
  // only stops once touching); move it straight back out.
  if (current.pusher) {
    keepPusherOutOfStatics(current.objects, current.pusher->objectId);
  }

  // Velocities stop objects moving further into each other, but can't undo
  // overlap that already exists: push those apart directly, a little each
  // step. Then the floor, last, so no correction leaves anything in it.
  correctPositions(current.objects, current.contacts.contacts, settings.solver);
  // Objects can't rotate, so one balanced on an edge with its centre beyond the
  // support is slid off instead of tipping.
  nudgeUnsupported(current.objects, current.contacts.contacts,
                   settings.floorHeight, settings.solver.tipSpeed, timestep);
  for (Object &object : current.objects) {
    if (isFree(object)) {
      resolveFloor(object, settings.floorHeight,
                   settings.solver.restitutionThreshold);
    }
  }

  updateSleep(current.objects, timestep, settings.sleep);

  current.lastCommand = command;
  ++current.tick;
}

} // namespace rubblesim
