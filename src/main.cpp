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

  if (options.checkExport) { // P9.11: reads files only
    return rubblesim::checkExport(*options.checkExport);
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
  if (options.camera && !app.useCamera(*options.camera)) { // P10.4
    return 2;
  }
  if (options.panelSections) { // P10.4
    app.openPanelSections(*options.panelSections);
  }
  if (options.expandPanel) { // P10.1
    app.expandPanel();
  }
  if (options.sensorView) { // P9.10
    app.showSensorView(*options.sensorView);
  }
  for (const auto &[overlay, on] : options.overlayChanges) {
    app.setOverlay(overlay, on);
  }
  if (options.video) { // P10.3
    if (options.view) {
      constexpr float radiansPerDegree = glm::pi<float>() / 180.0F;
      app.setView(options.view->x * radiansPerDegree,
                  options.view->y * radiansPerDegree, options.view->z);
    }
    if (options.panel) {
      app.showPanelInScreenshots();
    }
    std::optional<std::uint64_t> ticks;
    if (options.ticks) {
      ticks = static_cast<std::uint64_t>(*options.ticks);
    }
    return app.saveVideo(*options.video, ticks, options.fps.value_or(30));
  }
  if (!options.exportFrames.empty()) { // P9.9
    return app.exportFrames(options.outputRoot.value_or("output"),
                            options.exportFrames);
  }
  if (options.checkDeterminism) {
    return app.checkDeterminism(*options.ticks);
  }
  if (options.occupancy) { // P9.5
    app.saveOccupancyTo(*options.occupancy);
  }
  if (options.heatmap) { // P9.6
    app.saveHeatmapTo(*options.heatmap);
  }
  if (options.poses) { // P9.7
    app.savePosesTo(*options.poses);
  }
  if (options.contacts) {
    app.saveContactsTo(*options.contacts);
  }
  if (options.metadata) { // P9.8
    app.saveMetadataTo(*options.metadata);
  }
  if (options.benchmark) { // P8.2
    std::optional<std::int64_t> ticks = options.ticks;
    if (!ticks) {
      if (const auto run = app.scriptedRunTicks()) {
        ticks = static_cast<std::int64_t>(*run);
      }
    }
    if (!ticks) {
      std::cerr << "rubblesim: --benchmark needs --ticks N: this scenario has "
                   "no \"run_seconds\"\n";
      return 2;
    }
    if (options.csv) {
      app.writeBenchmarkTo(*options.csv);
    }
    if (options.summary) {
      app.writeSummaryTo(*options.summary);
    }
    return app.runBenchmark(*ticks, options.warmup, !options.headless);
  }
  if (options.headless) {
    // A replay runs to its end, a scripted scenario to its run_seconds,
    // unless --ticks says otherwise.
    std::optional<std::int64_t> ticks = options.ticks;
    if (!ticks && options.replay) {
      ticks = static_cast<std::int64_t>(app.replayLength());
    }
    if (!ticks) {
      if (const auto run = app.scriptedRunTicks()) {
        ticks = static_cast<std::int64_t>(*run);
      }
    }
    if (!ticks) {
      std::cerr << "rubblesim: --headless needs --ticks N: this scenario has "
                   "no \"run_seconds\"\n";
      return 2;
    }
    return app.runHeadless(*ticks);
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
    if (options.sensor) {
      app.saveSensorTo(*options.sensor);
    }
    if (options.depth) {
      app.saveDepthTo(*options.depth);
    }
    if (options.ids) {
      app.saveIdsTo(*options.ids);
    }
    return app.saveScreenshot(*options.screenshot,
                              static_cast<int>(options.ticks.value_or(0)));
  }
  return app.run();
}
