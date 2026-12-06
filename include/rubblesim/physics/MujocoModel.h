#pragma once

// Turning RubbleSim's world into a MuJoCo model (P4.6). Only the MuJoCo
// backend and its tests include this header: it brings in MuJoCo's own
// headers, which the rest of the program never sees (decision D40).

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/WorldState.h"

#include <mujoco/mujoco.h>

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace rubblesim {

// MuJoCo is a C library: things it makes must be given back to its own
// delete functions. These let std::unique_ptr do that automatically.
struct MujocoSpecDeleter {
  void operator()(mjSpec *spec) const { mj_deleteSpec(spec); }
};
struct MujocoModelDeleter {
  void operator()(mjModel *model) const { mj_deleteModel(model); }
};
struct MujocoDataDeleter {
  void operator()(mjData *data) const { mj_deleteData(data); }
};
using MujocoSpecPtr = std::unique_ptr<mjSpec, MujocoSpecDeleter>;
using MujocoModelPtr = std::unique_ptr<mjModel, MujocoModelDeleter>;
using MujocoDataPtr = std::unique_ptr<mjData, MujocoDataDeleter>;

// Axes. RubbleSim has y up; MuJoCo has z up. Both are right-handed, so the
// change is a quarter turn about x: RubbleSim (x, y, z) is MuJoCo
// (x, -z, y). Every conversion goes through these four functions.
std::array<double, 3> toMujoco(const glm::vec3 &vector);
glm::vec3 vectorFromMujoco(const double *vector); // reads 3 numbers
// MuJoCo stores quaternions as (w, x, y, z), w first, like GLM's constructor.
std::array<double, 4> toMujoco(const glm::quat &rotation);
glm::quat rotationFromMujoco(const double *quaternion); // reads 4 numbers

// MuJoCo's three size numbers for a shape of this full size (RubbleSim's
// convention, Shape.h): half-sizes for a box, in MuJoCo's axes; the radius
// for a sphere; the radius and the half-length of the straight part for a
// cylinder or a capsule.
std::array<double, 3> mujocoGeomSize(Shape shape, const glm::vec3 &size);

// MuJoCo takes this many steps per RubbleSim tick: 480 a second, near
// MuJoCo's own default of 500. At 120 a second, objects squeezed between the
// blade and a wall were thrown over it in 18 of 90 random drives; at 480,
// none (P4.7 lesson).
constexpr int kMujocoSubsteps = 4;

// The pusher (any kinematic object) in MuJoCo: a 500 kg blade driven by
// motors, so walls and pinned crates stop it as they would a real robot.
constexpr double kPusherMassKg = 500.0;
// Its motors reach the commanded speed in about this long, and can push with
// up to this acceleration (2 g) before they stall.
constexpr double kPusherResponseSeconds = 0.02;
constexpr double kPusherMaxAcceleration = 20.0; // m/s^2
// Its turning motor: how fast it swings round to a new heading (rad/s, the
// natural frequency) and its strongest angular acceleration.
constexpr double kPusherTurnRate = 30.0;
constexpr double kPusherMaxTurnAcceleration = 200.0; // rad/s^2

// Which MuJoCo body an object became, and where its numbers live in MuJoCo's
// arrays.
struct MujocoBinding {
  std::uint32_t objectId = 0;
  int bodyId = -1; // index into the model's bodies
  // A free body has one free joint: 7 position numbers (x, y, z and a
  // quaternion) and 6 velocities (3 sliding in world axes, 3 turning in the
  // body's own axes). A driven body (the pusher) has 3 joints: slide along
  // MuJoCo x, slide along MuJoCo y, turn about z; 3 numbers each, and 3
  // motors.
  bool driven = false;
  int qposAddress = -1;     // first position number in mjData::qpos
  int dofAddress = -1;      // first velocity number in mjData::qvel
  int actuatorAddress = -1; // driven only: first motor in mjData::ctrl
};

// A compiled MuJoCo scene and how it maps back to RubbleSim's objects.
struct MujocoModel {
  MujocoSpecPtr spec;   // the editable description; kept to save as XML
  MujocoModelPtr model; // compiled and read-only: sizes, masses, inertias
  // Every object that moves (free bodies and the driven pusher), in id order.
  // Static objects are welded to the world and need no binding.
  std::vector<MujocoBinding> bodies;
  // For each MuJoCo geom, the object it belongs to; -1 for the ground.
  std::vector<int> geomObject;
};

// Builds a MuJoCo model of the world as it is now:
// - a ground plane at the floor height;
// - static objects as shapes fixed to the world;
// - free objects as bodies with a free joint (all six ways to move);
// - kinematic objects (the pusher) as driven bodies: two sliding joints and
//   a turning one, each with a motor (velocity for sliding, position for
//   turning) whose force is limited, so a wall stalls it.
// Uses the gravity and floor height from `settings`; MuJoCo's own step is
// `timestepSeconds` / kMujocoSubsteps. Throws std::runtime_error if MuJoCo
// can't compile it.
MujocoModel buildMujocoModel(const WorldState &state,
                             const PhysicsSettings &settings,
                             float timestepSeconds);

} // namespace rubblesim
