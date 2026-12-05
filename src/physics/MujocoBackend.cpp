#include "rubblesim/physics/MujocoBackend.h"

#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Pusher.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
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

// Sorted by pair, the order every contact list in RubbleSim uses.
bool pairOrder(const Contact &a, const Contact &b) {
  return a.first != b.first ? a.first < b.first : a.second < b.second;
}

// The box engine's sleep rule, on MuJoCo's velocities: slower than the limit
// for long enough means asleep; faster means awake again. Unlike the box
// engine it never changes a velocity: MuJoCo owns those.
void updateSleepFlags(std::vector<Object> &objects, float timestep,
                      const SleepSettings &settings) {
  if (!settings.enabled) {
    return;
  }
  for (Object &object : objects) {
    if (object.isStatic || object.isKinematic) {
      continue;
    }
    if (glm::length(object.velocity) >= settings.speedLimit) {
      object.isSleeping = false;
      object.restSeconds = 0.0F;
    } else if (!object.isSleeping) {
      object.restSeconds += timestep;
      if (object.restSeconds >= settings.secondsToSleep) {
        object.isSleeping = true;
        object.restSeconds = 0.0F;
      }
    }
  }
}

// One pair's contacts while they are being added up over a tick. MuJoCo may
// report several points for a pair (a box on a box: its corners); they
// become one Contact, at the push-weighted average point and normal.
struct GatheredPair {
  Contact contact;           // normal and point hold push-weighted sums
  glm::vec3 pointSum{0.0F};  // plain sum of the points
  glm::vec3 normalSum{0.0F}; // plain sum of the normals
  int points = 0;
  int substeps = 0;     // how many of the tick's substeps reported it
  int lastSubstep = -1; // the last one that did
};

// Adds the contacts MuJoCo solved in its last step.
void gatherContacts(const MujocoModel &mujoco, const mjData &data, int substep,
                    float substepSeconds, std::vector<GatheredPair> &pairs) {
  const mjModel &model = *mujoco.model;
  for (int i = 0; i < data.ncon; ++i) {
    const mjContact &found = data.contact[i];
    const int a = mujoco.geomObject[static_cast<std::size_t>(found.geom[0])];
    const int b = mujoco.geomObject[static_cast<std::size_t>(found.geom[1])];
    if (found.exclude != 0 || a < 0 || b < 0) {
      continue; // not solved, or against the ground
    }
    // Force on geom[1] in the contact's frame: along the normal (frame row
    // 1), then along the two friction directions (rows 2 and 3).
    std::array<double, 6> force{};
    mj_contactForce(&model, &data, i, force.data());
    glm::vec3 normal = vectorFromMujoco(found.frame);
    glm::vec3 friction =
        static_cast<float>(force[1]) * vectorFromMujoco(found.frame + 3) +
        static_cast<float>(force[2]) * vectorFromMujoco(found.frame + 6);
    // RubbleSim's pairs have the lower id first, the normal pointing from
    // first to second and friction acting on second: swap if needed.
    auto first = static_cast<std::uint32_t>(a);
    auto second = static_cast<std::uint32_t>(b);
    if (first > second) {
      std::swap(first, second);
      normal = -normal;
      friction = -friction;
    }
    auto match =
        std::find_if(pairs.begin(), pairs.end(), [&](const GatheredPair &pair) {
          return pair.contact.first == first && pair.contact.second == second;
        });
    if (match == pairs.end()) {
      GatheredPair added;
      added.contact.first = first;
      added.contact.second = second;
      added.contact.normal = glm::vec3(0.0F);
      pairs.push_back(added);
      match = pairs.end() - 1;
    }
    GatheredPair &pair = *match;
    const glm::vec3 point = vectorFromMujoco(found.pos);
    const float push = static_cast<float>(force[0]) * substepSeconds;
    pair.contact.normal += push * normal;
    pair.contact.point += push * point;
    pair.contact.normalImpulse += push;
    pair.contact.frictionImpulse += friction * substepSeconds;
    pair.contact.penetration =
        std::max(pair.contact.penetration, static_cast<float>(-found.dist));
    pair.pointSum += point;
    pair.normalSum += normal;
    ++pair.points;
    if (pair.lastSubstep != substep) {
      pair.lastSubstep = substep;
      ++pair.substeps;
    }
  }
}

// The finished contacts: averages instead of sums, the relative velocity
// from before the step, sorted by pair.
std::vector<Contact> finishContacts(std::vector<GatheredPair> &pairs,
                                    const std::vector<glm::vec3> &before) {
  std::vector<Contact> contacts;
  contacts.reserve(pairs.size());
  for (GatheredPair &pair : pairs) {
    Contact &contact = pair.contact;
    if (contact.normalImpulse > 0.0F) {
      contact.point /= contact.normalImpulse;
      contact.normal = glm::normalize(contact.normal);
    } else {
      // Touching without pushing yet: plain averages.
      contact.point = pair.pointSum / static_cast<float>(pair.points);
      contact.normal = glm::normalize(pair.normalSum);
    }
    contact.relativeVelocity = before[contact.second] - before[contact.first];
    contacts.push_back(contact);
  }
  std::sort(contacts.begin(), contacts.end(), pairOrder);
  return contacts;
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
    object.bounds = aabbOfShape(object.shape, object.transform);
  }
}

// Asleep in MuJoCo, or static: it isn't moving and MuJoCo won't move it.
bool MujocoBackend::isStill(std::uint32_t id) const {
  for (const MujocoBinding &binding : model->bodies) {
    if (binding.objectId == id) {
      return !binding.driven && data->body_awake[binding.bodyId] == mjS_ASLEEP;
    }
  }
  return true; // static: part of the world
}

// MuJoCo stops checking contacts between bodies that sleep, so a settled
// stack would report nothing. The box engine keeps a sleeping pair's contact
// as it was when they fell asleep; do the same: a pair from last tick that
// MuJoCo didn't report, where neither side is awake, is carried over.
void MujocoBackend::keepSleepingContacts(const std::vector<Contact> &previous,
                                         std::vector<Contact> &contacts) const {
  const std::size_t found = contacts.size();
  for (const Contact &old : previous) {
    const bool reported = std::any_of(
        contacts.begin(), contacts.begin() + static_cast<std::ptrdiff_t>(found),
        [&](const Contact &contact) {
          return contact.first == old.first && contact.second == old.second;
        });
    if (!reported && isStill(old.first) && isStill(old.second)) {
      Contact kept = old;
      kept.relativeVelocity = glm::vec3(0.0F); // neither is moving
      contacts.push_back(kept);
    }
  }
  std::sort(contacts.begin(), contacts.end(), pairOrder);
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
  // Velocities before the step, for the contacts' relative velocity (as the
  // box engine records it: before anything was solved).
  std::vector<glm::vec3> before;
  before.reserve(state.objects.size());
  for (const Object &object : state.objects) {
    before.push_back(object.velocity);
  }

  const int unstableBefore = data->warning[mjWARN_BADQACC].number;
  const float substep = timestep / static_cast<float>(kMujocoSubsteps);
  std::vector<GatheredPair> pairs;
  for (int i = 0; i < kMujocoSubsteps; ++i) {
    mj_step(model->model.get(), data.get());
    // mj_step leaves the contacts it solved, and their forces, in data.
    gatherContacts(*model, *data, i, substep, pairs);
  }
  if (data->warning[mjWARN_BADQACC].number != unstableBefore) {
    throw std::runtime_error("MuJoCo went unstable at tick " +
                             std::to_string(state.tick));
  }
  copyBack(state);

  // A pair that fell asleep partway through the tick was only reported for
  // the substeps before: it pressed the same way through the rest, so scale
  // its impulses up to the whole tick.
  for (GatheredPair &pair : pairs) {
    if (pair.substeps < kMujocoSubsteps && isStill(pair.contact.first) &&
        isStill(pair.contact.second)) {
      const float scale = static_cast<float>(kMujocoSubsteps) /
                          static_cast<float>(pair.substeps);
      pair.contact.normalImpulse *= scale;
      pair.contact.frictionImpulse *= scale;
      // The point and normal sums are weighted by push; they become averages
      // in finishContacts, so dividing by the scaled total needs them scaled.
      pair.contact.point *= scale;
      pair.contact.normal *= scale;
    }
  }
  std::vector<Contact> contacts = finishContacts(pairs, before);
  keepSleepingContacts(state.contacts.contacts, contacts);
  state.contacts = {std::move(contacts), {}};

  updateSleepFlags(state.objects, timestep, settings.sleep);
  synced = state.objects;
}

} // namespace rubblesim
