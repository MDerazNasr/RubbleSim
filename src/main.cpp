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
  if ((argc == 3 || argc == 6 || argc == 7) &&
      std::string_view(argv[1]) == "--screenshot") {
    if (argc >= 6) {
      constexpr float radiansPerDegree = 3.14159265F / 180.0F;
      app.setView(std::strtof(argv[3], nullptr) * radiansPerDegree,
                  std::strtof(argv[4], nullptr) * radiansPerDegree,
                  std::strtof(argv[5], nullptr));
    }
    const int ticks = argc == 7 ? std::atoi(argv[6]) : 0;
    return app.saveScreenshot(argv[2], ticks);
  }

  std::cerr << "usage: rubblesim [--screenshot file.ppm [yaw pitch distance "
               "[ticks]]]\n";
  return 2;
}
