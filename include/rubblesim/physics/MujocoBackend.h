#pragma once

#include "rubblesim/physics/MujocoModel.h"
#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/WorldState.h"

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
//    and updates its bounds.
// Contacts and sleep flags are not filled in yet (P4.8). Throws
// std::runtime_error if MuJoCo's numbers blow up, rather than let MuJoCo
// reset the world to its start.
class MujocoBackend final : public PhysicsBackend {
public:
  MujocoBackend(const PhysicsSettings &settings, float timestepSeconds);
  MujocoBackend(const MujocoBackend &other);
  MujocoBackend &operator=(const MujocoBackend &) = delete;
  ~MujocoBackend() override = default;

  PhysicsEngine engine() const override { return PhysicsEngine::Mujoco; }
  void step(WorldState &state) override;
  std::unique_ptr<PhysicsBackend> clone() const override;

  // The compiled model, or null before the first step. For tests and tools.
  const MujocoModel *mujocoModel() const { return model.get(); }

private:
  void build(const WorldState &state);
  void load(const WorldState &state);
  void drivePusher(const Object &blade, const MujocoBinding &binding);
  void copyBack(WorldState &state) const;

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
