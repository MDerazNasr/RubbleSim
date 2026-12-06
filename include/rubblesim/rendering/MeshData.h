#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace rubblesim {

// One corner of a triangle as the GPU receives it.
struct Vertex {
  glm::vec3 position{0.0F, 0.0F, 0.0F};
  // The direction the surface faces at this corner, length 1. Used for
  // lighting.
  glm::vec3 normal{0.0F, 0.0F, 1.0F};
  // Where this corner is in the object's texture (P7.2): s across, t down,
  // 0 to 1, with (0, 0) the image's TOP-left pixel. See PrimitiveFactory.h
  // for how each shape lays its surface out in the picture.
  glm::vec2 uv{0.0F, 0.0F};
};

// Geometry on the CPU, before upload. Every three indices name the vertices of
// one triangle, so shared corners are stored once. This header has no OpenGL
// dependency, so shape generators and their tests live in rubblesim_core.
struct MeshData {
  std::vector<Vertex> vertices;
  std::vector<std::uint32_t> indices;
};

} // namespace rubblesim
