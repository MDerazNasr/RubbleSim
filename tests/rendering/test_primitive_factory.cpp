#include "rubblesim/rendering/PrimitiveFactory.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>

#include <cmath>

using rubblesim::makeBox;
using rubblesim::makeCylinder;
using rubblesim::makeFloorGrid;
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

TEST_CASE("Floor grid has a line per metre in both directions, all on y = 0") {
  const MeshData grid = makeFloorGrid(2);
  // -2, -1, 0, 1 and 2: five lines each way, two ends each.
  CHECK(grid.vertices.size() == 20);
  REQUIRE(grid.indices.size() == 20);

  for (std::size_t i = 0; i < grid.indices.size(); i += 2) {
    const glm::vec3 from = grid.vertices[grid.indices[i]].position;
    const glm::vec3 to = grid.vertices[grid.indices[i + 1]].position;
    CHECK(from.y == 0.0F);
    CHECK(to.y == 0.0F);
    // Each line runs the full 4 m, straight along X or Z.
    CHECK(glm::distance(from, to) == 4.0F);
    CHECK((from.x == to.x || from.z == to.z));
  }
}

TEST_CASE("Cylinder has the expected size and unit outward normals") {
  const MeshData cylinder = makeCylinder(16);
  // Side: 2 per segment. Caps: 2 x (1 centre + 1 per segment).
  CHECK(cylinder.vertices.size() == 66);
  // Side: 2 triangles per segment. Caps: 2 x 1.
  CHECK(cylinder.indices.size() == 16 * 4 * 3);

  for (const rubblesim::Vertex &vertex : cylinder.vertices) {
    CHECK(std::abs(vertex.position.y) == 0.5F);
    CHECK(std::hypot(vertex.position.x, vertex.position.z) <= 0.50001F);
    CHECK(glm::length(vertex.normal) == doctest::Approx(1.0F));
    CHECK(glm::dot(vertex.normal, vertex.position) == doctest::Approx(0.5F));
  }
}

// Adding up the signed volumes of the tetrahedra from the origin to every
// triangle gives the solid's volume only if the surface has no holes and every
// triangle winds the same way.
TEST_CASE("Cylinder is closed and winds counter-clockwise") {
  constexpr int segments = 32;
  const MeshData cylinder = makeCylinder(segments);
  REQUIRE(cylinder.indices.size() % 3 == 0);

  float volume = 0.0F;
  for (std::size_t i = 0; i < cylinder.indices.size(); i += 3) {
    const glm::vec3 a = cylinder.vertices[cylinder.indices[i]].position;
    const glm::vec3 b = cylinder.vertices[cylinder.indices[i + 1]].position;
    const glm::vec3 c = cylinder.vertices[cylinder.indices[i + 2]].position;
    const float part = glm::dot(a, glm::cross(b, c)) / 6.0F;
    CHECK(part > 0.0F);
    volume += part;
  }

  // A prism of height 1 over a regular polygon of radius 0.5.
  const float expected =
      0.5F * segments * 0.25F * std::sin(6.2831853F / segments);
  CHECK(volume == doctest::Approx(expected).epsilon(0.0001));
}

TEST_CASE("Cylinder never has fewer than three segments") {
  CHECK(makeCylinder(0).indices.size() == makeCylinder(3).indices.size());
}

TEST_CASE("Sphere vertices sit on a ball of diameter 1, normals pointing out") {
  const MeshData sphere = rubblesim::makeSphere(16, 8);
  // A (rings + 1) x (segments + 1) grid.
  CHECK(sphere.vertices.size() == 9 * 17);
  // Two triangles per patch, minus one per patch at each pole.
  CHECK(sphere.indices.size() == 3 * (2 * 16 * 8 - 2 * 16));
  for (const auto &vertex : sphere.vertices) {
    CHECK(glm::length(vertex.position) == doctest::Approx(0.5F));
    CHECK(glm::length(vertex.normal) == doctest::Approx(1.0F));
    // The normal is the direction from the centre.
    CHECK(glm::dot(vertex.position, vertex.normal) == doctest::Approx(0.5F));
  }
  for (const std::uint32_t index : sphere.indices) {
    CHECK(index < sphere.vertices.size());
  }
}

// The same signed-volume test as the cylinder: closed, every triangle facing
// out, and close to a true ball's volume, pi/6, getting closer with detail.
TEST_CASE("Sphere is closed and winds counter-clockwise") {
  const auto volumeOf = [](const MeshData &mesh) {
    float volume = 0.0F;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
      const glm::vec3 a = mesh.vertices[mesh.indices[i]].position;
      const glm::vec3 b = mesh.vertices[mesh.indices[i + 1]].position;
      const glm::vec3 c = mesh.vertices[mesh.indices[i + 2]].position;
      const float part = glm::dot(a, glm::cross(b, c)) / 6.0F;
      CHECK(part > 0.0F);
      volume += part;
    }
    return volume;
  };
  const float ball = 3.14159265F / 6.0F;
  const float coarse = volumeOf(rubblesim::makeSphere(8, 4));
  const float fine = volumeOf(rubblesim::makeSphere(32, 16));
  CHECK(coarse < fine);
  CHECK(fine < ball); // flat triangles cut inside the round surface
  CHECK(fine == doctest::Approx(ball).epsilon(0.03));
}

TEST_CASE("Sphere never has fewer than three segments or two rings") {
  CHECK(rubblesim::makeSphere(0, 0).indices.size() ==
        rubblesim::makeSphere(3, 2).indices.size());
}
