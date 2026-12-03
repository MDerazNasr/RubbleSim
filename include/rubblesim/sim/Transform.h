#pragma once
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// struct creates a type that groups related values
// struct memebrs are public unless specified
struct Transform {
  // glm::vec3 stores 3 flating point numbers
  // They normally represet the X,Y,Z components of a value
  // position describes where an object is located
  // rotationRadians describes rotation around the X,Y,Z axes
  // radians are the angle unit used by GLM
  // 1 complete rotation is approx 6.28318 rad
  // scale describes the size multiplier along each of the acis
  // values inside the struct are default memeber initzialiesr, every nrwe
  // transform geinfs with these values unless diff ones are given
  glm::vec3 position{0.0F, 0.0F, 0.0F};
  glm::vec3 rotationRadians{0.0F, 0.0F, 0.0F};
  glm::vec3 scale{1.0F, 1.0F, 1.0F};
};

// Returns the matrix that takes a point from model space to world space.
// It scales first, then rotates about X, then Y, then Z, then translates:
// T * Rz * Ry * Rx * S, for column vectors (matrix * point).
glm::mat4 modelMatrix(const Transform &transform);

// Returns the matrix that takes surface normals from model space to world
// space: the inverse transpose of the model matrix's 3x3 part. The model matrix
// itself would tilt normals off the surface when the scale differs per axis.
// Results are not unit length. The scale must not be 0 on any axis.
glm::mat3 normalMatrix(const glm::mat4 &model);

} // namespace rubblesim
