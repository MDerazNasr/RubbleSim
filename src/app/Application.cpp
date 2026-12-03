#include "rubblesim/Application.h"
#include "rubblesim/Version.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <chrono>
#include <iostream>

namespace rubblesim {

Application::Application()
    : isRunning(true), window(nullptr), frameCount(0), totalTimeSeconds(0.0),
      previousFrameTime(std::chrono::steady_clock::now()) {}

int Application::run() {
  if (!startup()) {
    return 1;
  }

  while (isRunning) {
    tick();
  }

  shutdown();
  return 0;
}

bool Application::startup() {
  if (glfwInit() == GLFW_FALSE) {
    std::cerr << "Failed to initialize GLFW\n";
    return false;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

  window = glfwCreateWindow(1280, 720, "RubbleSim", nullptr, nullptr);

  if (window == nullptr) {
    std::cerr << "Failed to create GLFW window\n";
    glfwTerminate();
    return false;
  }

  glfwMakeContextCurrent(window);

  const int gladVersion = gladLoadGL(glfwGetProcAddress);

  if (gladVersion == 0) {
    std::cerr << "Failed to load OpenGL\n";
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  if (!createTriangleResources()) {
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  std::cout << "Loaded OpenGL " << GLAD_VERSION_MAJOR(gladVersion) << "."
            << GLAD_VERSION_MINOR(gladVersion) << "\n";

  glfwSwapInterval(1);
  std::cout << "RubbleSim " << versionString() << " started\n";
  return true;
}

bool Application::createTriangleResources() {
  // RUBBLESIM_SHADER_DIR is the absolute path of the shaders/ folder, set in
  // CMakeLists.txt, so the app finds its shaders from any working directory.
  const std::filesystem::path shaderDir = RUBBLESIM_SHADER_DIR;
  shader =
      Shader::fromFiles(shaderDir / "basic.vert", shaderDir / "basic.frag");
  if (!shader) {
    return false;
  }

  // One triangle facing the camera (+Z), indices naming its three corners.
  const MeshData triangleData{{{{0.0F, 0.6F, 0.0F}, {0.0F, 0.0F, 1.0F}},
                               {{-0.6F, -0.6F, 0.0F}, {0.0F, 0.0F, 1.0F}},
                               {{0.6F, -0.6F, 0.0F}, {0.0F, 0.0F, 1.0F}}},
                              {0, 1, 2}};
  triangle.emplace(triangleData);

  return true;
}

void Application::destroyTriangleResources() {
  // Delete GPU objects while the OpenGL context still exists.
  triangle.reset();
  shader.reset();
}

void Application::tick() {
  const auto currentFrameTime = std::chrono::steady_clock::now();
  const std::chrono::duration<double> frameDelta =
      currentFrameTime - previousFrameTime;

  previousFrameTime = currentFrameTime;
  const double deltaTimeSeconds = frameDelta.count();

  glfwPollEvents();

  if (glfwWindowShouldClose(window) == GLFW_TRUE) {
    isRunning = false;
  }

  update(deltaTimeSeconds);
  render();
}

void Application::shutdown() {
  destroyTriangleResources();

  glfwDestroyWindow(window);
  window = nullptr;
  glfwTerminate();

  std::cout << "RubbleSim shutting down\n";
}

void Application::update(double deltaTimeSeconds) {
  totalTimeSeconds = totalTimeSeconds + deltaTimeSeconds;
  frameCount = frameCount + 1;
}

void Application::render() {
  int framebufferWidth = 0;
  int framebufferHeight = 0;
  glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);

  glViewport(0, 0, framebufferWidth, framebufferHeight);
  glClearColor(0.08F, 0.10F, 0.12F, 1.0F);
  glClear(GL_COLOR_BUFFER_BIT);

  shader->use();
  triangle->draw();

  glfwSwapBuffers(window);
}

} // namespace rubblesim
