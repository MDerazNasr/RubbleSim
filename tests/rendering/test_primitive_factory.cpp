#include "rubblesim/rendering/PrimitiveFactory.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>

#include <cmath>

using rubblesim::makeBox;
using rubblesim::MeshData;

TEST_CASE("Box has 24 vertices and 12 triangles") {
  const MeshData box = makeBox();
  CHECK(box.vertices.size() == 24);
  CHECK(box.indices.size() == 36);
  for (const std::uint32_t index : box.indices) {
    CHECK(index < box.vertices.size());
  }
}

TEST_CASE("Box fills the unit cube centred on the origin") {
  for (const auto &vertex : makeBox().vertices) {
    for (int axis = 0; axis < 3; ++axis) {
      // Every corner coordinate is exactly -0.5 or +0.5.
      CHECK(std::abs(vertex.position[axis]) == doctest::Approx(0.5F));
    }
  }
}

TEST_CASE("Box normals point outward with unit length") {
  for (const auto &vertex : makeBox().vertices) {
    CHECK(glm::length(vertex.normal) == doctest::Approx(1.0F));
    // A vertex on the face pointing along n sits at +0.5 along n.
    CHECK(glm::dot(vertex.position, vertex.normal) == doctest::Approx(0.5F));
  }
}

TEST_CASE("Box triangles wind counter-clockwise seen from outside") {
  const MeshData box = makeBox();
  for (std::size_t i = 0; i < box.indices.size(); i += 3) {
    const auto &a = box.vertices[box.indices[i]];
    const auto &b = box.vertices[box.indices[i + 1]];
    const auto &c = box.vertices[box.indices[i + 2]];
    // The right-hand rule: the cross product of two edges of a CCW triangle
    // points out of its front side.
    const glm::vec3 faceNormal =
        glm::cross(b.position - a.position, c.position - a.position);
    CHECK(glm::dot(faceNormal, a.normal) > 0.0F);
  }
}
