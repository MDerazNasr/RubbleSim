#include "rubblesim/Application.h"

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
  if (argc == 3 && std::string_view(argv[1]) == "--screenshot") {
    return app.saveScreenshot(argv[2]);
  }

  std::cerr << "usage: rubblesim [--screenshot file.ppm]\n";
  return 2;
}
