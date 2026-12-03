#include "rubblesim/Application.h"
#include "rubblesim/Version.h"
#include "rubblesim/rendering/PrimitiveFactory.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

// Saves RGB pixels as a binary PPM: a short text header, then the raw bytes.
// OpenGL's first row is the bottom of the picture and PPM's is the top, so the
// rows are written in reverse.
bool writePpm(const std::filesystem::path &path, int width, int height,
              const std::vector<char> &pixels) {
  std::ofstream file(path, std::ios::binary);
  file << "P6\n" << width << " " << height << "\n255\n";
  const std::streamsize rowBytes = static_cast<std::streamsize>(width) * 3;
  for (int row = height - 1; row >= 0; --row) {
    file.write(pixels.data() + row * rowBytes, rowBytes);
  }
  file.close();
  return !file.fail();
}

} // namespace

namespace rubblesim {

Application::Application()
    : isRunning(true), window(nullptr), frameCount(0), totalTimeSeconds(0.0),
      previousFrameTime(std::chrono::steady_clock::now()) {
  camera.target = {0.0F, 0.5F, 0.0F}; // the middle of the cube on the floor
}

void Application::setView(float yawRadians, float pitchRadians,
                          float distance) {
  camera.yawRadians = yawRadians;
  camera.pitchRadians = pitchRadians;
  camera.distance = distance;
}

int Application::run() {
  if (!startup(true)) {
    return 1;
  }

  while (isRunning) {
    tick();
  }

  shutdown();
  return 0;
}

int Application::saveScreenshot(const std::filesystem::path &path) {
  if (!startup(false)) {
    return 1;
  }

  constexpr int width = 1280;
  constexpr int height = 720;

  // Draw into our own offscreen buffers. A hidden window's own buffer is not
  // reliable: its pixels are undefined and its size can be wrong.
  unsigned int framebuffer = 0;
  unsigned int colorBuffer = 0;
  unsigned int depthBuffer = 0;
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

  glGenRenderbuffers(1, &colorBuffer);
  glBindRenderbuffer(GL_RENDERBUFFER, colorBuffer);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                            GL_RENDERBUFFER, colorBuffer);

  glGenRenderbuffers(1, &depthBuffer);
  glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, depthBuffer);

  // An incomplete framebuffer makes the draw calls fail, which glGetError
  // reports below.
  render(width, height);

  std::vector<char> pixels(static_cast<std::size_t>(width) * height * 3);
  // Rows are tightly packed, not padded to a multiple of 4 bytes.
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

  const GLenum error = glGetError();
  if (error != GL_NO_ERROR) {
    std::cerr << "OpenGL error while drawing: " << error << "\n";
  }
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteRenderbuffers(1, &colorBuffer);
  glDeleteRenderbuffers(1, &depthBuffer);

  const bool saved = writePpm(path, width, height, pixels);
  if (!saved) {
    std::cerr << "Cannot write screenshot: " << path << "\n";
  }

  shutdown();
  return error == GL_NO_ERROR && saved ? 0 : 1;
}

bool Application::startup(bool showWindow) {
  if (!showWindow) {
    // macOS: stay a background process, with no Dock icon and no focus change.
    glfwInitHint(GLFW_COCOA_MENUBAR, GLFW_FALSE);
  }

  if (glfwInit() == GLFW_FALSE) {
    std::cerr << "Failed to initialize GLFW\n";
    return false;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

  if (!showWindow) {
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  }

  window = glfwCreateWindow(1280, 720, "RubbleSim", nullptr, nullptr);

  if (window == nullptr) {
    std::cerr << "Failed to create GLFW window\n";
    glfwTerminate();
    return false;
  }

  glfwMakeContextCurrent(window);
  input.attach(window);

  const int gladVersion = gladLoadGL(glfwGetProcAddress);

  if (gladVersion == 0) {
    std::cerr << "Failed to load OpenGL\n";
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  if (!createSceneResources()) {
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  std::cout << "Loaded OpenGL " << GLAD_VERSION_MAJOR(gladVersion) << "."
            << GLAD_VERSION_MINOR(gladVersion) << "\n";

  glfwSwapInterval(1);

  // Keep the nearest surface at each pixel, whatever order things are drawn in.
  glEnable(GL_DEPTH_TEST);

  std::cout << "RubbleSim " << versionString() << " started\n";
  return true;
}

bool Application::createSceneResources() {
  // RUBBLESIM_SHADER_DIR is the absolute path of the shaders/ folder, set in
  // CMakeLists.txt, so the app finds its shaders from any working directory.
  const std::filesystem::path shaderDir = RUBBLESIM_SHADER_DIR;
  shader =
      Shader::fromFiles(shaderDir / "basic.vert", shaderDir / "basic.frag");
  lineShader =
      Shader::fromFiles(shaderDir / "line.vert", shaderDir / "line.frag");
  if (!shader || !lineShader) {
    // One may have loaded: delete it while the OpenGL context still exists.
    destroySceneResources();
    return false;
  }

  cube.emplace(makeBox());
  cylinder.emplace(makeCylinder(32));
  floorGrid.emplace(makeFloorGrid(10));

  // Centred half a metre up, so the 1 m cube rests on the floor.
  cubeTransform.position = {0.0F, 0.5F, 0.0F};

  // The same mesh, stretched and turned into a plank.
  plankTransform.position = {-1.3F, 0.45F, 0.9F};
  plankTransform.rotationRadians = {0.0F, 0.5F, 0.4F};
  plankTransform.scale = {1.6F, 0.2F, 0.5F};

  // Cylinders stand along Y, so a quarter turn about X lays the pipe down.
  pipeTransform.position = {-2.6F, 0.2F, -1.0F};
  pipeTransform.rotationRadians = {glm::half_pi<float>(), 0.6F, 0.0F};
  pipeTransform.scale = {0.4F, 1.8F, 0.4F};

  drumTransform.position = {1.3F, 0.4F, -2.3F};
  drumTransform.scale = {0.6F, 0.8F, 0.6F};

  return true;
}

void Application::destroySceneResources() {
  // Delete GPU objects while the OpenGL context still exists.
  floorGrid.reset();
  cylinder.reset();
  cube.reset();
  lineShader.reset();
  shader.reset();
}

void Application::tick() {
  const auto currentFrameTime = std::chrono::steady_clock::now();
  const std::chrono::duration<double> frameDelta =
      currentFrameTime - previousFrameTime;

  previousFrameTime = currentFrameTime;
  const double deltaTimeSeconds = frameDelta.count();

  glfwPollEvents();
  input.update();

  if (glfwWindowShouldClose(window) == GLFW_TRUE) {
    isRunning = false;
  }

  updateCamera();
  update(deltaTimeSeconds);
  int framebufferWidth = 0;
  int framebufferHeight = 0;
  glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
  render(framebufferWidth, framebufferHeight);
  glfwSwapBuffers(window);
}

void Application::shutdown() {
  destroySceneResources();

  glfwDestroyWindow(window);
  window = nullptr;
  glfwTerminate();

  std::cout << "RubbleSim shutting down\n";
}

void Application::updateCamera() {
  if (input.isPanning()) {
    // Mouse movement is in screen units, so this needs the window size, not the
    // framebuffer size.
    int windowWidth = 0;
    int windowHeight = 0;
    glfwGetWindowSize(window, &windowWidth, &windowHeight);
    camera.pan(input.mouseDelta(), windowHeight);
  } else if (input.isOrbiting()) {
    camera.orbit(input.mouseDelta());
  }
  camera.zoom(input.scrollSteps());
}

void Application::update(double deltaTimeSeconds) {
  totalTimeSeconds = totalTimeSeconds + deltaTimeSeconds;
  frameCount = frameCount + 1;
}

void Application::render(int framebufferWidth, int framebufferHeight) {
  glViewport(0, 0, framebufferWidth, framebufferHeight);
  glClearColor(0.08F, 0.10F, 0.12F, 1.0F);
  // Depths from the last frame would hide this one, so clear both.
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const Camera view = camera.toCamera();
  shader->use();
  shader->setMat4("view", viewMatrix(view));
  shader->setMat4("projection",
                  projectionMatrix(view, framebufferWidth, framebufferHeight));
  shader->setVec3("directionToLight",
                  glm::normalize(glm::vec3(0.4F, 1.0F, 0.6F)));

  drawMesh(*cube, cubeTransform, {0.85F, 0.45F, 0.20F});
  drawMesh(*cube, plankTransform, {0.35F, 0.55F, 0.75F});
  drawMesh(*cylinder, pipeTransform, {0.55F, 0.60F, 0.62F});
  drawMesh(*cylinder, drumTransform, {0.75F, 0.25F, 0.22F});

  lineShader->use();
  lineShader->setMat4("view", viewMatrix(view));
  lineShader->setMat4("projection", projectionMatrix(view, framebufferWidth,
                                                     framebufferHeight));
  lineShader->setVec3("lineColor", {0.30F, 0.34F, 0.38F});
  floorGrid->drawLines();
}

void Application::drawMesh(const Mesh &mesh, const Transform &transform,
                           const glm::vec3 &color) {
  const glm::mat4 model = modelMatrix(transform);
  shader->setMat4("model", model);
  shader->setMat3("normalMatrix", normalMatrix(model));
  shader->setVec3("objectColor", color);
  mesh.draw();
}

} // namespace rubblesim
