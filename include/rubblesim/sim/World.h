#pragma once

#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/FrameSnapshot.h"
#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/Pusher.h"
#include "rubblesim/sim/WorldState.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace rubblesim {

// The simulated world. It only changes in step(), by exactly one fixed
// timestep, so the same objects and the same commands always give the same
// result. It holds the state and the pusher's rules; a physics engine (a
// PhysicsBackend, chosen by physics.engine) moves the objects.
class World {
public:
  // 1/120 s by default: 120 steps per simulated second. Makes the engine
  // physics.engine names; throws std::invalid_argument if it isn't available.
  explicit World(float timestepSeconds = 1.0F / 120.0F,
                 const PhysicsSettings &physics = {});
  // Uses the given engine instead (tests use a stand-in engine this way). It
  // must not be null.
  World(float timestepSeconds, const PhysicsSettings &physics,
        std::unique_ptr<PhysicsBackend> engine);

  // A World owns its engine through a unique_ptr, which can't be copied, so
  // copying is written out: the copy gets its own clone of the engine. Moving
  // just hands the engine over.
  World(const World &other);
  World &operator=(const World &other);
  World(World &&other) noexcept = default;
  World &operator=(World &&other) noexcept = default;
  ~World() = default;

  // Adds an object and returns its id, which is also its index in objects().
  // The id field of the argument is ignored.
  std::uint32_t addObject(Object object);

  // Makes an existing object the pusher: kinematic, driven by each step's
  // command at up to maxSpeed metres per second.
  void setPusher(std::uint32_t objectId, float maxSpeed);

  // Advances the world by one timestep:
  // 1. sets the pusher's velocity and heading from the command;
  // 2. lets the physics engine find and resolve contacts and move everything
  //    (BoxBackend.h lists the box engine's steps);
  // 3. records the command and counts the tick.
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
  PhysicsEngine engine() const { return backend->engine(); }
  // How long the parts of the last step took (P5.10); nothing on engines that
  // can't split their step (MuJoCo).
  std::optional<StepTimings> lastStepTimings() const {
    return backend->lastStepTimings();
  }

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
  // The engine that moves the objects. Never null (except in a World that was
  // moved from, which may only be assigned to or destroyed).
  std::unique_ptr<PhysicsBackend> backend;
};

} // namespace rubblesim
