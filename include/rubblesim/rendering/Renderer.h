#pragma once

#include "rubblesim/rendering/Camera.h"
#include "rubblesim/rendering/DebugLineBuffer.h"
#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/rendering/Mesh.h"
#include "rubblesim/rendering/Shader.h"
#include "rubblesim/rendering/Texture.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace rubblesim {

// Owns the shaders and meshes, and draws lists of objects. It only reads what
// it is given: it never changes the scene. Must be destroyed while the OpenGL
// context still exists.
class Renderer {
public:
  // Loads the shaders and uploads the meshes. Needs a current OpenGL context.
  // Returns nothing if a shader fails to load.
  // Textures are read from assetDir when first drawn.
  static std::optional<Renderer> create(const std::filesystem::path &shaderDir,
                                        std::filesystem::path assetDir = {});

  // Clears the current framebuffer, whose size is in pixels, and draws the
  // objects, the floor grid and the debug lines. Not const: the debug lines
  // are uploaded into a GPU buffer the renderer owns.
  void draw(const std::vector<DrawItem> &items, const DebugLines &lines,
            const Camera &camera, int framebufferWidth, int framebufferHeight);

private:
  Renderer(Shader newLitShader, Shader newLineShader, Shader newDebugShader,
           std::filesystem::path assetDir);

  const Mesh &meshFor(Shape shape) const;
  // The GPU texture for a DrawItem's name, loading it the first time; null
  // if it can't be loaded (said once on stderr, then drawn untextured).
  const Texture *textureFor(const std::string &name, bool repeat);

  Shader litShader;
  Shader lineShader;
  Shader debugShader;
  Mesh box;
  Mesh cylinder;
  Mesh sphere;
  Mesh floorGrid;
  Mesh quad;                     // flat pictures (P7.6)
  DebugLineBuffer debugLines;    // DebugLayer::Scene
  DebugLineBuffer debugLinesTop; // DebugLayer::OnTop
  std::filesystem::path assets;
  // Bound when an object has no texture: the shader ignores it then, but
  // some drivers warn when a sampler has nothing usable bound.
  Texture plainWhite;
  // Loaded textures by name; an empty optional remembers a failed load.
  std::map<std::string, std::optional<Texture>> textures;
};

} // namespace rubblesim
