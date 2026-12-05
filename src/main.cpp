#include "rubblesim/Application.h"
#include "rubblesim/CommandLine.h"

#include <glm/gtc/constants.hpp>

#include <iostream>
#include <string_view>
#include <vector>

// argc counts the command-line words, including the program's name; argv holds
// their text. Exit codes: 0 success, 1 something failed, 2 bad command line.
int main(int argc, char **argv) {
  const std::vector<std::string_view> args(argv + 1, argv + argc);
  const rubblesim::ParsedCommandLine parsed = rubblesim::parseCommandLine(args);
  if (!parsed.error.empty()) {
    std::cerr << "rubblesim: " << parsed.error << "\n\n"
              << rubblesim::usageText();
    return 2;
  }
  const rubblesim::Options &options = parsed.options;
  if (options.help) {
    std::cout << rubblesim::usageText();
    return 0;
  }

  rubblesim::Application app;
  if (options.scenario && !app.loadScenario(*options.scenario, options.seed)) {
    return 1;
  }
  if (options.replay && !app.loadReplay(*options.replay)) {
    return 1;
  }
  if (options.pixelHeight) {
    app.setPixelHeight(*options.pixelHeight);
  }
  for (const std::uint64_t tick : options.seeks) {
    app.seekAfterRun(tick);
  }

  if (options.record) {
    app.recordTo(*options.record);
  }
  for (const auto &[overlay, on] : options.overlayChanges) {
    app.setOverlay(overlay, on);
  }
  if (options.checkDeterminism) {
    return app.checkDeterminism(*options.ticks);
  }
  if (options.headless) {
    // A replay runs to its end unless --ticks says otherwise.
    return app.runHeadless(options.ticks
                               ? *options.ticks
                               : static_cast<std::int64_t>(app.replayLength()));
  }
  if (options.screenshot) {
    if (options.view) {
      constexpr float radiansPerDegree = glm::pi<float>() / 180.0F;
      app.setView(options.view->x * radiansPerDegree,
                  options.view->y * radiansPerDegree, options.view->z);
    }
    if (options.panel) {
      app.showPanelInScreenshots();
    }
    return app.saveScreenshot(*options.screenshot,
                              static_cast<int>(options.ticks.value_or(0)));
  }
  return app.run();
}
