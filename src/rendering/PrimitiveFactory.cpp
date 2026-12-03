#include "rubblesim/rendering/PrimitiveFactory.h"

#include <glm/vec2.hpp>

#include <array>

namespace rubblesim {

namespace {

// One face of the unit cube: its outward normal and two axes across the face,
// chosen so that cross(u, v) == normal. Walking the corners in the order
// (-u,-v), (+u,-v), (+u,+v), (-u,+v) is then counter-clockwise seen from
// outside.
struct Face {
  glm::vec3 normal;
  glm::vec3 u;
  glm::vec3 v;
};

constexpr std::array<Face, 6> boxFaces{{
    {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  // +X
    {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, // -X
    {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  // +Y
    {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}, // -Y
    {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  // +Z
    {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, // -Z
}};

} // namespace

MeshData makeBox() {
  MeshData mesh;
  mesh.vertices.reserve(boxFaces.size() * 4);
  mesh.indices.reserve(boxFaces.size() * 6);

  constexpr std::array<glm::vec2, 4> corners{
      {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};

  for (const Face &face : boxFaces) {
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    const glm::vec3 centre = face.normal * 0.5F;
    for (const glm::vec2 &corner : corners) {
      const glm::vec3 position =
          centre + face.u * (0.5F * corner.x) + face.v * (0.5F * corner.y);
      mesh.vertices.push_back({position, face.normal});
    }
    // Two triangles per face: corners 0-1-2 and 0-2-3.
    for (const std::uint32_t offset : {0U, 1U, 2U, 0U, 2U, 3U}) {
      mesh.indices.push_back(first + offset);
    }
  }
  return mesh;
}

MeshData makeFloorGrid(int halfExtentMetres) {
  MeshData mesh;
  const auto addLine = [&mesh](const glm::vec3 &from, const glm::vec3 &to) {
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    const glm::vec3 up{0.0F, 1.0F, 0.0F};
    mesh.vertices.push_back({from, up});
    mesh.vertices.push_back({to, up});
    mesh.indices.push_back(first);
    mesh.indices.push_back(first + 1);
  };

  const auto edge = static_cast<float>(halfExtentMetres);
  for (int i = -halfExtentMetres; i <= halfExtentMetres; ++i) {
    const auto offset = static_cast<float>(i);
    addLine({offset, 0.0F, -edge}, {offset, 0.0F, edge}); // along Z
    addLine({-edge, 0.0F, offset}, {edge, 0.0F, offset}); // along X
  }
  return mesh;
}

} // namespace rubblesim
