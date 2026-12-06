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
  // Side: 2 per segment, plus 2 repeated at the texture's seam (P7.2).
  // Caps: 2 x (1 centre + 1 per segment).
  CHECK(cylinder.vertices.size() == 68);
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

// Texture coordinates (P7.2).

TEST_CASE("Each box face uses its own cell of the 3 x 2 layout, upright") {
  const MeshData box = rubblesim::makeBox();
  for (std::size_t face = 0; face < 6; ++face) {
    const glm::vec3 normal = box.vertices[face * 4].normal;
    const glm::ivec2 cell = rubblesim::boxFaceCell(normal);
    float minS = 1.0F;
    float maxS = 0.0F;
    float minT = 1.0F;
    float maxT = 0.0F;
    for (std::size_t corner = 0; corner < 4; ++corner) {
      const glm::vec2 uv = box.vertices[face * 4 + corner].uv;
      minS = std::min(minS, uv.x);
      maxS = std::max(maxS, uv.x);
      minT = std::min(minT, uv.y);
      maxT = std::max(maxT, uv.y);
    }
    CAPTURE(face);
    // Exactly its cell: a third of the width, half the height.
    CHECK(minS == doctest::Approx(cell.x / 3.0F));
    CHECK(maxS == doctest::Approx((cell.x + 1) / 3.0F));
    CHECK(minT == doctest::Approx(cell.y / 2.0F));
    CHECK(maxT == doctest::Approx((cell.y + 1) / 2.0F));
  }
  // The six faces use six different cells.
  CHECK(rubblesim::boxFaceCell({0, 0, 1}) == glm::ivec2(0, 0));  // front
  CHECK(rubblesim::boxFaceCell({1, 0, 0}) == glm::ivec2(1, 0));  // right
  CHECK(rubblesim::boxFaceCell({0, 0, -1}) == glm::ivec2(2, 0)); // back
  CHECK(rubblesim::boxFaceCell({-1, 0, 0}) == glm::ivec2(0, 1)); // left
  CHECK(rubblesim::boxFaceCell({0, 1, 0}) == glm::ivec2(1, 1));  // top
  CHECK(rubblesim::boxFaceCell({0, -1, 0}) == glm::ivec2(2, 1)); // bottom
}

TEST_CASE("Box pictures stand upright and read left to right from outside") {
  const MeshData box = rubblesim::makeBox();
  for (const rubblesim::Vertex &v : box.vertices) {
    CAPTURE(v.normal);
    if (v.normal.z > 0.5F) { // front, seen from +Z: right is +X, up is +Y
      CHECK(v.uv.x == doctest::Approx((v.position.x + 0.5F) / 3.0F));
      CHECK(v.uv.y == doctest::Approx((0.5F - v.position.y) / 2.0F));
    }
    if (v.normal.x > 0.5F) { // right, seen from +X: right is -Z
      CHECK(v.uv.x == doctest::Approx((1.0F + 0.5F - v.position.z) / 3.0F));
      CHECK(v.uv.y == doctest::Approx((0.5F - v.position.y) / 2.0F));
    }
    if (v.normal.y > 0.5F) { // top, seen from above: far side (-Z) at the top
      CHECK(v.uv.x == doctest::Approx((1.0F + v.position.x + 0.5F) / 3.0F));
      CHECK(v.uv.y == doctest::Approx((1.0F + v.position.z + 0.5F) / 2.0F));
    }
  }
}

TEST_CASE("A cylinder's side wraps the top half; its caps the bottom half") {
  const MeshData cylinder = makeCylinder(16);
  for (std::size_t i = 0; i < 34; ++i) { // the side's vertices
    const rubblesim::Vertex &v = cylinder.vertices[i];
    CHECK(v.uv.y == doctest::Approx(v.position.y > 0.0F ? 0.0F : 0.5F));
    CHECK(v.uv.x >= 0.0F);
    CHECK(v.uv.x <= 1.0F);
  }
  // The seam: the first and last columns are the same place, s 0 and 1.
  CHECK(cylinder.vertices[0].position == cylinder.vertices[32].position);
  CHECK(cylinder.vertices[0].uv.x == 0.0F);
  CHECK(cylinder.vertices[32].uv.x == 1.0F);
  // Caps: centres in the middle of their squares.
  const rubblesim::Vertex &topCentre = cylinder.vertices[34];
  CHECK(topCentre.normal.y == 1.0F);
  CHECK(topCentre.uv == glm::vec2(0.25F, 0.75F));
  const rubblesim::Vertex &bottomCentre = cylinder.vertices[34 + 17];
  CHECK(bottomCentre.normal.y == -1.0F);
  CHECK(bottomCentre.uv == glm::vec2(0.75F, 0.75F));
  for (std::size_t i = 34; i < cylinder.vertices.size(); ++i) {
    const rubblesim::Vertex &v = cylinder.vertices[i];
    CHECK(v.uv.y >= 0.5F);
    CHECK((v.normal.y > 0.0F ? v.uv.x <= 0.5F : v.uv.x >= 0.5F));
  }
}

TEST_CASE("A sphere wraps its picture like a world map") {
  const MeshData sphere = rubblesim::makeSphere(16, 8);
  for (const rubblesim::Vertex &v : sphere.vertices) {
    // t from the north pole (y = +0.5) at 0 to the south pole at 1.
    CHECK(v.uv.y ==
          doctest::Approx(std::acos(v.position.y / 0.5F) / 3.14159265F)
              .epsilon(0.001));
    CHECK(v.uv.x >= 0.0F);
    CHECK(v.uv.x <= 1.0F);
  }
  CHECK(sphere.vertices.front().uv == glm::vec2(0.0F, 0.0F));
  CHECK(sphere.vertices.back().uv == glm::vec2(1.0F, 1.0F));
}

TEST_CASE("A quad is a unit square facing +Z with its whole picture") {
  const MeshData quad = rubblesim::makeQuad();
  REQUIRE(quad.vertices.size() == 4);
  REQUIRE(quad.indices.size() == 6);
  for (const rubblesim::Vertex &v : quad.vertices) {
    CHECK(v.normal == glm::vec3(0.0F, 0.0F, 1.0F));
    CHECK(v.position.z == 0.0F);
    CHECK(std::abs(v.position.x) == 0.5F);
    // Top-left of the square (x -0.5, y +0.5) is the picture's top-left.
    CHECK(v.uv.x == doctest::Approx(v.position.x + 0.5F));
    CHECK(v.uv.y == doctest::Approx(0.5F - v.position.y));
  }
  // Counter-clockwise seen from the front (+Z).
  const glm::vec3 a = quad.vertices[quad.indices[0]].position;
  const glm::vec3 b = quad.vertices[quad.indices[1]].position;
  const glm::vec3 c = quad.vertices[quad.indices[2]].position;
  CHECK(glm::cross(b - a, c - a).z > 0.0F);
}
