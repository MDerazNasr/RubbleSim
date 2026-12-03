// tellt he compiler to include this file only once in each source file that
// uses it
#pragma once

// cpp time tools
#include <chrono>
#include <filesystem>
#include <optional>

#include "rubblesim/app/Input.h"
#include "rubblesim/rendering/Mesh.h"
#include "rubblesim/rendering/OrbitCamera.h"
#include "rubblesim/rendering/Shader.h"
#include "rubblesim/sim/Transform.h"

// c reates a named area for our code. this avoids name comflicys with outher
// libraries
// struct declares a structured type
// GLFWwindow is the type GLFW uses to represent a window
//
// Thwe delcration tells the compiler that tgihs tpe exists without exposing the
// entire GLFW header inside your header
// * makes window a pointer. A pointer stores the memory address of another
// object
struct GLFWwindow;

namespace rubblesim {
class Application {
public:
  Application();
  int run();

  // Where the camera starts, around its usual target.
  void setView(float yawRadians, float pitchRadians, float distance);

  // Draws one frame without showing a window, saves it as a PPM image and
  // returns the exit code (0 on success). For checking rendering automatically.
  int saveScreenshot(const std::filesystem::path &path);

private:
  // void = does not return value
  //
  // void means teh function returns no value
  // startup is the function name
  // () means the function recieve no arguments
  // These are declarations. They tell the compiler that these member functions
  // exist. Their actual code will be written in the source file
  bool startup(bool showWindow);
  void tick();
  void shutdown();

  // Draws a unit mesh with this transform and colour. The shader must be in
  // use.
  void drawMesh(const Mesh &mesh, const Transform &transform,
                const glm::vec3 &color);
  void updateCamera();
  void update(double deltaTimeSeconds);
  // Draws the scene into the current framebuffer, whose size is in pixels.
  void render(int framebufferWidth, int framebufferHeight);

  // stores whether the app should keep looping
  bool isRunning;
  GLFWwindow *window;
  int frameCount;
  double totalTimeSeconds;

  // steady_clock is a clock from the cpp library
  // time_point stores one moment in time
  // previousFrameTime stores when the prev grame started
  std::chrono::steady_clock::time_point previousFrameTime;

  // shaders
  //  unsigned means the integer cannot represnt negative values
  //  openGL represnsts resouces using numeric identifiers
  //
  bool createSceneResources();
  void destroySceneResources();
  // The linked GPU program. Empty until startup() loads it; reset before the
  // OpenGL context is destroyed.
  std::optional<Shader> shader;
  // The unit cube's geometry on the GPU. Same lifetime rules as shader.
  std::optional<Mesh> cube;

  std::optional<Mesh> cylinder;
  std::optional<Shader> lineShader;
  std::optional<Mesh> floorGrid;

  Input input;
  OrbitCamera camera;
  Transform cubeTransform;
  Transform plankTransform;
  Transform pipeTransform;
  Transform drumTransform;
};

} // namespace rubblesim
