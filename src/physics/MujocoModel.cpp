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
  // Bounciness (restitution) is not passed on: MuJoCo's contacts keep their
  // default, critically damped spring (no bounce). Bouncy springs need
  // smaller steps than ours to stay stable (measured in the P4.6 lesson).
}

} // namespace

MujocoModel buildMujocoModel(const WorldState &state,
                             const PhysicsSettings &settings,
                             float timestepSeconds) {
  MujocoModel result;
  result.spec.reset(mj_makeSpec());
  mjSpec &spec = *result.spec;
  spec.option.timestep = timestepSeconds;
  copyTo(spec.option.gravity, toMujoco(settings.gravity));
  // Bodies that stay slow are left out of the solve until something touches
  // them, like the box engine's sleeping (P3.9).
  spec.option.enableflags |= mjENBL_SLEEP;

  mjsBody *world = mjs_findBody(&spec, "world");
  // The ground: an endless plane (MuJoCo's size 0 means endless) at the floor
  // height. Its normal is MuJoCo's z, our y.
  mjsGeom *ground = mjs_addGeom(world, nullptr);
  mjs_setName(ground->element, "ground");
  ground->type = mjGEOM_PLANE;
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
    mjsBody *body = mjs_addBody(world, nullptr);
    mjs_setName(body->element, name.c_str());
    copyTo(body->pos, toMujoco(object.transform.position));
    copyTo(body->quat, toMujoco(object.transform.rotation));
    mjsGeom *geom = mjs_addGeom(body, nullptr);
    describeGeom(*geom, object);
    if (object.isKinematic) {
      // Moved by setting its position each step (P4.7); its mass doesn't
      // matter, as nothing can push it.
      body->mocap = 1;
    } else {
      mjs_addFreeJoint(body);
      geom->mass = object.mass;
      // Against the ground, walls and pusher, a free object's own material
      // decides (higher priority wins outright). Between two free objects
      // MuJoCo combines them: the larger friction, the average spring.
      geom->priority = 1;
    }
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
    MujocoBinding binding;
    binding.objectId = object.id;
    binding.bodyId =
        mj_name2id(result.model.get(), mjOBJ_BODY, nameOf(object).c_str());
    binding.mocapId = result.model->body_mocapid[binding.bodyId];
    result.bodies.push_back(binding);
  }
  return result;
}

} // namespace rubblesim
