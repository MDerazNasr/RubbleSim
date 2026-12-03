#pragma once

#include "rubblesim/sim/FrameSnapshot.h"
#include "rubblesim/sim/InputCommand.h"
#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/Pusher.h"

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
};

// The simulated world. It only changes in step(), by exactly one fixed
// timestep, so the same objects and the same commands always give the same
// result.
class World {
public:
  // 1/120 s by default: 120 steps per simulated second.
  explicit World(float timestepSeconds = 1.0F / 120.0F);

  // Adds an object and returns its id, which is also its index in objects().
  // The id field of the argument is ignored.
  std::uint32_t addObject(Object object);

  // Makes an existing object the pusher: kinematic, driven by each step's
  // command at up to maxSpeed metres per second.
  void setPusher(std::uint32_t objectId, float maxSpeed);

  // Advances the world by one timestep: sets the pusher's velocity and heading
  // from the command, moves every awake, non-static object by its velocity,
  // then counts the tick.
  void step(const InputCommand &command);

  const std::vector<Object> &objects() const { return current.objects; }
  const std::optional<Pusher> &pusher() const { return current.pusher; }
  std::uint64_t tick() const { return current.tick; }
  float timestepSeconds() const { return timestep; }

  // A read-only view for drawing this frame; valid until the world next
  // changes.
  FrameSnapshot frame() const;

  // Snapshot and restore.
  const WorldState &state() const { return current; }
  void restore(const WorldState &saved) { current = saved; }

private:
  float timestep; // fixed for the world's lifetime: it is part of the setup
  WorldState current;
};

} // namespace rubblesim
