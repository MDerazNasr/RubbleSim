#pragma once

#include <glm/vec3.hpp>

namespace rubblesim {

// The kinds of shape in RubbleSim. An object's transform scale is its size:
// the full extent along each of its own axes.
//
// - Box: a box of that size.
// - Cylinder: round across x and z (so size.x == size.z, the diameter), with
//   flat ends; size.y is its length.
// - Sphere: a ball; all three sizes are its diameter.
// - Capsule: a cylinder with a half-ball on each end, round across x and z;
//   size.y is the whole length, ends included, so it is at least the diameter.
//
// The box engine collides every shape as its bounding box (docs/PLAN.md,
// "Physics model"); MuJoCo collides each as its true shape (P4.6).
enum class Shape { Box, Cylinder, Sphere, Capsule };

// The volume of a shape of this size, in cubic metres. Used to turn a
// density into a mass.
float shapeVolume(Shape shape, const glm::vec3 &size);

} // namespace rubblesim
