#pragma once

#include "rubblesim/rendering/Camera.h"
#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/rendering/Mesh.h"
#include "rubblesim/rendering/Shader.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace rubblesim {

// Owns the shaders and meshes, and draws lists of objects. It only reads what
// it is given: it never changes the scene. Must be destroyed while the OpenGL
// context still exists.
class Renderer {
public:
  // Loads the shaders and uploads the meshes. Needs a current OpenGL context.
  // Returns nothing if a shader fails to load.
  static std::optional<Renderer> create(const std::filesystem::path &shaderDir);

  // Clears the current framebuffer, whose size is in pixels, and draws the
  // objects and the floor grid.
  void draw(const std::vector<DrawItem> &items, const Camera &camera,
            int framebufferWidth, int framebufferHeight) const;

private:
  Renderer(Shader newLitShader, Shader newLineShader);

  const Mesh &meshFor(Shape shape) const;

  Shader litShader;
  Shader lineShader;
  Mesh box;
  Mesh cylinder;
  Mesh sphere;
  Mesh floorGrid;
};

} // namespace rubblesim
