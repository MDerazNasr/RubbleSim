#include "rubblesim/physics/MujocoModel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace rubblesim {

std::array<double, 3> toMujoco(const glm::vec3 &vector) {
  return {vector.x, -vector.z, vector.y};
}

glm::vec3 vectorFromMujoco(const double *vector) {
  return {static_cast<float>(vector[0]), static_cast<float>(vector[2]),
          static_cast<float>(-vector[1])};
}

// A quaternion's (x, y, z) part is its turning axis (scaled by sin(angle/2)),
// so it changes axes exactly like a vector; w, the angle part, stays.
std::array<double, 4> toMujoco(const glm::quat &rotation) {
  return {rotation.w, rotation.x, -rotation.z, rotation.y};
}

glm::quat rotationFromMujoco(const double *quaternion) {
  return {static_cast<float>(quaternion[0]), static_cast<float>(quaternion[1]),
          static_cast<float>(quaternion[3]),
          static_cast<float>(-quaternion[2])};
}

std::array<double, 3> mujocoGeomSize(Shape shape, const glm::vec3 &size) {
  const double radius = size.x / 2.0;
  switch (shape) {
  case Shape::Box: {
    const std::array<double, 3> half = toMujoco(size * 0.5F);
    return {half[0], std::abs(half[1]), half[2]}; // sizes, so no minus sign
  }
  case Shape::Sphere:
    return {radius, 0.0, 0.0};
  case Shape::Cylinder:
    return {radius, size.y / 2.0, 0.0};
  case Shape::Capsule:
    // Our length includes the rounded ends; MuJoCo's half-length doesn't.
    return {radius, size.y / 2.0 - radius, 0.0};
  }
  return {0.0, 0.0, 0.0}; // unreachable; -Wall warns if a Shape is missing
}

namespace {

mjtGeom geomType(Shape shape) {
  switch (shape) {
  case Shape::Box:
    return mjGEOM_BOX;
  case Shape::Cylinder:
    return mjGEOM_CYLINDER;
  case Shape::Sphere:
    return mjGEOM_SPHERE;
  case Shape::Capsule:
    return mjGEOM_CAPSULE;
  }
  return mjGEOM_BOX; // unreachable
}

std::string nameOf(const Object &object) {
  return "object" + std::to_string(object.id);
}

template <std::size_t N>
void copyTo(double *destination, const std::array<double, N> &source) {
  std::copy(source.begin(), source.end(), destination);
}

// Which pairs of geoms can touch: two touch if either's "type" bits overlap
// the other's "affinity" bits. Everything is in both groups except the
// ground (group 1 only) and the pusher's blade (group 2 only), so the blade
// slides over the ground without rubbing on it but hits everything else.
constexpr int kGroundGroup = 1;
constexpr int kBladeGroup = 2;
constexpr int kEveryGroup = kGroundGroup | kBladeGroup;

void setGroup(mjsGeom &geom, int group) {
  geom.contype = group;
  geom.conaffinity = group;
}

// The shape and material of one object, as a MuJoCo geom.
void describeGeom(mjsGeom &geom, const Object &object) {
  geom.type = geomType(object.shape);
  copyTo(geom.size, mujocoGeomSize(object.shape, object.transform.scale));
  // Friction is (sliding, twisting, rolling), whatever the comment in
  // mjspec.h says (found in the P4.1 trial). Twisting keeps MuJoCo's default.
  geom.friction[0] = object.friction;
  geom.friction[2] = object.rollingFriction;
  // Sliding, twisting and rolling friction all act (MuJoCo's condim 6).
  geom.condim = 6;
  setGroup(geom, kEveryGroup);
  // Bounciness (restitution) is not passed on: MuJoCo's contacts keep their
  // default, critically damped spring (no bounce). Bouncy springs need
  // smaller steps than ours to stay stable (measured in the P4.6 lesson).
}

// The pusher: a body at its height (sliding joints give its x and y, the
// hinge its heading, all as absolute values in MuJoCo's axes), with a motor
// on each joint. Motors make it behave like a robot: it reaches the
// commanded speed quickly, but a wall or a pinned crate stalls it instead of
// being driven through. It never sleeps, so commands always reach it.
void addDrivenBody(mjSpec &spec, mjsBody &world, const Object &object) {
  const std::string name = nameOf(object);
  mjsBody *body = mjs_addBody(&world, nullptr);
  mjs_setName(body->element, name.c_str());
  copyTo(body->pos,
         toMujoco(glm::vec3(0.0F, object.transform.position.y, 0.0F)));
  body->sleep = mjSLEEP_NEVER;

  struct JointSpec {
    const char *suffix;
    mjtJoint type;
    std::array<double, 3> axis;
  };
  const std::array<JointSpec, 3> joints{
      {{"_slide_x", mjJNT_SLIDE, {1.0, 0.0, 0.0}},
       {"_slide_y", mjJNT_SLIDE, {0.0, 1.0, 0.0}},
       {"_turn", mjJNT_HINGE, {0.0, 0.0, 1.0}}}};
  for (const JointSpec &joint : joints) {
    mjsJoint *added = mjs_addJoint(body, nullptr);
    mjs_setName(added->element, (name + joint.suffix).c_str());
    added->type = joint.type;
    copyTo(added->axis, joint.axis);
  }

  mjsGeom *geom = mjs_addGeom(body, nullptr);
  describeGeom(*geom, object);
  geom->mass = kPusherMassKg;
  setGroup(*geom, kBladeGroup);

  // Sliding motors: force = gain x (commanded - actual speed), at most
  // mass x max acceleration. Gain = mass / response time.
  const double force = kPusherMassKg * kPusherMaxAcceleration;
  for (int axis = 0; axis < 2; ++axis) {
    mjsActuator *motor = mjs_addActuator(&spec, nullptr);
    mjs_setName(motor->element, (name + joints[axis].suffix).c_str());
    motor->trntype = mjTRN_JOINT;
    mjs_setString(motor->target, (name + joints[axis].suffix).c_str());
    mjs_setToVelocity(motor, kPusherMassKg / kPusherResponseSeconds);
    motor->forcelimited = mjLIMITED_TRUE;
    motor->forcerange[0] = -force;
    motor->forcerange[1] = force;
  }
  // Turning motor: a spring to the commanded heading, critically damped (no
  // overshoot), stiffness inertia x rate^2. The inertia about the vertical of
  // a box w by t: mass (w^2 + t^2) / 12.
  const glm::vec3 size = object.transform.scale;
  const double inertia =
      kPusherMassKg * (size.x * size.x + size.z * size.z) / 12.0;
  mjsActuator *turn = mjs_addActuator(&spec, nullptr);
  mjs_setName(turn->element, (name + joints[2].suffix).c_str());
  turn->trntype = mjTRN_JOINT;
  mjs_setString(turn->target, (name + joints[2].suffix).c_str());
  double criticallyDamped[1] = {1.0};
  mjs_setToPosition(turn, inertia * kPusherTurnRate * kPusherTurnRate, nullptr,
                    criticallyDamped, nullptr, 0.0);
  turn->forcelimited = mjLIMITED_TRUE;
  turn->forcerange[0] = -inertia * kPusherMaxTurnAcceleration;
  turn->forcerange[1] = inertia * kPusherMaxTurnAcceleration;
}

} // namespace

MujocoModel buildMujocoModel(const WorldState &state,
                             const PhysicsSettings &settings,
                             float timestepSeconds) {
  MujocoModel result;
  result.spec.reset(mj_makeSpec());
  mjSpec &spec = *result.spec;
  spec.option.timestep = timestepSeconds / kMujocoSubsteps;
  copyTo(spec.option.gravity, toMujoco(settings.gravity));
  // Bodies that stay slow are left out of the solve until something touches
  // them, like the box engine's sleeping (P3.9).
  spec.option.enableflags |= mjENBL_SLEEP;
  // MuJoCo's recommended integrator: it treats velocity-dependent forces
  // (the pusher's motors, damping) implicitly. With the default (Euler), a
  // thin heavy pipe caught by the 500 kg blade blew up in 2 of 20 drives.
  spec.option.integrator = mjINT_IMPLICITFAST;

  mjsBody *world = mjs_findBody(&spec, "world");
  // The ground: an endless plane (MuJoCo's size 0 means endless) at the floor
  // height. Its normal is MuJoCo's z, our y.
  mjsGeom *ground = mjs_addGeom(world, nullptr);
  mjs_setName(ground->element, "ground");
  ground->type = mjGEOM_PLANE;
  setGroup(*ground, kGroundGroup);
  copyTo(ground->size, std::array<double, 3>{0.0, 0.0, 1.0});
  copyTo(ground->pos, toMujoco(glm::vec3(0.0F, settings.floorHeight, 0.0F)));

  for (const Object &object : state.objects) {
    const std::string name = nameOf(object);
    if (object.isStatic) {
      // Fixed to the world: a geom of the world body, placed directly.
      mjsGeom *geom = mjs_addGeom(world, nullptr);
      mjs_setName(geom->element, name.c_str());
      describeGeom(*geom, object);
      copyTo(geom->pos, toMujoco(object.transform.position));
      copyTo(geom->quat, toMujoco(object.transform.rotation));
      continue;
    }
    if (object.isKinematic) {
      addDrivenBody(spec, *world, object);
      continue;
    }
    mjsBody *body = mjs_addBody(world, nullptr);
    mjs_setName(body->element, name.c_str());
    copyTo(body->pos, toMujoco(object.transform.position));
    copyTo(body->quat, toMujoco(object.transform.rotation));
    mjs_addFreeJoint(body);
    mjsGeom *geom = mjs_addGeom(body, nullptr);
    describeGeom(*geom, object);
    geom->mass = object.mass;
    // Against the ground, walls and pusher, a free object's own material
    // decides (higher priority wins outright). Between two free objects
    // MuJoCo combines them: the larger friction, the average spring.
    geom->priority = 1;
  }

  result.model.reset(mj_compile(&spec, nullptr));
  if (!result.model) {
    throw std::runtime_error(
        std::string("MuJoCo couldn't compile the world: ") +
        mjs_getError(&spec));
  }
  for (const Object &object : state.objects) {
    if (object.isStatic) {
      continue;
    }
    const mjModel &model = *result.model;
    MujocoBinding binding;
    binding.objectId = object.id;
    binding.bodyId = mj_name2id(&model, mjOBJ_BODY, nameOf(object).c_str());
    const int firstJoint = model.body_jntadr[binding.bodyId];
    binding.driven = object.isKinematic;
    binding.qposAddress = model.jnt_qposadr[firstJoint];
    binding.dofAddress = model.jnt_dofadr[firstJoint];
    if (binding.driven) {
      binding.actuatorAddress = mj_name2id(
          &model, mjOBJ_ACTUATOR, (nameOf(object) + "_slide_x").c_str());
    }
    result.bodies.push_back(binding);
  }

  const mjModel &model = *result.model;
  result.geomObject.assign(static_cast<std::size_t>(model.ngeom), -1);
  for (const Object &object : state.objects) {
    const std::string name = nameOf(object);
    // A static object is a named geom of the world; any other is a body
    // whose single geom is its shape.
    const int geom =
        object.isStatic
            ? mj_name2id(&model, mjOBJ_GEOM, name.c_str())
            : model.body_geomadr[mj_name2id(&model, mjOBJ_BODY, name.c_str())];
    result.geomObject[static_cast<std::size_t>(geom)] =
        static_cast<int>(object.id);
  }
  return result;
}

} // namespace rubblesim
