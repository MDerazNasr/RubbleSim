#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/FrameSnapshot.h"
#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/Sleep.h"
#include "rubblesim/sim/Solver.h"
#include "rubblesim/sim/SpatialHash.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace rubblesim {

// Everything in the world that changes over time, in one copyable value.
// Copying it is a complete snapshot; assigning it back restores the world.
struct WorldState {
  std::uint64_t tick = 0; // steps taken since the start
  std::vector<Object> objects;
  InputCommand lastCommand;     // the command of the most recent step
  std::optional<Pusher> pusher; // empty until setPusher is called
  // The contacts found and solved in the most recent step, in pair order.
  ContactSet contacts;
};

// The physical constants of a world. The defaults are plain Earth gravity, no
// damping and a floor at y = 0; a scenario file can change them.
struct PhysicsSettings {
  // Acceleration on every free object, in metres per second squared.
  glm::vec3 gravity{0.0F, -9.81F, 0.0F};
  // How quickly free objects lose speed on their own, as a rate per second:
  // each step multiplies velocity by 1 / (1 + linearDamping x timestep).
  // 0 keeps speed forever; 0.05 loses about 5% a second.
  float linearDamping = 0.0F;
  // The height of the ground plane. No free object's bounding box goes below
  // it.
  float floorHeight = 0.0F;
  // The broadphase grid's cell size in metres (see SpatialHash.h).
  float cellSize = 1.0F;
  SolverSettings solver;
  SleepSettings sleep;
};

// The simulated world. It only changes in step(), by exactly one fixed
// timestep, so the same objects and the same commands always give the same
// result.
class World {
public:
  // 1/120 s by default: 120 steps per simulated second.
  explicit World(float timestepSeconds = 1.0F / 120.0F,
                 const PhysicsSettings &physics = {});

  // Adds an object and returns its id, which is also its index in objects().
  // The id field of the argument is ignored.
  std::uint32_t addObject(Object object);

  // Makes an existing object the pusher: kinematic, driven by each step's
  // command at up to maxSpeed metres per second.
  void setPusher(std::uint32_t objectId, float maxSpeed);

  // Advances the world by one timestep:
  // 1. sets the pusher's velocity and heading from the command;
  // 2. finds the contacts (pairs whose bounds overlap, from the spatial hash)
  //    and wakes sleeping objects that are hit by something moving or have
  //    lost their support;
  // 3. adds gravity and damping to every awake free object's velocity;
  // 4. stops the pusher driving into walls or into objects pinned against
  //    them, and solves the contacts, changing velocities so nothing is still
  //    moving into anything;
  // 5. moves every awake, non-static object by its new velocity and backs the
  //    pusher out of any wall it reached;
  // 6. pushes apart objects that still overlap by more than a small slop,
  //    and slides boxes whose centre hangs beyond their support off the edge;
  // 7. lifts free objects that went below the floor back onto it (bouncing if
  //    they hit it fast enough);
  // 8. puts objects that have stayed nearly still long enough to sleep;
  // 9. counts the tick.
  void step(const InputCommand &command);

  const std::vector<Object> &objects() const { return current.objects; }
  const std::optional<Pusher> &pusher() const { return current.pusher; }
  std::uint64_t tick() const { return current.tick; }
  const std::vector<Contact> &contacts() const {
    return current.contacts.contacts;
  }
  // The last step's contacts as records (tick, pair, point, normal, relative
  // velocity, strength); empty before the first step.
  std::vector<ContactRecord> contactRecords() const;
  float timestepSeconds() const { return timestep; }
  const PhysicsSettings &physics() const { return settings; }

  // A read-only view for drawing this frame; valid until the world next
  // changes.
  FrameSnapshot frame() const;

  // Snapshot and restore.
  const WorldState &state() const { return current; }
  void restore(const WorldState &saved) { current = saved; }

private:
  // Fixed for the world's lifetime: they are part of the setup, not the state.
  float timestep;
  PhysicsSettings settings;
  WorldState current;
  // Scratch space for finding pairs, reused every step. Not part of the state:
  // copying or restoring a world never needs it, and results don't depend on
  // what it held before.
  SpatialHash grid;
};

} // namespace rubblesim
