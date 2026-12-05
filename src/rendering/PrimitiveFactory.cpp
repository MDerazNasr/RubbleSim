#include "rubblesim/rendering/PrimitiveFactory.h"

#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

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

MeshData makeCylinder(int segments) {
  constexpr float radius = 0.5F;
  constexpr float halfHeight = 0.5F;
  const auto count = static_cast<std::uint32_t>(std::max(segments, 3));

  // Directions around the circle, starting at +X and turning towards +Z.
  std::vector<glm::vec3> around;
  around.reserve(count);
  for (std::uint32_t i = 0; i < count; ++i) {
    const float angle = glm::two_pi<float>() * static_cast<float>(i) /
                        static_cast<float>(count);
    around.push_back({std::cos(angle), 0.0F, std::sin(angle)});
  }

  MeshData mesh;
  const glm::vec3 up{0.0F, 1.0F, 0.0F};

  // Side: a bottom and a top vertex per direction. Neighbouring strips share
  // them, and their normals point straight out, so the shading looks round.
  for (const glm::vec3 &direction : around) {
    mesh.vertices.push_back({direction * radius - up * halfHeight, direction});
    mesh.vertices.push_back({direction * radius + up * halfHeight, direction});
  }
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint32_t next =
        (i + 1) % count; // the last strip meets the first
    const std::uint32_t bottom = 2 * i;
    const std::uint32_t top = bottom + 1;
    const std::uint32_t nextBottom = 2 * next;
    const std::uint32_t nextTop = nextBottom + 1;
    mesh.indices.insert(mesh.indices.end(),
                        {bottom, top, nextTop, bottom, nextTop, nextBottom});
  }

  // Caps: their own vertices, because their normals point along Y. Each is a
  // fan of triangles around a centre vertex.
  for (const float side : {1.0F, -1.0F}) {
    const glm::vec3 normal = up * side;
    const auto centre = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({normal * halfHeight, normal});
    for (const glm::vec3 &direction : around) {
      mesh.vertices.push_back(
          {direction * radius + normal * halfHeight, normal});
    }
    for (std::uint32_t i = 0; i < count; ++i) {
      const std::uint32_t current = centre + 1 + i;
      const std::uint32_t next = centre + 1 + (i + 1) % count;
      // Seen from outside, the bottom turns the other way round.
      if (side > 0.0F) {
        mesh.indices.insert(mesh.indices.end(), {centre, next, current});
      } else {
        mesh.indices.insert(mesh.indices.end(), {centre, current, next});
      }
    }
  }
  return mesh;
}

MeshData makeSphere(int segments, int rings) {
  constexpr float radius = 0.5F;
  const auto slices = static_cast<std::uint32_t>(std::max(segments, 3));
  const auto bands = static_cast<std::uint32_t>(std::max(rings, 2));

  // A grid of (bands + 1) x (slices + 1) vertices, like lines of latitude
  // and longitude. The last slice repeats the first (same place, same
  // normal) so the grid needs no wrap-around; the poles repeat too, one per
  // slice, which keeps the indexing a plain grid.
  MeshData mesh;
  for (std::uint32_t band = 0; band <= bands; ++band) {
    // From the north pole (0) to the south pole (pi).
    const float polar =
        glm::pi<float>() * static_cast<float>(band) / static_cast<float>(bands);
    for (std::uint32_t slice = 0; slice <= slices; ++slice) {
      const float around = glm::two_pi<float>() * static_cast<float>(slice) /
                           static_cast<float>(slices);
      const glm::vec3 direction{std::sin(polar) * std::cos(around),
                                std::cos(polar),
                                std::sin(polar) * std::sin(around)};
      mesh.vertices.push_back({direction * radius, direction});
    }
  }
  const std::uint32_t row = slices + 1;
  for (std::uint32_t band = 0; band < bands; ++band) {
    for (std::uint32_t slice = 0; slice < slices; ++slice) {
      const std::uint32_t upper = band * row + slice;
      const std::uint32_t lower = upper + row;
      // Two triangles per patch; at the poles one of them has no area
      // (two corners are the same point) and is skipped.
      if (band != 0) {
        mesh.indices.insert(mesh.indices.end(), {upper, upper + 1, lower});
      }
      if (band != bands - 1) {
        mesh.indices.insert(mesh.indices.end(), {upper + 1, lower + 1, lower});
      }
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
