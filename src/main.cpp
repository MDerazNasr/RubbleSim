#include "rubblesim/Application.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

// argc counts the command-line words, including the program's name; argv holds
// their text.
int main(int argc, char **argv) {
  // creates an application object name app
  rubblesim::Application app;

  if (argc == 1) {
    return app.run();
  }
  if ((argc == 3 || argc == 6) && std::string_view(argv[1]) == "--screenshot") {
    if (argc == 6) {
      constexpr float radiansPerDegree = 3.14159265F / 180.0F;
      rubblesim::OrbitCamera camera;
      camera.yawRadians = std::strtof(argv[3], nullptr) * radiansPerDegree;
      camera.pitchRadians = std::strtof(argv[4], nullptr) * radiansPerDegree;
      camera.distance = std::strtof(argv[5], nullptr);
      app.setCamera(camera);
    }
    return app.saveScreenshot(argv[2]);
  }

  std::cerr
      << "usage: rubblesim [--screenshot file.ppm [yaw pitch distance]]\n";
  return 2;
}
