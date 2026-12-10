#include "rubblesim/rendering/Renderer.h"

#include "rubblesim/rendering/Batching.h"
#include "rubblesim/rendering/DrawParts.h"
#include "rubblesim/rendering/PixelLook.h"
#include "rubblesim/rendering/PrimitiveFactory.h"

#include <glad/gl.h>
#include <glm/geometric.hpp>

#include <iostream>
#include <utility>

namespace rubblesim {

std::optional<Renderer> Renderer::create(const std::filesystem::path &shaderDir,
                                         std::filesystem::path assetDir) {
  std::optional<Shader> lit =
      Shader::fromFiles(shaderDir / "basic.vert", shaderDir / "basic.frag");
  std::optional<Shader> line =
      Shader::fromFiles(shaderDir / "line.vert", shaderDir / "line.frag");
  std::optional<Shader> debug = Shader::fromFiles(
      shaderDir / "debug_line.vert", shaderDir / "debug_line.frag");
  std::optional<Shader> id =
      Shader::fromFiles(shaderDir / "id.vert", shaderDir / "id.frag");
  if (!lit || !line || !debug || !id) {
    // If one loaded, its destructor deletes it here, with the context alive.
    return std::nullopt;
  }
  return Renderer(std::move(*lit), std::move(*line), std::move(*debug),
                  std::move(*id), std::move(assetDir));
}

Renderer::Renderer(Shader newLitShader, Shader newLineShader,
                   Shader newDebugShader, Shader newIdShader,
                   std::filesystem::path assetDir)
    : litShader(std::move(newLitShader)), lineShader(std::move(newLineShader)),
      debugShader(std::move(newDebugShader)), idShader(std::move(newIdShader)),
      box(makeBox()), cylinder(makeCylinder(32)), sphere(makeSphere(32, 16)),
      floorGrid(makeFloorGrid(5)), quad(makeQuad()),
      assets(std::move(assetDir)),
      plainWhite(Image(1, 1, {255, 255, 255, 255})) {
  // One buffer for every batch's instance data, refilled per batch (P8.6).
  glGenBuffers(1, &instanceBuffer);
  box.useInstances(instanceBuffer);
  cylinder.useInstances(instanceBuffer);
  sphere.useInstances(instanceBuffer);
}

const Texture *Renderer::textureFor(const std::string &name, bool repeat) {
  // A repeating and a clamped copy are different GPU textures.
  const std::string key = repeat ? name + "#repeat" : name;
  auto found = textures.find(key);
  if (found == textures.end()) {
    std::optional<Texture> loaded;
    try {
      // "checker": a built-in test pattern (white and red-brown squares),
      // so textures can be tested without any files.
      loaded.emplace(
          name == "checker"
              ? makeChecker(64, 8, {235, 235, 235, 255}, {170, 60, 40, 255})
              : loadImage(assets / name),
          repeat);
    } catch (const ImageError &error) {
      std::cerr << "warning: " << error.what() << "; drawn without it\n";
    }
    found = textures.emplace(key, std::move(loaded)).first;
  }
  return found->second ? &*found->second : nullptr;
}

Renderer::~Renderer() {
  if (instanceBuffer != 0) {
    glDeleteBuffers(1, &instanceBuffer);
  }
  if (lowFramebuffer != 0) {
    glDeleteFramebuffers(1, &lowFramebuffer);
    glDeleteTextures(1, &lowColour);
    glDeleteRenderbuffers(1, &lowDepth);
  }
}

Renderer::Renderer(Renderer &&other) noexcept
    : litShader(std::move(other.litShader)),
      lineShader(std::move(other.lineShader)),
      debugShader(std::move(other.debugShader)),
      idShader(std::move(other.idShader)), box(std::move(other.box)),
      cylinder(std::move(other.cylinder)), sphere(std::move(other.sphere)),
      floorGrid(std::move(other.floorGrid)), quad(std::move(other.quad)),
      debugLines(std::move(other.debugLines)),
      debugLinesTop(std::move(other.debugLinesTop)),
      assets(std::move(other.assets)), plainWhite(std::move(other.plainWhite)),
      pixelHeight(other.pixelHeight), drawCalls(other.drawCalls),
      showGrid(other.showGrid),
      instanceBuffer(std::exchange(other.instanceBuffer, 0)),
      lowFramebuffer(std::exchange(other.lowFramebuffer, 0)),
      lowColour(std::exchange(other.lowColour, 0)),
      lowDepth(std::exchange(other.lowDepth, 0)), lowSize(other.lowSize),
      textures(std::move(other.textures)) {}

void Renderer::ensureLowResolution(glm::ivec2 size) {
  if (lowFramebuffer != 0 && size == lowSize) {
    return;
  }
  if (lowFramebuffer == 0) {
    glGenFramebuffers(1, &lowFramebuffer);
    glGenTextures(1, &lowColour);
    glGenRenderbuffers(1, &lowDepth);
  }
  lowSize = size;
  glBindFramebuffer(GL_FRAMEBUFFER, lowFramebuffer);
  glBindTexture(GL_TEXTURE_2D, lowColour);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         lowColour, 0);
  glBindRenderbuffer(GL_RENDERBUFFER, lowDepth);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, size.x, size.y);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, lowDepth);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::draw(const std::vector<DrawItem> &items, const DebugLines &lines,
                    const Camera &camera, int framebufferWidth,
                    int framebufferHeight) {
  drawCalls = 0;
  const glm::ivec2 low =
      pixelResolution(framebufferWidth, framebufferHeight, pixelHeight);
  if (low == glm::ivec2(framebufferWidth, framebufferHeight)) {
    drawScene(items, lines, camera, framebufferWidth, framebufferHeight);
    return;
  }
  // The pixel look: draw small into our own framebuffer, then copy it to
  // whatever was bound (the window, or a screenshot's) scaled up with
  // nearest filtering, so each small pixel becomes a crisp block.
  GLint target = 0;
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);
  ensureLowResolution(low);
  glBindFramebuffer(GL_FRAMEBUFFER, lowFramebuffer);
  drawScene(items, lines, camera, low.x, low.y);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, lowFramebuffer);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(target));
  glBlitFramebuffer(0, 0, low.x, low.y, 0, 0, framebufferWidth,
                    framebufferHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(target));
  // What's drawn next (the panel) is drawn at full size.
  glViewport(0, 0, framebufferWidth, framebufferHeight);
}

void Renderer::drawIds(const std::vector<DrawItem> &items, const Camera &camera,
                       int width, int height) {
  glViewport(0, 0, width, height);
  glEnable(GL_DEPTH_TEST);
  // An integer buffer is cleared with an integer: 0, nothing there.
  const GLuint none[4] = {0, 0, 0, 0};
  glClearBufferuiv(GL_COLOR, 0, none);
  glClear(GL_DEPTH_BUFFER_BIT);
  idShader.use();
  idShader.setMat4("view", viewMatrix(camera));
  idShader.setMat4("projection", projectionMatrix(camera, width, height));
  idShader.setInt("albedo", 0);
  // The same batches and instance data as the colour pass, so the mask
  // lines up with the picture exactly.
  for (const DrawBatch &batch : batchItems(items).batches) {
    const Texture *texture =
        batch.texture.empty()
            ? nullptr
            : textureFor(batch.texture, batch.tileMetres > 0.0F);
    // Cut-out holes only for textures laid out on the shape (tiled floors
    // and walls are solid).
    idShader.setInt("cutout",
                    texture != nullptr && batch.tileMetres <= 0.0F ? 1 : 0);
    (texture != nullptr ? *texture : plainWhite).bind();
    glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(batch.instances.size() * sizeof(InstanceData)),
        batch.instances.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    meshFor(batch.mesh).drawInstanced(static_cast<int>(batch.instances.size()));
  }
}

void Renderer::drawScene(const std::vector<DrawItem> &items,
                         const DebugLines &lines, const Camera &camera,
                         int framebufferWidth, int framebufferHeight) {
  glViewport(0, 0, framebufferWidth, framebufferHeight);
  // Keep the nearest surface at each pixel, whatever order things are drawn in.
  glEnable(GL_DEPTH_TEST);
  glClearColor(0.08F, 0.10F, 0.12F, 1.0F);
  // Depths from the last frame would hide this one, so clear both.
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const glm::mat4 view = viewMatrix(camera);
  const glm::mat4 projection =
      projectionMatrix(camera, framebufferWidth, framebufferHeight);

  litShader.use();
  litShader.setMat4("view", view);
  litShader.setMat4("projection", projection);
  litShader.setVec3("directionToLight",
                    glm::normalize(glm::vec3(0.4F, 1.0F, 0.6F)));
  litShader.setInt("albedo", 0); // texture unit 0
  // Shapes (P8.6): one instanced draw call per batch of the same mesh,
  // texture and tiling, with each copy's matrices and colour read from the
  // instance buffer, instead of one call (and five uniform changes) per
  // object.
  const Batches batched = batchItems(items);
  litShader.setInt("instanced", 1);
  for (const DrawBatch &batch : batched.batches) {
    const Texture *texture =
        batch.texture.empty()
            ? nullptr
            : textureFor(batch.texture, batch.tileMetres > 0.0F);
    litShader.setInt("useTexture", texture != nullptr ? 1 : 0);
    litShader.setFloat("tileMetres", batch.tileMetres);
    (texture != nullptr ? *texture : plainWhite).bind();
    glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
    // Orphan and refill: a fresh buffer each time, so the GPU never waits
    // for the previous batch to finish reading it.
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(batch.instances.size() * sizeof(InstanceData)),
        batch.instances.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    meshFor(batch.mesh).drawInstanced(static_cast<int>(batch.instances.size()));
    ++drawCalls;
  }
  // Flat pictures (a few decals): one by one, with uniforms, as before.
  litShader.setInt("instanced", 0);
  for (const std::size_t index : batched.flat) {
    const DrawItem &item = items[index];
    litShader.setVec3("objectColor", item.color);
    const Texture *texture =
        item.texture.empty() ? nullptr
                             : textureFor(item.texture, item.tileMetres > 0.0F);
    litShader.setInt("useTexture", texture != nullptr ? 1 : 0);
    litShader.setFloat("tileMetres", item.tileMetres);
    (texture != nullptr ? *texture : plainWhite).bind();
    const glm::mat4 model = modelMatrix(item.transform);
    litShader.setMat4("model", model);
    litShader.setMat3("normalMatrix", normalMatrix(model));
    quad.draw();
    ++drawCalls;
  }

  if (showGrid) { // the floor grid is a drawing aid, not part of the scene
    lineShader.use();
    lineShader.setMat4("view", view);
    lineShader.setMat4("projection", projection);
    lineShader.setVec3("lineColor", {0.30F, 0.34F, 0.38F});
    floorGrid.drawLines();
    ++drawCalls;
  }

  // Debug lines last, with the depth test still on: they sit in the scene,
  // hidden where an object is in front of them, so it stays clear what is
  // inside, behind or in front of what.
  debugShader.use();
  debugShader.setMat4("view", view);
  debugShader.setMat4("projection", projection);
  debugLines.draw(lines.data(DebugLayer::Scene));
  drawCalls += lines.data(DebugLayer::Scene).empty() ? 0 : 1;
  // Then the layer seen through everything: no depth test.
  glDisable(GL_DEPTH_TEST);
  debugLinesTop.draw(lines.data(DebugLayer::OnTop));
  drawCalls += lines.data(DebugLayer::OnTop).empty() ? 0 : 1;
  glEnable(GL_DEPTH_TEST);
}

const Mesh &Renderer::meshFor(Shape shape) const {
  switch (shape) {
  case Shape::Box:
    return box;
  case Shape::Cylinder:
    return cylinder;
  case Shape::Sphere:
    return sphere;
  case Shape::Capsule: // drawParts splits capsules; never asked for
    return sphere;
  }
  return box; // unreachable; -Wall warns if a Shape is missing above
}

} // namespace rubblesim
