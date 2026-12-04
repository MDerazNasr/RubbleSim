#include "rubblesim/physics/MujocoBackend.h"

#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Pusher.h"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <stdexcept>
#include <string>

namespace rubblesim {

namespace {

// Things that are baked into the model when it is built. If any differs, the
// model is out of date. Static objects are baked in where they stand.
bool sameBuild(const Object &a, const Object &b) {
  return a.shape == b.shape && a.transform.scale == b.transform.scale &&
         a.mass == b.mass && a.friction == b.friction &&
         a.rollingFriction == b.rollingFriction && a.isStatic == b.isStatic &&
         a.isKinematic == b.isKinematic &&
         (!a.isStatic || (a.transform.position == b.transform.position &&
                          a.transform.rotation == b.transform.rotation));
}

// Whether the world still holds what this backend last wrote. The pusher's
// velocity and rotation are commands the World sets every step, so only its
// position counts.
bool sameMotion(const Object &a, const Object &b) {
  if (a.isKinematic) {
    return a.transform.position == b.transform.position;
  }
  return a.transform.position == b.transform.position &&
         a.transform.rotation == b.transform.rotation &&
         a.velocity == b.velocity && a.angularVelocity == b.angularVelocity;
}

// MuJoCo gives a free body's spin in the body's own axes; RubbleSim keeps it
// in world axes. Turning by the body's rotation converts one way, by its
// inverse (conjugate) the other.
std::array<double, 3> spinToBodyAxes(const std::array<double, 4> &rotation,
                                     const glm::vec3 &worldSpin) {
  const std::array<double, 3> spin = toMujoco(worldSpin);
  std::array<double, 4> inverse{};
  mju_negQuat(inverse.data(), rotation.data());
  std::array<double, 3> local{};
  mju_rotVecQuat(local.data(), spin.data(), inverse.data());
  return local;
}

// The angle nearest `current` that points the same way as `target` (they
// may differ by whole turns): turning from 179 to -179 degrees is 2 degrees,
// not 358.
double nearestAngle(double target, double current) {
  const double turn = glm::two_pi<double>();
  return target + turn * std::round((current - target) / turn);
}

} // namespace

MujocoBackend::MujocoBackend(const PhysicsSettings &settings,
                             float timestepSeconds)
    : settings(settings), timestep(timestepSeconds) {}

MujocoBackend::MujocoBackend(const MujocoBackend &other)
    : PhysicsBackend(other), settings(other.settings), timestep(other.timestep),
      model(other.model), built(other.built), synced(other.synced) {
  if (other.data) {
    data.reset(mj_makeData(model->model.get()));
    mj_copyData(data.get(), model->model.get(), other.data.get());
  }
}

std::unique_ptr<PhysicsBackend> MujocoBackend::clone() const {
  return std::make_unique<MujocoBackend>(*this);
}

void MujocoBackend::build(const WorldState &state) {
  model = std::make_shared<const MujocoModel>(
      buildMujocoModel(state, settings, timestep));
  data.reset(mj_makeData(model->model.get()));
  built = state.objects;
}

void MujocoBackend::load(const WorldState &state) {
  const mjModel &m = *model->model;
  mj_resetData(&m, data.get());
  for (const MujocoBinding &binding : model->bodies) {
    const Object &object = state.objects[binding.objectId];
    double *qpos = data->qpos + binding.qposAddress;
    double *qvel = data->qvel + binding.dofAddress;
    if (binding.driven) {
      const std::array<double, 3> position =
          toMujoco(object.transform.position);
      qpos[0] = position[0];
      qpos[1] = position[1];
      qpos[2] = headingOf(object.transform.rotation);
      continue; // starts still; its motors take over
    }
    const std::array<double, 4> rotation = toMujoco(object.transform.rotation);
    const std::array<double, 3> position = toMujoco(object.transform.position);
    std::copy(position.begin(), position.end(), qpos);
    std::copy(rotation.begin(), rotation.end(), qpos + 3);
    const std::array<double, 3> velocity = toMujoco(object.velocity);
    const std::array<double, 3> spin =
        spinToBodyAxes(rotation, object.angularVelocity);
    std::copy(velocity.begin(), velocity.end(), qvel);
    std::copy(spin.begin(), spin.end(), qvel + 3);
  }
  // Works out everything that follows from the positions (where each geom
  // is, which contacts exist) without moving anything.
  mj_forward(&m, data.get());
}

void MujocoBackend::drivePusher(const Object &blade,
                                const MujocoBinding &binding) {
  const std::array<double, 3> velocity = toMujoco(blade.velocity);
  double *ctrl = data->ctrl + binding.actuatorAddress;
  ctrl[0] = velocity[0];
  ctrl[1] = velocity[1];
  ctrl[2] = nearestAngle(headingOf(blade.transform.rotation),
                         data->qpos[binding.qposAddress + 2]);
}

// Reads the joints' own numbers (qpos, qvel), not MuJoCo's world poses
// (xpos, xquat): mj_step works those out *before* it moves anything, so
// after a step they are one step old. qpos and qvel are up to date.
void MujocoBackend::copyBack(WorldState &state) const {
  for (const MujocoBinding &binding : model->bodies) {
    Object &object = state.objects[binding.objectId];
    const double *qpos = data->qpos + binding.qposAddress;
    const double *qvel = data->qvel + binding.dofAddress;
    if (binding.driven) {
      // x and y from the sliding joints; the height never changes.
      const std::array<double, 3> position{qpos[0], qpos[1], 0.0};
      const float height = object.transform.position.y;
      object.transform.position = vectorFromMujoco(position.data());
      object.transform.position.y = height;
      object.transform.rotation = headingRotation(static_cast<float>(qpos[2]));
      const std::array<double, 3> velocity{qvel[0], qvel[1], 0.0};
      const std::array<double, 3> spin{0.0, 0.0, qvel[2]};
      object.velocity = vectorFromMujoco(velocity.data());
      object.angularVelocity = vectorFromMujoco(spin.data());
    } else {
      // A free joint's position numbers are the body's place, then its
      // rotation quaternion.
      object.transform.position = vectorFromMujoco(qpos);
      object.transform.rotation = rotationFromMujoco(qpos + 3);
      object.velocity = vectorFromMujoco(qvel);
      std::array<double, 3> spin{};
      mju_rotVecQuat(spin.data(), qvel + 3, qpos + 3);
      object.angularVelocity = vectorFromMujoco(spin.data());
    }
    object.bounds = aabbFromTransform(object.transform);
  }
}

void MujocoBackend::step(WorldState &state) {
  bool rebuild = !model || built.size() != state.objects.size();
  for (std::size_t i = 0; !rebuild && i < built.size(); ++i) {
    rebuild = !sameBuild(built[i], state.objects[i]);
  }
  bool reload = rebuild || synced.size() != state.objects.size();
  if (rebuild) {
    build(state);
  }
  for (std::size_t i = 0; !reload && i < synced.size(); ++i) {
    reload = !sameMotion(synced[i], state.objects[i]);
  }
  if (reload) {
    load(state);
  }

  for (const MujocoBinding &binding : model->bodies) {
    if (binding.driven) {
      drivePusher(state.objects[binding.objectId], binding);
    }
  }
  // MuJoCo counts its warnings. If the numbers blow up it says so, then
  // quietly resets everything to the start; carrying on would make the
  // world jump back in time, so stop with an error instead.
  const int unstableBefore = data->warning[mjWARN_BADQACC].number;
  for (int substep = 0; substep < kMujocoSubsteps; ++substep) {
    mj_step(model->model.get(), data.get());
  }
  if (data->warning[mjWARN_BADQACC].number != unstableBefore) {
    throw std::runtime_error("MuJoCo went unstable at tick " +
                             std::to_string(state.tick));
  }
  copyBack(state);
  state.contacts = {}; // MuJoCo's contacts come in P4.8
  synced = state.objects;
}

} // namespace rubblesim
