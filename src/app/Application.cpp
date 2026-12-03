#include "rubblesim/Application.h"
#include "rubblesim/Version.h"
#include "rubblesim/app/DemoScene.h"
#include "rubblesim/app/KeyboardInput.h"
#include "rubblesim/rendering/Screenshot.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <chrono>
#include <cstdio>
#include <iostream>

namespace rubblesim {

Application::Application()
    : isRunning(true), window(nullptr),
      previousFrameTime(std::chrono::steady_clock::now()),
      scene(makeDemoScene()), clock(scene.world.timestepSeconds()) {
  camera.target = {0.0F, 0.5F, 0.0F}; // the middle of the crate
}

void Application::setView(float yawRadians, float pitchRadians,
                          float distance) {
  camera.yawRadians = yawRadians;
  camera.pitchRadians = pitchRadians;
  camera.distance = distance;
}

bool Application::loadScenario(const std::filesystem::path &path) {
  try {
    const Scenario scenario = rubblesim::loadScenario(path);
    scene = buildScene(scenario);
    clock = FixedStepClock(scene.world.timestepSeconds());
    if (!scenario.cameras.empty()) {
      const CameraSpec &start = scenario.cameras.front();
      camera.target = start.target;
      setView(start.yawRadians, start.pitchRadians, start.distance);
    }
    for (const std::string &warning : scene.warnings) {
      std::cerr << path.string() << ": warning: " << warning << "\n";
    }
    std::cout << "Loaded scenario \"" << scenario.name << "\" ("
              << scene.world.objects().size() << " objects)\n";
    return true;
  } catch (const ScenarioError &error) {
    std::cerr << error.what() << "\n";
    return false;
  }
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

int Application::saveScreenshot(const std::filesystem::path &path, int ticks) {
  if (!startup(false)) {
    return 1;
  }

  // No one is at the keyboard: the demo drive steers the pusher.
  ScriptedInput drive = demoDrive();
  for (int i = 0; i < ticks; ++i) {
    scene.world.step(drive.commandFor(scene.world.tick()));
  }
  const bool saved =
      saveFrame(*renderer, drawList(scene.world.frame(), scene.colors),
                camera.toCamera(), path);

  shutdown();
  return saved ? 0 : 1;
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

  // RUBBLESIM_SHADER_DIR is the absolute path of the shaders/ folder, set in
  // CMakeLists.txt, so the app finds its shaders from any working directory.
  renderer = Renderer::create(RUBBLESIM_SHADER_DIR);
  if (!renderer) {
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  std::cout << "Loaded OpenGL " << GLAD_VERSION_MAJOR(gladVersion) << "."
            << GLAD_VERSION_MINOR(gladVersion) << "\n";

  glfwSwapInterval(1);
  commands = std::make_unique<KeyboardInput>(window);

  std::cout << "RubbleSim " << versionString() << " started\n";
  return true;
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
  if (input.wasPressed(GLFW_KEY_SPACE)) {
    pause.togglePause();
    std::cout << (pause.isPaused() ? "Paused" : "Running") << " at tick "
              << scene.world.tick() << "\n";
  }
  if (input.wasPressed(GLFW_KEY_N)) {
    pause.requestSingleStep();
  }

  // Real time in, whole fixed steps out. At 60 frames a second that is two
  // steps a frame; after a hitch, up to eight. While paused, only single steps.
  const int steps = pause.stepsToRun(clock.advance(deltaTimeSeconds));
  for (int i = 0; i < steps; ++i) {
    scene.world.step(commands->commandFor(scene.world.tick()));
  }

  int framebufferWidth = 0;
  int framebufferHeight = 0;
  glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
  // From here on the world is only read: take this frame's view of it.
  const FrameSnapshot frame = scene.world.frame();
  showStatus(frame);
  renderer->draw(drawList(frame, scene.colors), camera.toCamera(),
                 framebufferWidth, framebufferHeight);
  glfwSwapBuffers(window);
}

void Application::shutdown() {
  // Delete GPU objects while the OpenGL context still exists.
  renderer.reset();

  glfwDestroyWindow(window);
  window = nullptr;
  glfwTerminate();

  std::cout << "RubbleSim shutting down\n";
}

void Application::showStatus(const FrameSnapshot &frame) {
  // Retitling the window is slow on some systems, so only when the text would
  // change: each tenth of a simulated second, and on pause.
  const std::uint64_t tenths = frame.tick / 12;
  if (tenths == shownTenths && pause.isPaused() == shownPaused) {
    return;
  }
  shownTenths = tenths;
  shownPaused = pause.isPaused();
  char title[96];
  std::snprintf(title, sizeof(title), "RubbleSim | tick %llu | %.1f s%s",
                static_cast<unsigned long long>(frame.tick), frame.timeSeconds,
                shownPaused ? " | paused" : "");
  glfwSetWindowTitle(window, title);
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

} // namespace rubblesim
