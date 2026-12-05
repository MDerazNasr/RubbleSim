#include "rubblesim/rendering/Renderer.h"

#include "rubblesim/rendering/DrawParts.h"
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
  if (!lit || !line || !debug) {
    // If one loaded, its destructor deletes it here, with the context alive.
    return std::nullopt;
  }
  return Renderer(std::move(*lit), std::move(*line), std::move(*debug),
                  std::move(assetDir));
}

Renderer::Renderer(Shader newLitShader, Shader newLineShader,
                   Shader newDebugShader, std::filesystem::path assetDir)
    : litShader(std::move(newLitShader)), lineShader(std::move(newLineShader)),
      debugShader(std::move(newDebugShader)), box(makeBox()),
      cylinder(makeCylinder(32)), sphere(makeSphere(32, 16)),
      floorGrid(makeFloorGrid(5)), quad(makeQuad()),
      assets(std::move(assetDir)),
      plainWhite(Image(1, 1, {255, 255, 255, 255})) {}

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

void Renderer::draw(const std::vector<DrawItem> &items, const DebugLines &lines,
                    const Camera &camera, int framebufferWidth,
                    int framebufferHeight) {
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
  for (const DrawItem &item : items) {
    litShader.setVec3("objectColor", item.color);
    const Texture *texture =
        item.texture.empty() ? nullptr
                             : textureFor(item.texture, item.tileMetres > 0.0F);
    litShader.setInt("useTexture", texture != nullptr ? 1 : 0);
    litShader.setFloat("tileMetres", item.tileMetres);
    (texture != nullptr ? *texture : plainWhite).bind();
    if (item.flat) {
      const glm::mat4 model = modelMatrix(item.transform);
      litShader.setMat4("model", model);
      litShader.setMat3("normalMatrix", normalMatrix(model));
      quad.draw();
      continue;
    }
    // The model matrix carries the rotation (P4.4), so turned and rolling
    // objects are drawn turned. A capsule is several pieces.
    for (const DrawPart &part : drawParts(item.shape, item.transform)) {
      const glm::mat4 model = modelMatrix(part.transform);
      litShader.setMat4("model", model);
      litShader.setMat3("normalMatrix", normalMatrix(model));
      meshFor(part.mesh).draw();
    }
  }

  lineShader.use();
  lineShader.setMat4("view", view);
  lineShader.setMat4("projection", projection);
  lineShader.setVec3("lineColor", {0.30F, 0.34F, 0.38F});
  floorGrid.drawLines();

  // Debug lines last, with the depth test still on: they sit in the scene,
  // hidden where an object is in front of them, so it stays clear what is
  // inside, behind or in front of what.
  debugShader.use();
  debugShader.setMat4("view", view);
  debugShader.setMat4("projection", projection);
  debugLines.draw(lines.data(DebugLayer::Scene));
  // Then the layer seen through everything: no depth test.
  glDisable(GL_DEPTH_TEST);
  debugLinesTop.draw(lines.data(DebugLayer::OnTop));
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
