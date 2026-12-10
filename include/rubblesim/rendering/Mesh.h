#pragma once

#include "rubblesim/rendering/MeshData.h"

namespace rubblesim {

// Geometry uploaded to the GPU: a vertex array object (the attribute layout), a
// vertex buffer and an index buffer. Like Shader, it owns its GPU objects,
// deletes them in its destructor, and can be moved but not copied.
class Mesh {
public:
  explicit Mesh(const MeshData &data);
  ~Mesh();

  Mesh(const Mesh &) = delete;
  Mesh &operator=(const Mesh &) = delete;

  Mesh(Mesh &&other) noexcept;
  Mesh &operator=(Mesh &&other) noexcept;

  // Draws all triangles. The caller binds the shader first.
  void draw() const;

  // Draws each pair of indices as a line, for data such as makeFloorGrid().
  void drawLines() const;

  // Instancing (P8.6): reads per-copy data (InstanceData, Batching.h) from
  // `buffer` as attributes 3 to 11, one element per copy. Call once; the
  // mesh's vertex array remembers it.
  void useInstances(unsigned int buffer);
  // Draws `count` copies in one call, each with its own instance data.
  void drawInstanced(int count) const;

private:
  void release();

  unsigned int vertexArray = 0;
  unsigned int vertexBuffer = 0;
  unsigned int indexBuffer = 0;
  int indexCount = 0;
};

} // namespace rubblesim
