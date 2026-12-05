#pragma once

#include "rubblesim/physics/PhysicsEngine.h"
#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Object.h"

#include <memory>
#include <optional>

namespace rubblesim {

class SpatialHash;
struct PhysicsSettings;
struct WorldState;

// The part of a world that moves its objects: one implementation per physics
// engine (decision D38). The World owns one and calls it once per step; the
// world state stays in the World, so snapshots, replays, debug views and
// exports work the same whichever engine runs.
//
// An abstract class: "= 0" marks functions every engine must provide, and the
// World only ever calls them through a pointer to this base class.
// How long the parts of an engine's last step took, in seconds (P5.10).
struct StepTimings {
  double broadphaseSeconds = 0.0; // finding the pairs that might touch
  double contactSeconds = 0.0;    // making, solving and correcting the contacts
};

class PhysicsBackend {
public:
  // Virtual, so deleting an engine through a PhysicsBackend pointer runs the
  // engine's own destructor too (MuJoCo's frees its model and data).
  virtual ~PhysicsBackend() = default;

  // Which engine this is.
  virtual PhysicsEngine engine() const = 0;

  // Advances the state by one timestep: finds and resolves contacts and moves
  // every object. Before calling it the World has set the pusher's velocity
  // and heading from the command; afterwards it records the command and counts
  // the tick. Those are the same for every engine, so engines don't do them.
  virtual void step(WorldState &state) = 0;

  // The bounds this engine gives an object placed as it is now: the box
  // engine collides everything as the AABB of its turned box; MuJoCo uses the
  // true shapes, so its bounds are the shape's own (aabbOfShape).
  virtual Aabb boundsOf(const Object &object) const = 0;

  // The grid this engine used to find pairs in its last step, for the debug
  // view (P5.5), or nullptr if it has none of ours: MuJoCo finds its pairs
  // with its own broadphase. Not pure: only the box engine overrides it.
  virtual const SpatialHash *broadphaseGrid() const { return nullptr; }

  // How long the parts of the last step took, for the timing panel (P5.10),
  // or nothing if this engine can't split its step: MuJoCo does all of it
  // inside one call. Not pure: only the box engine overrides it.
  virtual std::optional<StepTimings> lastStepTimings() const {
    return std::nullopt;
  }

  // A new engine with the same settings and the same engine-side state, so a
  // copied World behaves exactly like the original from then on.
  virtual std::unique_ptr<PhysicsBackend> clone() const = 0;

protected:
  // Only engines construct and copy this part of themselves (clone() uses the
  // copy). Outside code can't copy a PhysicsBackend by value, which would keep
  // only the base part of an engine ("slicing").
  PhysicsBackend() = default;
  PhysicsBackend(const PhysicsBackend &) = default;
  PhysicsBackend &operator=(const PhysicsBackend &) = default;
};

// Makes the engine the settings ask for, stepping by timestepSeconds. Throws
// std::invalid_argument for an engine that isn't built yet.
std::unique_ptr<PhysicsBackend>
makePhysicsBackend(const PhysicsSettings &settings, float timestepSeconds);

} // namespace rubblesim
