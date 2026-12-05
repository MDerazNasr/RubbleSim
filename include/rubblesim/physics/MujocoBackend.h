#pragma once

#include "rubblesim/physics/MujocoModel.h"
#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/WorldState.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace rubblesim {

// The MuJoCo engine (P4.7). Objects roll, tip and stack by their true
// shapes. MuJoCo keeps its own copy of everything that moves (mjData, in
// double precision); each step this backend
// 1. builds the MuJoCo model the first time, and again whenever objects were
//    added or changed shape or material;
// 2. loads the world into MuJoCo if anything changed it since the last step
//    (a snapshot restored, a velocity set by hand);
// 3. tells the pusher's motors the commanded velocity and heading;
// 4. runs MuJoCo for one world timestep (kMujocoSubsteps of its own steps);
// 5. copies every moving object's position, rotation, velocity and spin back,
//    and updates its bounds;
// 6. gathers MuJoCo's contacts between objects into one Contact per pair
//    (the ground's are left out, like the box engine's floor contacts), with
//    the push and friction summed over the tick; pairs that MuJoCo put to
//    sleep keep the contact they had when they fell asleep, as in the box
//    engine;
// 7. marks objects asleep by the box engine's rule (slower than the sleep
//    speed for long enough), so settling is measured the same way on both
//    engines. This only reports: MuJoCo's own sleeping decides the physics.
// Throws std::runtime_error if MuJoCo's numbers blow up, rather than let
// MuJoCo reset the world to its start.
class MujocoBackend final : public PhysicsBackend {
public:
  MujocoBackend(const PhysicsSettings &settings, float timestepSeconds);
  MujocoBackend(const MujocoBackend &other);
  MujocoBackend &operator=(const MujocoBackend &) = delete;
  ~MujocoBackend() override = default;

  PhysicsEngine engine() const override { return PhysicsEngine::Mujoco; }
  Aabb boundsOf(const Object &object) const override {
    return aabbOfShape(object.shape, object.transform);
  }
  void step(WorldState &state) override;
  std::unique_ptr<PhysicsBackend> clone() const override;

  // The compiled model, or null before the first step. For tests and tools.
  const MujocoModel *mujocoModel() const { return model.get(); }

private:
  void build(const WorldState &state);
  void load(const WorldState &state);
  void drivePusher(const Object &blade, const MujocoBinding &binding);
  void copyBack(WorldState &state) const;
  bool isStill(std::uint32_t id) const;
  void keepSleepingContacts(const std::vector<Contact> &previous,
                            std::vector<Contact> &contacts) const;

  PhysicsSettings settings;
  float timestep;
  // Read-only once compiled, so copies of this backend share it.
  std::shared_ptr<const MujocoModel> model;
  MujocoDataPtr data; // everything that changes; each copy has its own
  // The objects as they were when the model was built: a change to anything
  // but their motion means building again.
  std::vector<Object> built;
  // The objects as this backend last left them: if the world's differ at the
  // next step, someone else changed them and MuJoCo must be reloaded.
  std::vector<Object> synced;
};

} // namespace rubblesim
