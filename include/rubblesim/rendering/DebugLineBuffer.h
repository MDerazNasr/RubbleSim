#pragma once

#include "rubblesim/rendering/DebugLines.h"

#include <cstddef>

namespace rubblesim {

// The GPU side of DebugLines: one vertex buffer that is refilled every frame
// and drawn with a single draw call. It only grows (doubling), so after the
// first few frames no GPU memory is allocated. Owns its GPU objects like Mesh:
// movable, not copyable, needs a current OpenGL context.
class DebugLineBuffer {
public:
  DebugLineBuffer();
  ~DebugLineBuffer();

  DebugLineBuffer(const DebugLineBuffer &) = delete;
  DebugLineBuffer &operator=(const DebugLineBuffer &) = delete;
  DebugLineBuffer(DebugLineBuffer &&other) noexcept;
  DebugLineBuffer &operator=(DebugLineBuffer &&other) noexcept;

  // Uploads the vertices (pairs of line ends) and draws them. The caller
  // binds the shader first. Lines are 1 pixel wide: macOS's core profile
  // allows no other width.
  void draw(const std::vector<DebugVertex> &vertices);

private:
  void release();

  unsigned int vertexArray = 0;
  unsigned int vertexBuffer = 0;
  std::size_t capacity = 0; // vertices the buffer can hold
};

} // namespace rubblesim
