#include "rubblesim/physics/BoxBackend.h"

#include "rubblesim/profiling/ScopedTimer.h"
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

BoxBackend::BoxBackend(const PhysicsSettings &physics, float timestepSeconds)
    : settings(physics), timestep(timestepSeconds), grid(physics.cellSize) {}

std::unique_ptr<PhysicsBackend> BoxBackend::clone() const {
  // The copy constructor copies the settings, the timestep and the grid's
  // scratch space; nothing is shared with this engine.
  return std::make_unique<BoxBackend>(*this);
}

void BoxBackend::step(WorldState &state) {
  std::vector<Object> &objects = state.objects;

  // This engine can't turn things: rotations never change, and any spin an
  // object was given is dropped.
  for (Object &object : objects) {
    object.angularVelocity = glm::vec3(0.0F);
  }

  // Contacts from where everything is now (bounds are up to date), for the
  // pairs the grid finds. They are found before gravity, so a sleeper's
  // neighbours are judged by how they moved last step, not by this step's pull
  // of gravity.
  //
  // Each ScopedTimer adds the time to the end of its block (its closing brace)
  // to this step's timings, for the timing panel (P5.10).
  timings = StepTimings{};
  std::vector<ObjectPair> pairs;
  {
    const ScopedTimer timer(timings.broadphaseSeconds);
    pairs = grid.findPairs(objects);
  }
  ContactSet found;
  {
    const ScopedTimer timer(timings.contactSeconds);
    found.contacts = makeContacts(objects, pairs);
    wakeObjects(objects, found.contacts, settings.floorHeight, settings.sleep);
  }

  // Objects are visited in id order, every tick, so the result never depends on
  // anything but the state and the command.
  //
  // Semi-implicit Euler: update velocities first (forces, then contacts), then
  // move by the NEW velocity. (Moving by the old one is explicit Euler, which
  // gains energy: bouncing and orbiting things fly further apart every time.)
  for (Object &object : objects) {
    if (isFree(object)) {
      accelerate(object, settings, timestep);
    }
  }

  // Contacts are solved in sorted pair order, starting from last step's
  // impulses.
  // The pusher has infinite mass, so nothing it touches slows it, except what
  // can't move at all: walls, and crates pinned against them. Stop it going
  // that way (it can still slide along) before the solver uses its velocity.
  {
    const ScopedTimer timer(timings.contactSeconds);
    if (state.pusher) {
      objects[state.pusher->objectId].velocity = unblockedPusherVelocity(
          objects, found.contacts, state.pusher->objectId);
    }
    solveContacts(objects, found, state.contacts, settings.floorHeight,
                  settings.solver);
    state.contacts = std::move(found);
  }

  for (Object &object : objects) {
    if (object.isStatic || object.isSleeping) {
      continue;
    }
    // Distance = velocity x time. The pusher moves too, at its set velocity.
    object.transform.position += object.velocity * timestep;
    object.bounds = aabbFromTransform(object.transform);
  }

  // A step can end with the pusher slightly inside a wall it just reached (it
  // only stops once touching); move it straight back out.
  if (state.pusher) {
    keepPusherOutOfStatics(objects, state.pusher->objectId);
  }

  // Velocities stop objects moving further into each other, but can't undo
  // overlap that already exists: push those apart directly, a little each
  // step. Then the floor, last, so no correction leaves anything in it.
  {
    const ScopedTimer timer(timings.contactSeconds);
    correctPositions(objects, state.contacts.contacts, settings.solver);
    // Objects can't rotate, so one balanced on an edge with its centre beyond
    // the support is slid off instead of tipping.
    nudgeUnsupported(objects, state.contacts.contacts, settings.floorHeight,
                     settings.solver.tipSpeed, timestep);
  }
  for (Object &object : objects) {
    if (isFree(object)) {
      resolveFloor(object, settings.floorHeight,
                   settings.solver.restitutionThreshold);
    }
  }

  updateSleep(objects, timestep, settings.sleep);
}

} // namespace rubblesim
