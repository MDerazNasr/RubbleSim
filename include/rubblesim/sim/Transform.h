#pragma once

#include <glm/ext/quaternion_float.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// Where an object is, which way it faces and how big it is.
struct Transform {
  glm::vec3 position{0.0F, 0.0F, 0.0F}; // metres
  // Which way the object faces, as a unit quaternion (see
  // docs/study/concepts/rotation-and-mujoco.md). GLM's constructor takes
  // (w, x, y, z); (1, 0, 0, 0) is "not turned". Engines that rotate objects
  // (MuJoCo) change it every step; the box engine never does.
  glm::quat rotation{1.0F, 0.0F, 0.0F, 0.0F};
  glm::vec3 scale{1.0F, 1.0F, 1.0F}; // size multiplier along each own axis
};

// The rotation that turns about X, then Y, then Z by the given angles in
// radians (each about the world's fixed axes). Scenario files give rotations
// this way, in degrees, because three angles are easy to write; the world
// stores the quaternion.
glm::quat rotationFromEulerRadians(const glm::vec3 &radians);

// Returns the matrix that takes a point from model space to world space.
// It scales first, then rotates, then translates: T * R * S, for column
// vectors (matrix * point).
glm::mat4 modelMatrix(const Transform &transform);

// Returns the matrix that takes surface normals from model space to world
// space: the inverse transpose of the model matrix's 3x3 part. The model matrix
// itself would tilt normals off the surface when the scale differs per axis.
// Results are not unit length. The scale must not be 0 on any axis.
glm::mat3 normalMatrix(const glm::mat4 &model);

} // namespace rubblesim
