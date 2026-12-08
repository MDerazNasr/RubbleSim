#pragma once

#include "rubblesim/rendering/Camera.h"
#include "rubblesim/rendering/DebugLineBuffer.h"
#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/rendering/Mesh.h"
#include "rubblesim/rendering/Shader.h"
#include "rubblesim/rendering/Texture.h"

#include <glm/vec2.hpp>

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
  // The pixel look (P7.9): draw the scene `height` rows tall and scale it
  // up to the window with each pixel a crisp square; 0 turns it off.
  void setPixelHeight(int height) { pixelHeight = height; }
  // The floor grid (a drawing aid): on unless a sensor is drawing (P9.1).
  void setShowGrid(bool on) { showGrid = on; }
  int pixelLook() const { return pixelHeight; }
  // How many draw calls the last draw() made (P8.2): one per mesh part, the
  // floor grid and each non-empty debug line layer.
  std::size_t lastDrawCalls() const { return drawCalls; }

  // The object-ID pass (P9.4): into the bound framebuffer, which must have
  // an unsigned-integer colour buffer, writes each pixel's DrawItem maskId
  // (0 where nothing is drawn). Pictures on walls are left out.
  void drawIds(const std::vector<DrawItem> &items, const Camera &camera,
               int width, int height);

  void draw(const std::vector<DrawItem> &items, const DebugLines &lines,
            const Camera &camera, int framebufferWidth, int framebufferHeight);

private:
  Renderer(Shader newLitShader, Shader newLineShader, Shader newDebugShader,
           Shader newIdShader, std::filesystem::path assetDir);

  const Mesh &meshFor(Shape shape) const;
  // Everything draw() draws, into whatever framebuffer is bound, at this
  // size.
  void drawScene(const std::vector<DrawItem> &items, const DebugLines &lines,
                 const Camera &camera, int width, int height);
  // The small offscreen picture for the pixel look, made (again) when its
  // size changes.
  void ensureLowResolution(glm::ivec2 size);
  // The GPU texture for a DrawItem's name, loading it the first time; null
  // if it can't be loaded (said once on stderr, then drawn untextured).
  const Texture *textureFor(const std::string &name, bool repeat);

  Shader litShader;
  Shader lineShader;
  Shader debugShader;
  Shader idShader; // the object-ID pass (P9.4)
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
  int pixelHeight = 0;
  std::size_t drawCalls = 0;
  bool showGrid = true;
  unsigned int instanceBuffer = 0; // per-copy data for instanced draws
  // The pixel look's offscreen framebuffer: a colour texture and a depth
  // buffer, at lowSize.
  unsigned int lowFramebuffer = 0;
  unsigned int lowColour = 0;
  unsigned int lowDepth = 0;
  glm::ivec2 lowSize{0, 0};

  // Loaded textures by name; an empty optional remembers a failed load.
  std::map<std::string, std::optional<Texture>> textures;

public:
  // It owns OpenGL objects: moved, never copied; freed while the context
  // still exists.
  ~Renderer();
  Renderer(Renderer &&other) noexcept;
  Renderer &operator=(Renderer &&) = delete;
  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;
};

} // namespace rubblesim
