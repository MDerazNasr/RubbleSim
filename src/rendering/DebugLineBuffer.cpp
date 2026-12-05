#include "rubblesim/rendering/DebugLineBuffer.h"

#include <glad/gl.h>

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace rubblesim {

static_assert(std::is_standard_layout_v<DebugVertex>);

DebugLineBuffer::DebugLineBuffer() {
  glGenVertexArrays(1, &vertexArray);
  glGenBuffers(1, &vertexBuffer);
  glBindVertexArray(vertexArray);
  glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  // Attribute 0 = position, 1 = colour; matches shaders/debug_line.vert.
  glVertexAttribPointer(
      0, 3, GL_FLOAT, GL_FALSE, sizeof(DebugVertex),
      reinterpret_cast<void *>(offsetof(DebugVertex, position))); // NOLINT
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(
      1, 3, GL_FLOAT, GL_FALSE, sizeof(DebugVertex),
      reinterpret_cast<void *>(offsetof(DebugVertex, color))); // NOLINT
  glEnableVertexAttribArray(1);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

DebugLineBuffer::~DebugLineBuffer() { release(); }

DebugLineBuffer::DebugLineBuffer(DebugLineBuffer &&other) noexcept
    : vertexArray(std::exchange(other.vertexArray, 0)),
      vertexBuffer(std::exchange(other.vertexBuffer, 0)),
      capacity(std::exchange(other.capacity, 0)) {}

DebugLineBuffer &DebugLineBuffer::operator=(DebugLineBuffer &&other) noexcept {
  if (this != &other) {
    release();
    vertexArray = std::exchange(other.vertexArray, 0);
    vertexBuffer = std::exchange(other.vertexBuffer, 0);
    capacity = std::exchange(other.capacity, 0);
  }
  return *this;
}

void DebugLineBuffer::draw(const DebugLines &lines) {
  const std::vector<DebugVertex> &vertices = lines.data();
  if (vertices.empty()) {
    return;
  }
  glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  if (vertices.size() > capacity) {
    // Too small: allocate a bigger buffer, at least double, so growing a
    // little each frame doesn't reallocate each frame.
    capacity = std::max(vertices.size(), 2 * capacity);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(capacity * sizeof(DebugVertex)),
                 nullptr, GL_DYNAMIC_DRAW);
  }
  // One upload of the whole frame's lines, then one draw call.
  glBufferSubData(
      GL_ARRAY_BUFFER, 0,
      static_cast<GLsizeiptr>(vertices.size() * sizeof(DebugVertex)),
      vertices.data());
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(vertexArray);
  glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices.size()));
  glBindVertexArray(0);
}

void DebugLineBuffer::release() {
  glDeleteBuffers(1, &vertexBuffer);
  glDeleteVertexArrays(1, &vertexArray);
  vertexBuffer = 0;
  vertexArray = 0;
}

} // namespace rubblesim
