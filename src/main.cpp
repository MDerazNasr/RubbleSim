#include "rubblesim/Application.h"

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

int usage() {
  std::cerr << "usage: rubblesim [--scenario file.json] [--panel]\n"
               "                 [--screenshot file.ppm [yaw pitch distance "
               "[ticks]]]\n";
  return 2;
}

} // namespace

// argc counts the command-line words, including the program's name; argv holds
// their text. P2.11 replaces this with a fuller command line.
int main(int argc, char **argv) {
  rubblesim::Application app;
  std::vector<std::string_view> args(argv + 1, argv + argc);

  if (args.size() >= 2 && args[0] == "--scenario") {
    if (!app.loadScenario(args[1])) {
      return 1;
    }
    args.erase(args.begin(), args.begin() + 2);
  }

  if (!args.empty() && args[0] == "--panel") {
    app.showPanelInScreenshots();
    args.erase(args.begin());
  }

  if (args.empty()) {
    return app.run();
  }
  if ((args.size() == 2 || args.size() == 5 || args.size() == 6) &&
      args[0] == "--screenshot") {
    if (args.size() >= 5) {
      constexpr float radiansPerDegree = 3.14159265F / 180.0F;
      app.setView(std::strtof(args[2].data(), nullptr) * radiansPerDegree,
                  std::strtof(args[3].data(), nullptr) * radiansPerDegree,
                  std::strtof(args[4].data(), nullptr));
    }
    const int ticks = args.size() == 6 ? std::atoi(args[5].data()) : 0;
    return app.saveScreenshot(std::string(args[1]), ticks);
  }
  return usage();
}
