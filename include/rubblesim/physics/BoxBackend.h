#pragma once

#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/SpatialHash.h"
#include "rubblesim/sim/WorldState.h"

namespace rubblesim {

// RubbleSim's own engine (Phase 3): axis-aligned boxes, a spatial hash grid,
// sequential impulses with friction and warm starting, position correction,
// the support heuristic and sleeping. No rotation: objects keep the rotation
// they start with, and their angular velocity is held at zero.
class BoxBackend final : public PhysicsBackend {
public:
  BoxBackend(const PhysicsSettings &settings, float timestepSeconds);

  PhysicsEngine engine() const override { return PhysicsEngine::Box; }
  Aabb boundsOf(const Object &object) const override {
    return aabbFromTransform(object.transform);
  }

  // One step, in this order:
  // 1. finds the contacts (pairs whose bounds overlap, from the spatial hash)
  //    and wakes sleeping objects that are hit by something moving or have
  //    lost their support;
  // 2. adds gravity and damping to every awake free object's velocity;
  // 3. stops the pusher driving into walls or into objects pinned against
  //    them, and solves the contacts, changing velocities so nothing is still
  //    moving into anything;
  // 4. moves every awake, non-static object by its new velocity and backs the
  //    pusher out of any wall it reached;
  // 5. pushes apart objects that still overlap by more than a small slop,
  //    and slides boxes whose centre hangs beyond their support off the edge;
  // 6. lifts free objects that went below the floor back onto it (bouncing if
  //    they hit it fast enough);
  // 7. puts objects that have stayed nearly still long enough to sleep.
  void step(WorldState &state) override;

  std::unique_ptr<PhysicsBackend> clone() const override;

  const SpatialHash *broadphaseGrid() const override { return &grid; }
  std::optional<StepTimings> lastStepTimings() const override {
    return timings;
  }

private:
  // Fixed for the engine's lifetime.
  PhysicsSettings settings;
  float timestep;
  // Scratch space for finding pairs, reused every step. Not part of the state:
  // copying or restoring a world never needs it, and results don't depend on
  // what it held before.
  SpatialHash grid;
  // How long the last step's parts took. Measured, never read by the physics,
  // so it can't change any result.
  StepTimings timings;
};

} // namespace rubblesim
