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

// Which MuJoCo body an object became.
struct MujocoBinding {
  std::uint32_t objectId = 0;
  int bodyId = -1;  // index into the model's bodies
  int mocapId = -1; // index into mjData::mocap_pos, or -1 for a free body
};

// A compiled MuJoCo scene and how it maps back to RubbleSim's objects.
struct MujocoModel {
  MujocoSpecPtr spec;   // the editable description; kept to save as XML
  MujocoModelPtr model; // compiled and read-only: sizes, masses, inertias
  // Every object that moves (free bodies and the mocap pusher), in id order.
  // Static objects are welded to the world and need no binding.
  std::vector<MujocoBinding> bodies;
};

// Builds a MuJoCo model of the world as it is now:
// - a ground plane at the floor height;
// - static objects as shapes fixed to the world;
// - free objects as bodies with a free joint (all six ways to move);
// - kinematic objects (the pusher) as mocap bodies, moved by setting their
//   position; contacts never push them.
// Uses the gravity and floor height from `settings` and steps at
// `timestepSeconds`. Throws std::runtime_error if MuJoCo can't compile it.
MujocoModel buildMujocoModel(const WorldState &state,
                             const PhysicsSettings &settings,
                             float timestepSeconds);

} // namespace rubblesim
