#include "rubblesim/rendering/Mesh.h"

#include "rubblesim/rendering/Batching.h"

#include <glad/gl.h>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace rubblesim {

// The GPU reads Vertex as raw bytes, so its layout must be plain: no hidden
// members, fields in declaration order.
static_assert(std::is_standard_layout_v<Vertex>);

Mesh::Mesh(const MeshData &data)
    : indexCount(static_cast<int>(data.indices.size())) {
  glGenVertexArrays(1, &vertexArray);
  glGenBuffers(1, &vertexBuffer);
  glGenBuffers(1, &indexBuffer);

  // While this VAO is bound it records the buffer and attribute setup below.
  glBindVertexArray(vertexArray);

  glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(data.vertices.size() * sizeof(Vertex)),
               data.vertices.data(), GL_STATIC_DRAW);

  // The index buffer binding is stored in the VAO itself.
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
  glBufferData(
      GL_ELEMENT_ARRAY_BUFFER,
      static_cast<GLsizeiptr>(data.indices.size() * sizeof(std::uint32_t)),
      data.indices.data(), GL_STATIC_DRAW);

  // Attribute 0 = position, attribute 1 = normal, 2 = uv; matches
  // layout(location = N) in the vertex shader.
  glVertexAttribPointer(
      0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void *>(offsetof(Vertex, position))); // NOLINT
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(
      1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void *>(offsetof(Vertex, normal))); // NOLINT
  glEnableVertexAttribArray(1);
  // Attribute 2 = texture coordinates (P7.2).
  glVertexAttribPointer(
      2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void *>(offsetof(Vertex, uv))); // NOLINT
  glEnableVertexAttribArray(2);

  // Unbind the VAO first, so unbinding the array buffer is not recorded in it.
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

Mesh::~Mesh() { release(); }

void Mesh::useInstances(unsigned int buffer) {
  glBindVertexArray(vertexArray);
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  const auto stride = static_cast<GLsizei>(sizeof(InstanceData));
  const auto at = [](std::size_t offset) {
    return reinterpret_cast<void *>(offset); // NOLINT
  };
  // A mat4 attribute takes four locations, one per column (3 to 6); the
  // normal matrix's three columns take 7 to 9; the colour 10.
  for (GLuint column = 0; column < 4; ++column) {
    glVertexAttribPointer(
        3 + column, 4, GL_FLOAT, GL_FALSE, stride,
        at(offsetof(InstanceData, model) + column * 4 * sizeof(float)));
  }
  for (GLuint column = 0; column < 3; ++column) {
    glVertexAttribPointer(
        7 + column, 3, GL_FLOAT, GL_FALSE, stride,
        at(offsetof(InstanceData, normalMatrix) + column * 3 * sizeof(float)));
  }
  glVertexAttribPointer(10, 3, GL_FLOAT, GL_FALSE, stride,
                        at(offsetof(InstanceData, color)));
  // The object id (P9.4): an integer attribute, so the I in IPointer; a
  // plain pointer would convert it to a float on the way.
  glVertexAttribIPointer(11, 1, GL_UNSIGNED_INT, stride,
                         at(offsetof(InstanceData, maskId)));
  for (GLuint location = 3; location <= 11; ++location) {
    glEnableVertexAttribArray(location);
    // 1: advance once per copy, not once per vertex.
    glVertexAttribDivisor(location, 1);
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Mesh::drawInstanced(int count) const {
  glBindVertexArray(vertexArray);
  glDrawElementsInstanced(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr,
                          count);
}

Mesh::Mesh(Mesh &&other) noexcept
    : vertexArray(std::exchange(other.vertexArray, 0)),
      vertexBuffer(std::exchange(other.vertexBuffer, 0)),
      indexBuffer(std::exchange(other.indexBuffer, 0)),
      indexCount(std::exchange(other.indexCount, 0)) {}

Mesh &Mesh::operator=(Mesh &&other) noexcept {
  if (this != &other) {
    release();
    vertexArray = std::exchange(other.vertexArray, 0);
    vertexBuffer = std::exchange(other.vertexBuffer, 0);
    indexBuffer = std::exchange(other.indexBuffer, 0);
    indexCount = std::exchange(other.indexCount, 0);
  }
  return *this;
}

void Mesh::draw() const {
  glBindVertexArray(vertexArray);
  glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

void Mesh::drawLines() const {
  glBindVertexArray(vertexArray);
  glDrawElements(GL_LINES, indexCount, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

void Mesh::release() {
  // Deleting object 0 is ignored, so a moved-from Mesh releases nothing.
  glDeleteBuffers(1, &indexBuffer);
  glDeleteBuffers(1, &vertexBuffer);
  glDeleteVertexArrays(1, &vertexArray);
  vertexArray = vertexBuffer = indexBuffer = 0;
  indexCount = 0;
}

} // namespace rubblesim
