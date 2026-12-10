#include "rubblesim/Application.h"
#include "rubblesim/Version.h"
#include "rubblesim/app/ControlPanel.h"
#include "rubblesim/app/DemoScene.h"
#include "rubblesim/app/KeyboardInput.h"
#include "rubblesim/export/ExportCheck.h"
#include "rubblesim/export/ExportStats.h"
#include "rubblesim/export/FrameExport.h"
#include "rubblesim/export/Metadata.h"
#include "rubblesim/export/OutputLayout.h"
#include "rubblesim/profiling/Benchmark.h"
#include "rubblesim/profiling/BenchmarkCsv.h"
#include "rubblesim/profiling/BenchmarkSummary.h"
#include "rubblesim/profiling/Hardware.h"
#include "rubblesim/profiling/ScopedTimer.h"
#include "rubblesim/rendering/Camera.h"
#include "rubblesim/rendering/Depth.h"
#include "rubblesim/rendering/HeatmapView.h"
#include "rubblesim/rendering/IdMask.h"
#include "rubblesim/rendering/OccupancyView.h"
#include "rubblesim/rendering/OffscreenTarget.h"
#include "rubblesim/rendering/RobotAnimator.h"
#include "rubblesim/rendering/ScreenLabels.h"
#include "rubblesim/rendering/Screenshot.h"
#include "rubblesim/rendering/Sensor.h"
#include "rubblesim/rendering/SensorView.h"
#include "rubblesim/replay/Determinism.h"
#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/StateHash.h"
#include "rubblesim/sim/ContactGraph.h"
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/PathTimeline.h"
#include "rubblesim/sim/RunMetrics.h"
#include "rubblesim/sim/Settling.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>

namespace rubblesim {

Application::Application()
    : isRunning(true), window(nullptr),
      previousFrameTime(std::chrono::steady_clock::now()),
      scene(makeDemoScene()), clock(scene.world.timestepSeconds()) {
  camera.target = {0.0F, 0.5F, 0.0F}; // the middle of the crate
  cameraPresets = demoCameras();
}

void Application::setView(float yawRadians, float pitchRadians,
                          float distance) {
  camera.yawRadians = yawRadians;
  camera.pitchRadians = pitchRadians;
  camera.distance = distance;
}

bool Application::loadScenario(const std::filesystem::path &path,
                               std::optional<std::uint64_t> seed) {
  Scenario loaded;
  try {
    loaded = rubblesim::loadScenario(path);
  } catch (const ScenarioError &error) {
    std::cerr << error.what() << "\n";
    return false;
  }
  catalogueText = defaultCatalogue().sourceJson;
  if (seed) {
    loaded.seed = *seed;
  } else if (loaded.freshSeed) {
    // "seed": "fresh" (P7.5): a different mix every run. random_device asks
    // the system for unpredictable bits; six digits are easy to retype.
    std::random_device entropy;
    loaded.seed = 100000 + entropy() % 900000;
    std::cout << "Seed " << loaded.seed << " (fresh: repeat this run with "
              << "--seed " << loaded.seed << ")\n";
  }
  // The file's text too, so a recording can carry the scenario with it.
  std::ifstream file(path, std::ios::binary);
  useScenario(std::move(loaded),
              std::string(std::istreambuf_iterator<char>(file), {}),
              path.string());
  return true;
}

// The floor grid measures a plain floor; a plank floor shows the scale
// itself, so the grid would only clutter the retro look (P10.1).
bool Application::showFloorGrid() const {
  return !scenario || !scenario->room || scenario->room->floorTexture.empty();
}

void Application::useScenario(Scenario loaded, std::string text,
                              const std::string &source) {
  if (loaded.pixelHeight > 0) {
    pixelHeight = loaded.pixelHeight;
    pixelOnRows = loaded.pixelHeight;
  }
  scenario = std::move(loaded);
  scenarioText = std::move(text);
  resetScene();
  for (const std::string &warning : scene.warnings) {
    std::cerr << source << ": warning: " << warning << "\n";
  }
  cameraPresets = scenario->cameras;
  // The overhead view, unless the scenario has its own "top" already.
  if (std::none_of(cameraPresets.begin(), cameraPresets.end(),
                   [](const CameraSpec &c) { return c.name == "top"; })) {
    cameraPresets.push_back(topCamera());
  }
  if (!scenario->cameras.empty()) {
    applyCamera(scenario->cameras.front());
  }
  std::cout << "Loaded scenario \"" << scenario->name << "\" ("
            << scene.world.objects().size() << " objects)\n";
}

bool Application::loadReplay(const std::filesystem::path &path) {
  std::optional<Scenario> recorded;
  try {
    replay = loadRecording(path);
    replaySource = path;
    recorded = scenarioOf(*replay);
  } catch (const RecordingError &error) {
    std::cerr << error.what() << "\n";
    replay.reset();
    return false;
  }
  // Re-recording a replay keeps the catalogue it was made with.
  catalogueText = replay->catalogueJson.value_or(defaultCatalogue().sourceJson);
  if (recorded) {
    useScenario(std::move(*recorded), *replay->scenarioJson, path.string());
  } else {
    resetScene(); // the demo scene
  }
  // Built from the file: does it start where the recording did?
  for (const std::string &problem : checkReplayStart(*replay, scene.world)) {
    std::cerr << path.string() << ": warning: " << problem << "\n";
  }
  verifier.emplace(replay->checkpoints);
  replayInput.emplace(replay->commands);
  keyframes.clear();
  keyframes.capture(scene.world); // tick 0
  std::cout << "Replaying " << replay->tickCount() << " ticks from "
            << path.string() << ", checking " << replay->checkpoints.size()
            << " checkpoints\n";
  return true;
}

SeekResult Application::seekReplay(std::uint64_t tick) {
  if (!replay) {
    return {};
  }
  const SeekResult result =
      seekTo(scene.world, std::min(tick, replay->tickCount()), keyframes,
             *replayInput);
  // A jump isn't motion: measure again from here.
  restartMeasurements();
  return result;
}

void Application::scrubWithKeys() {
  const bool shift = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                     glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
  std::optional<ScrubAction> action;
  if (input.wasPressedOrRepeated(GLFW_KEY_LEFT)) {
    action = shift ? ScrubAction::BackSecond : ScrubAction::BackTick;
  } else if (input.wasPressedOrRepeated(GLFW_KEY_RIGHT)) {
    action = shift ? ScrubAction::ForwardSecond : ScrubAction::ForwardTick;
  } else if (input.wasPressed(GLFW_KEY_HOME)) {
    action = ScrubAction::Start;
  } else if (input.wasPressed(GLFW_KEY_END)) {
    action = ScrubAction::End;
  }
  if (action) {
    const std::uint64_t perSecond = static_cast<std::uint64_t>(
        std::lround(1.0 / scene.world.timestepSeconds()));
    seekReplay(scrubTarget(scene.world.tick(), replay->tickCount(), perSecond,
                           *action));
  }
}

std::uint64_t Application::replayLength() const {
  return replay ? replay->tickCount() : 0;
}

std::unique_ptr<InputSource> Application::scriptedCommands() const {
  if (replay) {
    return std::make_unique<ReplayInput>(replay->commands);
  }
  if (scenario && !scenario->drive.empty()) { // the scenario's own (P7.11)
    return std::make_unique<ScriptedInput>(
        driveKeys(scenario->drive, scenario->stepsPerSecond));
  }
  return std::make_unique<ScriptedInput>(demoDrive());
}

void Application::resetScene() {
  scene = scenario ? buildScene(*scenario) : makeDemoScene();
  clock = FixedStepClock(scene.world.timestepSeconds());
  trails.clear();
  robot.reset();
  // A new run: the script starts again from tick 0 (P7.14).
  reportedRun = false;
  announcedTakeover = false;
  if (window != nullptr) {
    commands = liveCommands();
  }
  profile.clear(); // a new scene may run on another engine: start again
  // The floor map (P7.10), 10 cm cells over a scenario's arena; this first
  // update is its "before".
  floorMap.reset();
  if (scenario) {
    const glm::vec2 half{scenario->arena.width / 2.0F,
                         scenario->arena.depth / 2.0F};
    floorMap.emplace(-half, half, 0.1F, scene.world.physics().floorHeight);
    updateFloorMap(scene.world.frame());
  }
  heatmap.reset(); // P9.6: where the pushing happens, same cells
  if (scenario) {
    const glm::vec2 half{scenario->arena.width / 2.0F,
                         scenario->arena.depth / 2.0F};
    heatmap.emplace(-half, half, 0.1F);
  }
  restartMeasurements(); // P7.12 to P7.15: from where everything starts
  if (recording) {
    recordTo(recordPath); // a reset is a new run: record it from tick 0
  }
  if (replay) {
    verifier.emplace(replay->checkpoints); // checked again from the start
  }
}

void Application::recordTo(const std::filesystem::path &path) {
  recordPath = path;
  recording = beginRecording(
      scene.world,
      scenario ? std::optional<std::string>(scenarioText) : std::nullopt,
      scenario ? scenario->seed : 0,
      // The catalogue too (P7.5): the replay then
      // makes the same kinds even if
      // configs/objects.json changes.
      scenario ? std::optional<std::string>(catalogueText) : std::nullopt);
}

bool Application::finishRecording() {
  if (!recording) {
    return true;
  }
  recording->addCheckpoint(scene.world, true); // end on a checkpoint
  try {
    saveRecording(*recording, recordPath);
  } catch (const RecordingError &error) {
    std::cerr << error.what() << "\n";
    return false;
  }
  std::cout << "Recorded " << recording->tickCount() << " ticks to "
            << recordPath.string() << "\n";
  return true;
}

bool Application::useCamera(std::string_view name) {
  for (const CameraSpec &preset : cameraPresets) {
    if (preset.name == name) {
      applyCamera(preset);
      return true;
    }
  }
  std::string names;
  for (const CameraSpec &preset : cameraPresets) {
    names += (names.empty() ? "" : ", ") + preset.name;
  }
  std::cerr << "rubblesim: no camera \"" << name << "\"; this scene has "
            << names << "\n";
  return false;
}

void Application::applyCamera(const CameraSpec &view) {
  camera.target = view.target;
  setView(view.yawRadians, view.pitchRadians, view.distance);
}

int Application::runHeadless(std::int64_t ticks) {
  const std::unique_ptr<InputSource> drive = scriptedCommands();
  if (replay && static_cast<std::uint64_t>(ticks) > replay->tickCount()) {
    std::cerr << "note: the recording ends at tick " << replay->tickCount()
              << "; the robot stands still after that\n";
  }
  FrameSections total; // every step's time, added up
  const auto start = std::chrono::steady_clock::now();
  for (std::int64_t i = 0; i < ticks; ++i) {
    timedStep(drive->commandFor(scene.world.tick()), total);
  }
  const std::chrono::duration<double> wall =
      std::chrono::steady_clock::now() - start;
  std::vector<SeekResult> jumps;
  for (const std::uint64_t target : seekTargets) {
    jumps.push_back(seekReplay(target));
  }

  const FrameSnapshot frame = scene.world.frame();
  std::printf("scenario   %s\n",
              scenario ? scenario->name.c_str() : "Demo scene");
  if (scenario) {
    std::printf("seed       %llu\n",
                static_cast<unsigned long long>(scenario->seed));
  }
  std::printf("objects    %zu\n", frame.objects.size());
  std::printf("ticks      %llu (%.2f s simulated)\n",
              static_cast<unsigned long long>(frame.tick), frame.timeSeconds);
  std::printf(
      "wall time  %.2f ms (%.0f ticks per second)\n", wall.count() * 1000.0,
      wall.count() > 0.0 ? static_cast<double>(ticks) / wall.count() : 0.0);
  std::printf("stepping   %.2f ms", total.simulationSeconds * 1000.0);
  if (total.phasesMeasured) {
    std::printf(" (broadphase %.2f ms, contacts %.2f ms)",
                total.broadphaseSeconds * 1000.0,
                total.contactSeconds * 1000.0);
  }
  std::printf("\n");
  if (frame.pusherId) {
    const glm::vec3 &at = frame.objects[*frame.pusherId].transform.position;
    std::printf("pusher at  (%.3f, %.3f, %.3f)\n", at.x, at.y, at.z);
  }
  for (std::size_t i = 0; i < jumps.size(); ++i) {
    const std::uint64_t to =
        std::min(seekTargets[i], replay ? replay->tickCount() : 0);
    std::printf("seek       to tick %llu from %s %llu (%llu ticks simulated)\n",
                static_cast<unsigned long long>(to),
                jumps[i].fromKeyframe ? "keyframe" : "tick",
                static_cast<unsigned long long>(jumps[i].startTick),
                static_cast<unsigned long long>(jumps[i].ticksSimulated));
  }
  for (const std::string &line : metricLines()) {
    std::printf("%s\n", line.c_str());
  }
  // P9.5 to P9.7: no window needed.
  if (!saveOccupancy() || !saveHeatmap() || !saveFrameJson() ||
      !saveMetadata()) {
    return 1;
  }
  // The same scenario, seed and ticks always print the same hash (P6.1).
  std::printf("state hash %s\n",
              hashText(hashState(scene.world.state())).c_str());
  bool matched = true;
  if (verifier) {
    if (const auto &mismatch = verifier->firstMismatch()) {
      std::printf("verified   NO: differs from the recording at tick %llu\n",
                  static_cast<unsigned long long>(mismatch->tick));
      matched = false;
    } else {
      std::printf("verified   %zu of %zu checkpoints match\n",
                  verifier->checkedCount(), verifier->total());
    }
    std::printf("keyframes  %zu (every %llu ticks)\n", keyframes.count(),
                static_cast<unsigned long long>(keyframes.interval()));
  }
  return finishRecording() && matched ? 0 : 1;
}

int Application::checkDeterminism(std::int64_t ticks) {
  // The command stream, worked out once, so both runs get exactly the same.
  const std::unique_ptr<InputSource> drive = scriptedCommands();
  std::vector<InputCommand> commands(static_cast<std::size_t>(ticks));
  for (std::size_t i = 0; i < commands.size(); ++i) {
    commands[i] = drive->commandFor(i);
  }
  // Two worlds built separately from the scenario, not one copied: building
  // must be deterministic too.
  Scene first = scenario ? buildScene(*scenario) : makeDemoScene();
  Scene second = scenario ? buildScene(*scenario) : makeDemoScene();
  const DeterminismReport report =
      compareRuns(std::move(first.world), std::move(second.world), commands);

  std::printf("scenario   %s\n",
              scenario ? scenario->name.c_str() : "Demo scene");
  if (scenario) {
    std::printf("seed       %llu\n",
                static_cast<unsigned long long>(scenario->seed));
  }
  std::printf("engine     %s\n",
              scene.world.engine() == PhysicsEngine::Box ? "box" : "mujoco");
  std::printf("compared   %llu states (start + %lld ticks)\n",
              static_cast<unsigned long long>(report.ticksCompared),
              static_cast<long long>(ticks));
  if (!report.divergence) {
    std::printf("result     identical; final hash %s\n",
                hashText(report.finalHash).c_str());
    return 0;
  }
  std::printf("result     DIVERGED at tick %llu\n",
              static_cast<unsigned long long>(report.divergence->tick));
  std::printf("first      %s\n", report.divergence->detail.c_str());
  return 1;
}

int Application::run() {
  if (!startup(true)) {
    return 1;
  }

  while (isRunning) {
    tick();
  }

  shutdown();
  return finishRecording() ? 0 : 1;
}

int Application::saveScreenshot(const std::filesystem::path &path, int ticks) {
  if (!startup(false)) {
    return 1;
  }

  // No one is at the keyboard: the demo drive (or the replay) steers.
  const std::unique_ptr<InputSource> drive = scriptedCommands();
  for (int i = 0; i < ticks; ++i) {
    // No window and no screen to wait for: each tick is timed as a frame of
    // its own, so a screenshot's timing panel shows the steps' cost.
    FrameSections sections;
    timedStep(drive->commandFor(scene.world.tick()), sections);
    profile.record(sections.simulationSeconds, sections);
    trails.record(scene.world.frame());
    // A tick at a time, so the robot's pose in the picture is the same
    // however the picture is taken.
    animateRobot(scene.world.frame(), scene.world.timestepSeconds());
  }
  for (const std::uint64_t target : seekTargets) {
    seekReplay(target);
    trails.record(scene.world.frame()); // backwards: the trails start again
  }
  if (panelInScreenshots) {
    startPanel();
  }
  const bool saved = drawStill(path, true);
  if (sensorImageRect) { // where the sensor window put its picture (P9.10)
    std::printf("sensor view %s at %.0f %.0f, %.0f x %.0f\n",
                std::string(sensorModeName(sensorMode)).c_str(),
                static_cast<double>(sensorImageRect->x),
                static_cast<double>(sensorImageRect->y),
                static_cast<double>(sensorImageRect->width),
                static_cast<double>(sensorImageRect->height));
  }
  bool sensorSaved = true;
  if (sensorPath) { // P9.1: the sensor's view of the same moment
    sensorSaved = saveSensorFrame(*sensorPath);
  }
  // The same measurements as a headless run of the same ticks (P7.14).
  for (const std::string &line : metricLines()) {
    std::cout << line << "\n";
  }
  sensorSaved = saveOccupancy() && sensorSaved; // P9.5
  sensorSaved = saveHeatmap() && sensorSaved;   // P9.6
  sensorSaved = saveFrameJson() && sensorSaved; // P9.7
  sensorSaved = saveMetadata() && sensorSaved;  // P9.8: last, listing them
  if (scenario) {
    std::cout << "state hash " << hashText(hashState(scene.world.state()))
              << "\n";
  }

  shutdown();
  return saved && sensorSaved ? 0 : 1;
}

bool Application::drawStill(const std::filesystem::path &path,
                            bool firstPanelFrame, double *drawSeconds) {
  updateFloorMap(scene.world.frame());
  std::function<void()> overlay;
  if (panelStarted) {
    overlay = [this, firstPanelFrame] {
      // ImGui sizes windows to fit on their first frame, so the first time
      // lay the panel out once without drawing, then for real.
      if (firstPanelFrame) {
        updatePanel(scene.world.frame(), true);
        ImGui::EndFrame();
      }
      updatePanel(scene.world.frame(), true);
      drawPanel();
    };
  }
  const SensorSpec sensor = sensorSpec();
  debugLinesFor(scene.world.frame(), trails, overlays, debugLines,
                floorMap ? &*floorMap : nullptr, pathToClear(), &sensor);
  updateSensorView(true); // P9.10: drawn before the frame, in the panel
  renderer->setPixelHeight(pixelHeight);
  renderer->setShowGrid(showFloorGrid());
  return saveFrame(*renderer,
                   drawList(scene.world.frame(), scene, robot.pose()),
                   debugLines, camera.toCamera(), path, overlay, drawSeconds);
}

int Application::saveVideo(const std::filesystem::path &folder,
                           std::optional<std::uint64_t> ticks, int fps) {
  if (!startup(false)) {
    return 1;
  }
  // How long: --ticks, else the replay's length, else the scripted run.
  if (!ticks && replay) {
    ticks = replayLength();
  }
  if (!ticks) {
    ticks = scriptedRunTicks();
  }
  const auto ticksPerSecond = static_cast<std::uint64_t>(
      std::lround(1.0 / scene.world.timestepSeconds()));
  const auto perPicture = static_cast<std::uint64_t>(fps);
  std::string problem;
  if (!ticks) {
    problem = "--video needs --ticks N: this scenario has no \"run_seconds\"";
  } else if (perPicture > ticksPerSecond || ticksPerSecond % perPicture != 0) {
    // Every picture must fall on a tick, the same number of ticks apart,
    // or the video would play unevenly.
    problem = "--fps must divide the " + std::to_string(ticksPerSecond) +
              " ticks per second evenly (30, 24, 60, ...)";
  }
  // A folder holding another run's pictures would mix the two videos.
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  if (problem.empty() && error) {
    problem = "cannot make " + folder.string() + ": " + error.message();
  }
  if (problem.empty()) {
    for (const auto &entry : std::filesystem::directory_iterator(folder)) {
      if (entry.path().filename().string().starts_with("frame_")) {
        problem = folder.string() + " already holds pictures: use an empty "
                                    "folder";
        break;
      }
    }
  }
  if (!problem.empty()) {
    std::cerr << "rubblesim: " << problem << "\n";
    shutdown();
    return 2;
  }

  if (panelInScreenshots) {
    startPanel();
  }
  const std::uint64_t stride = ticksPerSecond / perPicture;
  const std::uint64_t pictures = *ticks / stride + 1;
  std::printf(
      "video      %s: %llu pictures at %d per second, %.2f s\n",
      folder.string().c_str(), static_cast<unsigned long long>(pictures), fps,
      static_cast<double>(*ticks) / static_cast<double>(ticksPerSecond));
  const auto start = std::chrono::steady_clock::now();
  const std::unique_ptr<InputSource> drive = scriptedCommands();
  const auto pictureName = [&folder](std::uint64_t index) {
    char name[32];
    std::snprintf(name, sizeof(name), "frame_%05llu.png",
                  static_cast<unsigned long long>(index));
    return folder / name;
  };
  bool saved = drawStill(pictureName(0), true);
  std::uint64_t index = 1;
  // The panel's timing (P10.4): one frame per picture, as in the window,
  // made of the stride's steps and the picture's drawing (not the PNG).
  FrameSections picture;
  for (std::uint64_t tick = 1; saved && tick <= *ticks; ++tick) {
    // The same steps as a screenshot after the same ticks, so picture i is
    // what --screenshot --ticks (i x stride) would draw.
    FrameSections sections;
    timedStep(drive->commandFor(scene.world.tick()), sections);
    picture.simulationSeconds += sections.simulationSeconds;
    picture.broadphaseSeconds += sections.broadphaseSeconds;
    picture.contactSeconds += sections.contactSeconds;
    picture.phasesMeasured = picture.phasesMeasured || sections.phasesMeasured;
    trails.record(scene.world.frame());
    animateRobot(scene.world.frame(), scene.world.timestepSeconds());
    if (tick % stride == 0) {
      saved = drawStill(pictureName(index++), false, &picture.renderSeconds);
      const double frameSeconds =
          picture.simulationSeconds + picture.renderSeconds;
      profile.record(frameSeconds, picture);
      shownFrameSeconds = frameSeconds;
      picture = {};
    }
  }
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
          .count();
  std::printf("video      %llu pictures in %.1f s (%.1f ms each)\n",
              static_cast<unsigned long long>(index), seconds,
              1000.0 * seconds / static_cast<double>(index));
  if (scenario) {
    std::cout << "state hash " << hashText(hashState(scene.world.state()))
              << "\n";
  }
  shutdown();
  return saved ? 0 : 1;
}

bool Application::exportFrame(const std::filesystem::path &folder,
                              std::vector<ExportTiming> &timings) {
  // Every output of this moment (P9.9), each in its folder under frames/,
  // each timed and measured (P9.11). One sensor drawing serves the
  // picture, depth and ids.
  if (!floorMap || !heatmap) {
    std::cerr << "Export needs a scenario: the demo scene has no floor map\n";
    return false;
  }
  const std::uint64_t frame = scene.world.tick();
  const FrameSnapshot snapshot = scene.world.frame();
  using Clock = std::chrono::steady_clock;
  const auto since = [](Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start)
        .count();
  };
  auto start = Clock::now();
  const SensorCapture capture = captureSensor(true, true);
  timings.push_back({frame, "sensor_render", since(start), 0});
  updateFloorMap(snapshot);

  std::uintmax_t frameBytes = 0;
  double frameMilliseconds = timings.back().milliseconds;
  const auto save = [&](std::size_t kind, const auto &write) {
    const FrameOutput &output = kFrameOutputs[kind];
    const std::filesystem::path path = framePath(folder, output, frame);
    start = Clock::now();
    try {
      write(path);
    } catch (const std::runtime_error &error) { // ImageError is one too
      std::cerr << "Cannot write " << path.string() << ": " << error.what()
                << "\n";
      return false;
    }
    const double ms = since(start);
    const std::uintmax_t bytes = std::filesystem::file_size(path);
    timings.push_back({frame, std::string(output.kind), ms, bytes});
    frameBytes += bytes;
    frameMilliseconds += ms;
    return true;
  };
  const bool saved =
      save(0, [&](const auto &p) { savePng(capture.picture, p); }) &&
      save(1, [&](const auto &p) { saveDepthPng16(*capture.depth, p); }) &&
      save(2, [&](const auto &p) { saveIdPng16(*capture.ids, p); }) &&
      save(3,
           [&](const auto &p) {
             savePng(occupancyImage(*floorMap, OccupancyMoment::Now), p);
           }) &&
      save(4, [&](const auto &p) { savePng(heatmapImage(*heatmap), p); }) &&
      save(5, [&](const auto &p) { writeText(p, posesJson(snapshot)); }) &&
      save(6, [&](const auto &p) { writeText(p, contactsJson(snapshot)); });
  if (saved) {
    std::printf("frame %-5llu %zu files, %.1f KB, %.1f ms\n",
                static_cast<unsigned long long>(frame), kFrameOutputs.size(),
                static_cast<double>(frameBytes) / 1024.0, frameMilliseconds);
  }
  return saved;
}

int Application::exportFrames(const std::filesystem::path &root,
                              std::span<const std::uint64_t> frames) {
  const std::vector<std::uint64_t> plan = exportPlan(frames);
  const std::filesystem::path folder = nextScenarioFolder(root);
  try {
    for (const FrameOutput &output : kFrameOutputs) {
      std::filesystem::create_directories(folder / "frames" /
                                          std::string(output.kind));
    }
  } catch (const std::filesystem::filesystem_error &error) {
    std::cerr << "Cannot make the export folder: " << error.what() << "\n";
    return 1;
  }
  if (!startup(false)) {
    return 1;
  }
  std::printf("export     %s: %zu frames, the last at tick %llu\n",
              folder.string().c_str(), plan.size(),
              static_cast<unsigned long long>(plan.back()));
  // The run itself, so the export can be made again: a replay is copied as
  // it is; anything else is recorded as it runs.
  const std::filesystem::path replayFile = folder / "replay.json";
  if (replay) {
    std::filesystem::copy_file(
        replaySource, replayFile,
        std::filesystem::copy_options::overwrite_existing);
  } else {
    recordTo(replayFile);
  }
  writePreviews = false;

  const std::unique_ptr<InputSource> drive = scriptedCommands();
  BenchmarkRecorder timings(0); // every tick, with what its export cost
  std::vector<ExportTiming> fileTimings; // every file's cost (P9.11)
  bool saved = true;
  std::size_t next = 0;
  if (plan.front() == 0) { // the start, before any step
    saved = exportFrame(folder, fileTimings);
    ++next;
  }
  while (saved && next < plan.size()) {
    const auto frameStart = std::chrono::steady_clock::now();
    BenchmarkSample sample;
    timedStep(drive->commandFor(scene.world.tick()), sample.sections);
    // A tick at a time, as a screenshot does, so the robot is drawn where
    // the same tick's screenshot would draw it.
    animateRobot(scene.world.frame(), scene.world.timestepSeconds());
    if (scene.world.tick() == plan[next]) {
      const ScopedTimer timer(sample.sections.exportSeconds);
      saved = exportFrame(folder, fileTimings);
      ++next;
    }
    sample.frameSeconds = std::chrono::duration<double>(
                              std::chrono::steady_clock::now() - frameStart)
                              .count();
    sample.tick = scene.world.tick();
    for (const Object &object : scene.world.objects()) {
      sample.activeObjects +=
          !object.isStatic && !object.isKinematic && !object.isSleeping;
    }
    sample.contacts =
        countPairs(scene.world.objects(), scene.world.contacts()).all;
    sample.candidatePairs = scene.world.frame().candidatePairs;
    timings.record(sample);
  }

  // Each file's time and size (P9.11), and each kind's totals.
  const std::filesystem::path stats = folder / "export_stats.csv";
  std::ofstream statsFile(stats);
  writeExportStatsCsv(statsFile, fileTimings);
  statsFile.close();
  if (statsFile.fail()) {
    std::cerr << "Cannot write " << stats.string() << "\n";
    saved = false;
  }
  for (const ExportKindSummary &kind : summariseExport(fileTimings)) {
    std::printf("  %-16s %zu x, %7.2f ms on average (max %.2f), %8.1f KB in "
                "all\n",
                kind.kind.c_str(), kind.files, kind.meanMilliseconds,
                kind.maxMilliseconds,
                static_cast<double>(kind.totalBytes) / 1024.0);
  }

  const std::filesystem::path csv = folder / "benchmark.csv";
  std::ofstream csvFile(csv);
  writeBenchmarkCsv(csvFile, benchmarkInfo("export", true), timings.samples());
  csvFile.close();
  if (csvFile.fail()) {
    std::cerr << "Cannot write " << csv.string() << "\n";
    saved = false;
  }

  // Last, listing everything, with paths relative to the folder so it can
  // be moved or shared as a whole.
  MetadataInput input = metadataInput();
  input.exportedFrames = plan;
  input.benchmarkEnabled = true;
  input.outputs.push_back({"replay", "replay.json", "json"});
  input.outputs.push_back({"benchmark", "benchmark.csv", "csv"});
  input.outputs.push_back({"export_stats", "export_stats.csv", "csv"});
  for (const FrameOutput &output : kFrameOutputs) {
    input.outputs.push_back({std::string(output.kind), framePattern(output),
                             std::string(output.format)});
  }
  try {
    writeText(folder / "metadata.json", metadataJson(input));
  } catch (const std::runtime_error &error) {
    std::cerr << "Cannot write the metadata: " << error.what() << "\n";
    saved = false;
  }
  if (scenario) {
    std::cout << "state hash " << hashText(hashState(scene.world.state()))
              << "\n";
  }
  saved = finishRecording() && saved;
  shutdown();
  // Read back as a tool would, last, once every file is written (P9.11).
  if (saved && checkExport(folder) != 0) {
    saved = false;
  }
  std::printf("exported   %s\n", saved ? folder.string().c_str() : "FAILED");
  return saved ? 0 : 1;
}

int checkExport(const std::filesystem::path &folder) {
  const ExportCheckReport report = checkExportFolder(folder);
  for (const std::string &problem : report.problems) {
    std::printf("problem    %s\n", problem.c_str());
  }
  const std::string verdict =
      report.ok() ? "all valid"
                  : std::to_string(report.problems.size()) + " problems";
  std::printf("checked    %s: %zu frames, %zu files, %.1f KB, %s\n",
              folder.string().c_str(), report.framesChecked,
              report.filesChecked,
              static_cast<double>(report.totalBytes) / 1024.0, verdict.c_str());
  return report.ok() ? 0 : 1;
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
  // emplace: a Renderer can be moved but not assigned (it owns OpenGL
  // objects).
  if (std::optional<Renderer> made =
          Renderer::create(RUBBLESIM_SHADER_DIR, RUBBLESIM_ASSET_DIR)) {
    renderer.emplace(std::move(*made));
  }
  if (!renderer) {
    glfwDestroyWindow(window);
    window = nullptr;
    glfwTerminate();
    return false;
  }

  std::cout << "Loaded OpenGL " << GLAD_VERSION_MAJOR(gladVersion) << "."
            << GLAD_VERSION_MINOR(gladVersion) << "\n";

  glfwSwapInterval(1);
  // A replay drives the robot from the file; a scenario with a drive drives
  // itself until you take over; otherwise the keyboard does.
  commands = liveCommands();
  if (showWindow &&
      dynamic_cast<const TakeoverInput *>(commands.get()) != nullptr) {
    std::cout << "Scripted run: the robot follows the scenario's drive; "
                 "press an arrow key to take over\n";
  }
  if (showWindow) {
    startPanel();
  }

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
  if (input.wasPressed(GLFW_KEY_R)) {
    resetScene();
  }
  if (input.wasPressed(GLFW_KEY_P)) { // the pixel look on and off (P7.9)
    if (pixelHeight > 0) {
      pixelOnRows = pixelHeight;
    }
    pixelHeight = pixelHeight > 0 ? 0 : pixelOnRows;
  }
  if (replay) {
    scrubWithKeys();
  }
  // Number keys 1 to 9 switch the debug overlays.
  for (const OverlayInfo &info : overlayList()) {
    if (input.wasPressed(GLFW_KEY_0 + (info.key - '0'))) {
      overlays.toggle(info.overlay);
    }
  }

  // Real time in, whole fixed steps out. At 60 frames a second that is two
  // steps a frame; after a hitch, up to eight. While paused, only single steps.
  int steps = pause.stepsToRun(clock.advance(deltaTimeSeconds));
  if (replay) {
    // Stop at the end of the recording rather than run on without it.
    const std::uint64_t left =
        replay->tickCount() - std::min(replay->tickCount(), scene.world.tick());
    steps = static_cast<int>(
        std::min<std::uint64_t>(static_cast<std::uint64_t>(steps), left));
    if (left == 0 && !pause.isPaused()) {
      pause.togglePause();
      std::cout << "Replay finished at tick " << scene.world.tick() << "\n";
    }
  }
  FrameSections sections; // where this frame's time goes, for the panel
  // A scripted run stops at its end (P7.14), so the report is taken at the
  // same tick as a headless run's.
  if (const auto end = scriptedRunTicks(); end && !reportedRun) {
    const std::uint64_t left = *end - std::min(*end, scene.world.tick());
    steps = static_cast<int>(
        std::min<std::uint64_t>(static_cast<std::uint64_t>(steps), left));
  }
  for (int i = 0; i < steps; ++i) {
    timedStep(commands->commandFor(scene.world.tick()), sections);
  }
  checkScriptedRun();

  int framebufferWidth = 0;
  int framebufferHeight = 0;
  glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
  // From here on the world is only read: take this frame's view of it.
  FrameSnapshot frame = scene.world.frame();
  showStatus(frame);
  updateFloorMap(frame);
  updateSensorView(false); // P9.10: before the panel, which shows it
  updatePanel(frame, false);
  // The panel's buttons (Reset, the replay timeline) can rebuild or move the
  // world, leaving `frame` pointing at objects that no longer exist: take
  // the snapshot again before drawing.
  frame = scene.world.frame();
  animateRobot(frame, static_cast<float>(deltaTimeSeconds));
  {
    // CPU time only: OpenGL queues the drawing and the GPU does it later, so
    // this is the cost of building and sending the draw calls.
    const ScopedTimer timer(sections.renderSeconds);
    trails.record(frame);
    const SensorSpec sensor = sensorSpec();
    debugLinesFor(frame, trails, overlays, debugLines,
                  floorMap ? &*floorMap : nullptr, pathToClear(), &sensor);
    // The look can change at any time (P, a reset, a new scenario).
    renderer->setPixelHeight(pixelHeight);
    renderer->setShowGrid(showFloorGrid());
    renderer->draw(drawList(frame, scene, robot.pose()), debugLines,
                   camera.toCamera(), framebufferWidth, framebufferHeight);
    drawPanel(); // on top of the scene
  }
  glfwSwapBuffers(window);
  // The frame time is from the previous frame's start to this one's: what
  // the screen actually showed, waiting for the display included.
  profile.record(deltaTimeSeconds, sections);
}

void Application::animateRobot(const FrameSnapshot &frame, float seconds) {
  if (!frame.pusherId) {
    return;
  }
  const Object &blade = frame.objects[*frame.pusherId];
  robot.update(blade.velocity, blade.transform.rotation, isPushing(frame),
               seconds);
}

std::vector<std::string> Application::metricLines() {
  std::vector<std::string> lines;
  if (!floorMap) {
    return lines; // the demo scene: no map, no path
  }
  updateFloorMap(scene.world.frame());
  const OccupancyCounts cells = floorMap->counts();
  const auto percent = [&cells](std::size_t n) {
    return 100.0 * static_cast<double>(n) / static_cast<double>(cells.total());
  };
  char line[160];
  std::snprintf(line, sizeof(line),
                "occupancy  free %.1f%%, occupied %.1f%%, robot %.1f%%, "
                "cleared %.1f%% (%d x %d cells of %.2f m)",
                percent(cells.free), percent(cells.occupied),
                percent(cells.robot), percent(cells.cleared), floorMap->width(),
                floorMap->depth(), static_cast<double>(floorMap->cellSize()));
  lines.emplace_back(line);
  if (const PathSpec *path = pathToClear()) {
    lines.push_back(describeClearance( // P7.11
        path->name, floorMap->clearance(path->min, path->max)));
    for (const std::string &sample : pathTimeline.describe(1.0)) { // P7.13
      lines.push_back(sample);
    }
    const PathTimeline::Stretch flat = pathTimeline.longestFlat();
    std::snprintf(line, sizeof(line),
                  "flattest   %.2f s with no change in the path (%.2f s to "
                  "%.2f s)",
                  flat.length(), flat.fromSeconds, flat.toSeconds);
    lines.emplace_back(line);
  }
  lines.push_back(settling.describe());                     // P7.12
  for (const std::string &metric : runMetrics.describe()) { // P7.15
    lines.push_back(metric);
  }
  return lines;
}

MetadataInput Application::metadataInput() const {
  // Everything a tool needs to read this run's exports (P9.8).
  MetadataInput input;
  input.scenarioName = scenario ? scenario->name : "Demo scene";
  input.seed = scenario ? scenario->seed : 0;
  input.objects = scene.world.objects();
  if (scenario) {
    input.robot = scenario->pusher;
    input.physicsEngine =
        scenario->engine == PhysicsEngine::Mujoco ? "mujoco" : "box";
    input.sensor = sensorOf(*scenario);
  }
  input.robotModel = scene.drawRobot;
  input.timestepSeconds = scene.world.timestepSeconds();
  input.frameCount = scene.world.tick();
  if (floorMap) {
    input.grid =
        GridInfo{floorMap->cellSize(), floorMap->origin().x,
                 floorMap->origin().y, floorMap->width(), floorMap->depth()};
  }
  input.buildType = std::string(buildKind());
  input.version = std::string(versionString());
  return input;
}

bool Application::saveMetadata() {
  if (!metadataPath) {
    return true;
  }
  MetadataInput input = metadataInput();
  const auto add = [&input](const std::optional<std::filesystem::path> &path,
                            const char *kind, const char *format) {
    if (path) {
      input.outputs.push_back({kind, path->string(), format});
    }
  };
  add(sensorPath, "rgb",
      sensorPath && sensorPath->extension() == ".png" ? "png" : "ppm");
  const auto exact = [](const std::optional<std::filesystem::path> &path) {
    return path && path->extension() == ".png" ? "png16" : "pgm16";
  };
  add(depthPath, "depth", exact(depthPath));
  if (depthPath) {
    add(std::filesystem::path(*depthPath).replace_extension(".preview.png"),
        "depth_preview", "png");
  }
  add(idsPath, "object_id", exact(idsPath));
  if (idsPath) {
    add(std::filesystem::path(*idsPath).replace_extension(".preview.png"),
        "object_id_preview", "png");
  }
  add(occupancyPath, "occupancy", "png");
  add(heatmapPath, "contact_heatmap", "png");
  add(posesPath, "poses", "json");
  add(contactsPath, "contacts", "json");
  try {
    writeText(*metadataPath, metadataJson(input));
  } catch (const std::runtime_error &error) {
    std::cerr << "Cannot write the metadata: " << error.what() << "\n";
    return false;
  }
  std::printf("metadata   %s (%zu outputs listed)\n",
              metadataPath->string().c_str(), input.outputs.size());
  return true;
}

bool Application::saveFrameJson() {
  // The frame as it is now (P9.7): every object's pose and every contact.
  const FrameSnapshot frame = scene.world.frame();
  try {
    if (posesPath) {
      writeText(*posesPath, posesJson(frame));
      std::printf("poses      %s (%zu objects, frame %llu)\n",
                  posesPath->string().c_str(), frame.objects.size(),
                  static_cast<unsigned long long>(frame.tick));
    }
    if (contactsPath) {
      writeText(*contactsPath, contactsJson(frame));
      std::printf("contacts   %s (%zu contacts, frame %llu)\n",
                  contactsPath->string().c_str(), frame.contacts.size(),
                  static_cast<unsigned long long>(frame.tick));
    }
  } catch (const std::runtime_error &error) {
    std::cerr << "Cannot write the frame's JSON: " << error.what() << "\n";
    return false;
  }
  return true;
}

bool Application::saveHeatmap() {
  if (!heatmapPath) {
    return true;
  }
  if (!heatmap) {
    std::cerr << "--heatmap needs a scenario: the demo scene has no map\n";
    return false;
  }
  try {
    savePng(heatmapImage(*heatmap), *heatmapPath);
  } catch (const ImageError &error) {
    std::cerr << "Cannot write the contact heatmap: " << error.what() << "\n";
    return false;
  }
  std::printf("heatmap    %s (%d x %d cells; hottest %.2f N s, all %.2f N s)"
              "\n",
              heatmapPath->string().c_str(), heatmap->width(), heatmap->depth(),
              heatmap->largest(), heatmap->total());
  return true;
}

bool Application::saveOccupancy() {
  if (!occupancyPath) {
    return true;
  }
  if (!floorMap) {
    std::cerr << "--occupancy needs a scenario: the demo scene has no floor "
                 "map\n";
    return false;
  }
  // The core grid straight to a PNG (P9.5): no OpenGL, so it works headless.
  updateFloorMap(scene.world.frame());
  try {
    savePng(occupancyImage(*floorMap, OccupancyMoment::Now), *occupancyPath);
  } catch (const ImageError &error) {
    std::cerr << "Cannot write the occupancy map: " << error.what() << "\n";
    return false;
  }
  std::printf("occupancy  %s (%d x %d cells of %.2f m, north at the top)\n",
              occupancyPath->string().c_str(), floorMap->width(),
              floorMap->depth(), static_cast<double>(floorMap->cellSize()));
  return true;
}

std::optional<std::uint64_t> Application::scriptedRunTicks() const {
  return scenario ? runTicks(*scenario) : std::nullopt;
}

std::unique_ptr<InputSource> Application::liveCommands() {
  if (replay) { // a replay drives the robot from the file
    return std::make_unique<ReplayInput>(replay->commands);
  }
  auto keyboard = std::make_unique<KeyboardInput>(window);
  if (scenario && !scenario->drive.empty()) {
    // The scenario's drive, until an arrow key takes over (P7.14).
    return std::make_unique<TakeoverInput>(scriptedCommands(),
                                           std::move(keyboard));
  }
  return keyboard;
}

void Application::checkScriptedRun() {
  const auto *takeover = dynamic_cast<const TakeoverInput *>(commands.get());
  if (takeover == nullptr) {
    return;
  }
  if (takeover->takenOverAt() && !announcedTakeover) {
    announcedTakeover = true;
    std::cout << "You took over at tick " << *takeover->takenOverAt()
              << ": the rest of this run is yours, so its numbers won't "
                 "match the scripted run (R starts it again)\n";
  }
  const std::optional<std::uint64_t> end = scriptedRunTicks();
  if (!end || reportedRun || takeover->takenOverAt() ||
      scene.world.tick() < *end) {
    return;
  }
  reportedRun = true;
  std::cout << "Scripted run finished at tick " << scene.world.tick() << " ("
            << scene.world.frame().timeSeconds << " s):\n";
  for (const std::string &line : metricLines()) {
    std::cout << line << "\n";
  }
  std::cout << "state hash " << hashText(hashState(scene.world.state()))
            << "\n";
  if (!pause.isPaused()) {
    pause.togglePause();
    std::cout << "Paused: Space to carry on, R to run it again\n";
  }
}

void Application::restartMeasurements() {
  const double now = scene.world.frame().timeSeconds;
  settling.reset();
  settling.record(scene.world.objects(), now);
  runMetrics.reset();
  runMetrics.record(scene.world.objects(), scene.world.contacts(), now);
  if (heatmap) {
    heatmap->clear();
  }
  pathTimeline.clear();
  samplePath();
}

void Application::samplePath() {
  const PathSpec *path = pathToClear();
  const double now = scene.world.frame().timeSeconds;
  if (path == nullptr || !floorMap || !pathTimeline.due(now)) {
    return;
  }
  updateFloorMap(scene.world.frame());
  pathTimeline.record(now, floorMap->clearance(path->min, path->max));
}

const PathSpec *Application::pathToClear() const {
  return scenario && scenario->path ? &*scenario->path : nullptr;
}

void Application::updateFloorMap(const FrameSnapshot &frame) {
  if (floorMap) {
    floorMap->update(frame.objects, frame.pusherId);
  }
}

void Application::timedStep(const InputCommand &command,
                            FrameSections &sections) {
  if (recording) {
    recording->addCommand(command);
  }
  {
    const ScopedTimer timer(sections.simulationSeconds);
    scene.world.step(command);
  }
  settling.record(scene.world.objects(), scene.world.frame().timeSeconds);
  runMetrics.record(scene.world.objects(), scene.world.contacts(),
                    scene.world.frame().timeSeconds);
  if (heatmap) {
    heatmap->add(scene.world.contacts()); // P9.6
  }
  samplePath();
  // Checkpoints (P6.5): kept when recording, compared when replaying.
  if (recording) {
    recording->addCheckpoint(scene.world);
  }
  if (replay) {
    keyframes.capture(scene.world); // every 120th tick
  }
  if (verifier) {
    if (const auto mismatch = verifier->check(scene.world)) {
      std::cerr << "warning: the replay no longer matches the recording at "
                << "tick " << mismatch->tick << " (recorded "
                << hashText(mismatch->expected) << ", now "
                << hashText(mismatch->actual) << ")\n";
    }
  }
  if (const std::optional<StepTimings> parts = scene.world.lastStepTimings()) {
    sections.broadphaseSeconds += parts->broadphaseSeconds;
    sections.contactSeconds += parts->contactSeconds;
    sections.phasesMeasured = true;
  }
}

SensorCapture Application::captureSensor(bool withDepth, bool withIds) {
  // The sensor (P9.1): its own camera and image size, drawn into its own
  // framebuffer, so the window's size and view don't matter. A sensor sees
  // the scene, not our debug drawing, and at full resolution.
  const SensorSpec sensor = sensorSpec();
  SensorCapture capture;
  OffscreenTarget target(sensor.width, sensor.height);
  target.bind();
  const int pixelLook = renderer->pixelLook();
  renderer->setPixelHeight(0);
  renderer->setShowGrid(false);
  const DebugLines none;
  const std::vector<DrawItem> items =
      drawList(scene.world.frame(), scene, robot.pose());
  renderer->draw(items, none, sensorCamera(sensor), sensor.width,
                 sensor.height);
  renderer->setPixelHeight(pixelLook);
  renderer->setShowGrid(showFloorGrid());
  // RGBA, then turned the right way up (P9.2): OpenGL's first row is the
  // bottom of the picture, a PNG's is the top.
  std::vector<std::uint8_t> pixels(static_cast<std::size_t>(sensor.width) *
                                   static_cast<std::size_t>(sensor.height) * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, sensor.width, sensor.height, GL_RGBA, GL_UNSIGNED_BYTE,
               pixels.data());
  capture.picture = fromBottomUpRows(sensor.width, sensor.height, pixels);
  if (withDepth) { // P9.3: the depth buffer, 0 to 1, as drawn
    std::vector<float> depthBuffer(static_cast<std::size_t>(sensor.width) *
                                   static_cast<std::size_t>(sensor.height));
    glReadPixels(0, 0, sensor.width, sensor.height, GL_DEPTH_COMPONENT,
                 GL_FLOAT, depthBuffer.data());
    capture.depth = depthFromBuffer(sensor.width, sensor.height, depthBuffer,
                                    sensor.nearMetres, sensor.farMetres);
  }
  if (withIds) { // P9.4: which object each pixel shows
    OffscreenTarget idTarget(sensor.width, sensor.height,
                             OffscreenTarget::Kind::Ids);
    idTarget.bind();
    renderer->drawIds(items, sensorCamera(sensor), sensor.width, sensor.height);
    std::vector<std::uint32_t> ids(static_cast<std::size_t>(sensor.width) *
                                   static_cast<std::size_t>(sensor.height));
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, sensor.width, sensor.height, GL_RED_INTEGER,
                 GL_UNSIGNED_INT, ids.data());
    capture.ids = idsFromBuffer(sensor.width, sensor.height, ids);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return capture;
}

SensorSpec Application::sensorSpec() const {
  return scenario ? sensorOf(*scenario) : SensorSpec{};
}

bool Application::saveSensorFrame(const std::filesystem::path &path) {
  const SensorSpec sensor = sensorSpec();
  const SensorCapture capture =
      captureSensor(depthPath.has_value(), idsPath.has_value());
  if (depthPath) {
    const DepthImage &depth = *capture.depth;
    std::filesystem::path preview = *depthPath;
    preview.replace_extension(".preview.png");
    try {
      // The same millimetres either way: a 16-bit PNG (P9.9) or PGM.
      if (depthPath->extension() == ".png") {
        saveDepthPng16(depth, *depthPath);
      } else {
        savePgm16(depth, *depthPath);
      }
      if (writePreviews) {
        savePng(depthPreview(depth), preview);
      }
    } catch (const ImageError &error) {
      std::cerr << "Cannot write the depth image: " << error.what() << "\n";
      return false;
    }
    std::printf("depth      %s (millimetres)%s%s\n",
                depthPath->string().c_str(), writePreviews ? " and " : "",
                writePreviews ? preview.string().c_str() : "");
  }
  try {
    if (path.extension() == ".png") {
      savePng(capture.picture, path);
    } else {
      savePpm(capture.picture, path);
    }
  } catch (const ImageError &error) {
    std::cerr << "Cannot write the sensor image: " << error.what() << "\n";
    return false;
  }
  if (idsPath) {
    const IdImage &mask = *capture.ids;
    std::filesystem::path preview = *idsPath;
    preview.replace_extension(".preview.png");
    try {
      if (idsPath->extension() == ".png") {
        saveIdPng16(mask, *idsPath);
      } else {
        saveIdPgm(mask, *idsPath);
      }
      if (writePreviews) {
        savePng(idPreview(mask), preview);
      }
    } catch (const ImageError &error) {
      std::cerr << "Cannot write the object-ID mask: " << error.what() << "\n";
      return false;
    }
    std::printf("ids        %s (object id + 1; 0 = nothing)%s%s\n",
                idsPath->string().c_str(), writePreviews ? " and " : "",
                writePreviews ? preview.string().c_str() : "");
  }
  std::printf("sensor     %s (%d x %d)\n", path.string().c_str(), sensor.width,
              sensor.height);
  return true;
}

void Application::updateSensorView(bool always) {
  if (!overlays.isOn(Overlay::Sensor) || !panelStarted) {
    sensorTexture.reset();
    return;
  }
  // In the window, 10 pictures a second, a common rate for depth cameras
  // and lidars: each one waits for the GPU, which would slow every frame.
  const auto now = std::chrono::steady_clock::now();
  if (!always && sensorTexture &&
      now - lastSensorView < std::chrono::milliseconds(100)) {
    return;
  }
  lastSensorView = now;
  // The sensor's outputs live (P9.10): drawn and read back like an export,
  // turned into a picture, and uploaded for the window. Read back only what
  // the mode needs: each read waits for the GPU to finish.
  const auto start = now;
  SensorCapture capture = captureSensor(sensorMode == SensorMode::Depth,
                                        sensorMode == SensorMode::ObjectIds);
  Image shown;
  switch (sensorMode) {
  case SensorMode::Camera:
    shown = std::move(capture.picture);
    break;
  case SensorMode::Depth:
    shown = depthPreview(*capture.depth);
    break;
  case SensorMode::ObjectIds:
    shown = idPreview(*capture.ids);
    break;
  case SensorMode::Contacts:
    shown = std::move(capture.picture);
    markContacts(shown, sensorSpec(), scene.world.contacts());
    break;
  }
  sensorTexture.emplace(shown);
  sensorViewSeconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
          .count();
}

BenchmarkInfo Application::benchmarkInfo(const char *mode, bool drawn) const {
  BenchmarkInfo info;
  info.scenario = scenario ? scenario->name : "Demo scene";
  info.seed = scenario ? scenario->seed : 0;
  info.engine =
      scenario && scenario->engine == PhysicsEngine::Mujoco ? "mujoco" : "box";
  info.mode = mode;
  info.buildType = std::string(buildKind());
  info.hardware = cpuName();
  if (drawn) {
    const auto *gpu = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    info.hardware += std::string("; ") + (gpu != nullptr ? gpu : "GPU?");
  }
  return info;
}

int Application::runBenchmark(std::int64_t ticks, std::int64_t warmup,
                              bool draw) {
  // Drawing benchmarks draw every tick into an offscreen framebuffer in a
  // hidden window: nothing appears, no vsync waits (nothing is swapped to a
  // screen), and glFinish makes each frame wait for the GPU, so the frame
  // time includes the GPU's work, not just queuing it.
  if (draw && !startup(false)) {
    return 1;
  }
  constexpr int kWidth = 1280;
  constexpr int kHeight = 720;
  std::optional<OffscreenTarget> target;
  if (draw) {
    target.emplace(kWidth, kHeight);
    renderer->setPixelHeight(pixelHeight);
  }
  const std::unique_ptr<InputSource> drive = scriptedCommands();
  BenchmarkRecorder recorder(static_cast<std::uint64_t>(warmup));
  const auto wallStart = std::chrono::steady_clock::now();
  for (std::int64_t i = 0; i < warmup + ticks; ++i) {
    const auto frameStart = std::chrono::steady_clock::now();
    BenchmarkSample sample;
    {
      // The step alone: no recording, replay checks or scenario metrics, so
      // the benchmark times the simulation and nothing else.
      const ScopedTimer timer(sample.sections.simulationSeconds);
      scene.world.step(drive->commandFor(scene.world.tick()));
    }
    if (const auto parts = scene.world.lastStepTimings()) {
      sample.sections.broadphaseSeconds = parts->broadphaseSeconds;
      sample.sections.contactSeconds = parts->contactSeconds;
      sample.sections.phasesMeasured = true;
    }
    if (draw) {
      const ScopedTimer timer(sample.sections.renderSeconds);
      const FrameSnapshot frame = scene.world.frame();
      animateRobot(frame, scene.world.timestepSeconds());
      debugLinesFor(frame, trails, overlays, debugLines);
      target->bind();
      renderer->draw(drawList(frame, scene, robot.pose()), debugLines,
                     camera.toCamera(), kWidth, kHeight);
      glFinish();
      sample.drawCalls = renderer->lastDrawCalls();
    }
    const std::chrono::duration<double> frameTime =
        std::chrono::steady_clock::now() - frameStart;
    sample.frameSeconds = frameTime.count();
    // Counting work, after the frame's clock has stopped.
    sample.tick = scene.world.tick();
    for (const Object &object : scene.world.objects()) {
      sample.activeObjects +=
          !object.isStatic && !object.isKinematic && !object.isSleeping;
    }
    // Pairs, not contact points: MuJoCo reports several points per pair.
    sample.contacts =
        countPairs(scene.world.objects(), scene.world.contacts()).all;
    sample.candidatePairs = scene.world.frame().candidatePairs;
    recorder.record(sample);
  }
  const std::chrono::duration<double> wall =
      std::chrono::steady_clock::now() - wallStart;

  std::printf("benchmark  %s, %s, %s\n",
              scenario ? scenario->name.c_str() : "Demo scene",
              draw ? "drawn offscreen at 1280 x 720" : "simulation only",
              std::string(versionString()).c_str());
  std::printf("ticks      %zu measured after %llu warm-up ticks (%.2f s "
              "wall time in all)\n",
              recorder.samples().size(),
              static_cast<unsigned long long>(recorder.discarded()),
              wall.count());
  std::printf("frame      %.3f ms on average (%.0f frames per second)\n",
              recorder.meanFrameSeconds() * 1000.0,
              recorder.meanFrameSeconds() > 0.0
                  ? 1.0 / recorder.meanFrameSeconds()
                  : 0.0);
  std::printf("simulation %.3f ms on average\n",
              recorder.meanSimulationSeconds() * 1000.0);
  if (!recorder.samples().empty()) { // P8.4
    for (const std::string &line : describe(summarise(recorder.samples()))) {
      std::printf("%s\n", line.c_str());
    }
  }
  // The same scenario and ticks give the same world as any other run: the
  // benchmark measures the real thing.
  std::printf("state hash %s\n",
              hashText(hashState(scene.world.state())).c_str());
  int result = 0;
  if (csvPath || summaryPath) {
    const BenchmarkInfo info = benchmarkInfo(draw ? "drawn" : "headless", draw);
    const auto save = [&result](const std::filesystem::path &path,
                                const auto &write) {
      std::ofstream file(path);
      write(file);
      file.close();
      if (file.fail()) {
        std::cerr << "Cannot write " << path << "\n";
        result = 1;
      } else {
        std::printf("wrote      %s\n", path.string().c_str());
      }
    };
    if (csvPath) { // every frame (P8.3)
      save(*csvPath, [&](std::ostream &out) {
        writeBenchmarkCsv(out, info, recorder.samples());
      });
    }
    if (summaryPath && !recorder.samples().empty()) { // one row (P8.5)
      std::size_t objects = 0;
      for (const Object &object : scene.world.objects()) {
        objects += !object.isStatic && !object.isKinematic;
      }
      save(*summaryPath, [&](std::ostream &out) {
        writeSummaryCsv(out, info, objects, summarise(recorder.samples()));
      });
    }
  }
  if (draw) {
    shutdown();
  }
  return result;
}

void Application::shutdown() {
  // Delete GPU objects while the OpenGL context still exists.
  stopPanel();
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

void Application::startPanel() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr; // don't save window positions to a file
  ImGui::StyleColorsDark();
  // true: ImGui adds its own GLFW callbacks and passes events on to ours.
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 330 core");
  panelStarted = true;
}

void Application::stopPanel() {
  if (!panelStarted) {
    return;
  }
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  panelStarted = false;
}

void Application::updatePanel(const FrameSnapshot &frame, bool fixedSize) {
  if (!panelStarted) {
    return;
  }
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  if (fixedSize) {
    // Screenshots are 1280 x 720 pixels whatever the screen's pixel density.
    ImGui::GetIO().DisplaySize = {1280.0F, 720.0F};
    ImGui::GetIO().DisplayFramebufferScale = {1.0F, 1.0F};
  }
  ImGui::NewFrame();

  PanelInfo info;
  info.scenarioName = scenario ? scenario->name : "Demo scene";
  if (replay) {
    info.scenarioName += "   (replay)";
    ReplayStatus status;
    status.tick = frame.tick;
    status.length = replay->tickCount();
    status.ticksPerSecond = static_cast<std::uint64_t>(
        std::lround(1.0 / scene.world.timestepSeconds()));
    status.keyframes = keyframes.count();
    status.checkpointsReached = verifier->checkedCount();
    status.checkpoints = verifier->total();
    if (const auto &mismatch = verifier->firstMismatch()) {
      status.differsFrom = mismatch->tick;
    }
    info.replay = status;
  }
  info.tick = frame.tick;
  info.timeSeconds = frame.timeSeconds;
  info.objectCount = frame.objects.size();
  info.stateHash = hashState(scene.world.state());
  // A video's pictures take longer to save than to draw: show the drawing.
  info.framesPerSecond = shownFrameSeconds && *shownFrameSeconds > 0.0
                             ? static_cast<float>(1.0 / *shownFrameSeconds)
                             : ImGui::GetIO().Framerate;
  info.paused = pause.isPaused();
  info.cameras = &cameraPresets;
  info.overlays = overlays;
  info.contacts = frame.contacts;
  info.profile = &profile;
  info.candidatePairs = frame.candidatePairs;
  info.hasBroadphase = frame.gridCellSize > 0.0F;
  if (const auto *takeover =
          dynamic_cast<const TakeoverInput *>(commands.get())) {
    info.drive = takeover->takenOverAt()
                     ? "you (took over at tick " +
                           std::to_string(*takeover->takenOverAt()) + ")"
                     : "the scenario's script (arrow keys take over)";
  }
  info.settling = settling.describe().substr(11); // without "settling   "
  if (scenario) {
    info.metrics = runMetrics.describe();
  }
  if (floorMap) {
    // Two small pictures, uploaded again each frame (80 x 80 pixels: far
    // cheaper than anything else drawn).
    mapNow.emplace(occupancyImage(*floorMap, OccupancyMoment::Now));
    mapStart.emplace(occupancyImage(*floorMap, OccupancyMoment::Start));
    OccupancyPanel &map = info.occupancy.emplace();
    map.startTexture = mapStart->id();
    map.nowTexture = mapNow->id();
    map.width = floorMap->width();
    map.depth = floorMap->depth();
    map.counts = floorMap->counts();
    if (const PathSpec *path = pathToClear()) {
      info.occupancy->path = describeClearance(
          path->name, floorMap->clearance(path->min, path->max));
      for (const PathTimeline::Sample &sample : pathTimeline.all()) {
        info.occupancy->freeOverTime.push_back(sample.freePercent);
        info.occupancy->clearedOverTime.push_back(sample.clearedPercent);
      }
    }
  }
  info.expanded = panelExpanded;
  info.openSections = panelSections;
  if (sensorTexture) { // P9.10
    const SensorSpec sensor = sensorSpec();
    info.sensor =
        SensorViewPanel{sensorTexture->id(), sensor.width, sensor.height,
                        sensorMode, sensorViewSeconds * 1000.0};
  }
  const ContactGroups groups = findContactGroups(frame.objects, frame.contacts);
  info.groupCount = groups.groupCount;
  info.largestGroup = groups.largestGroup;
  const PanelActions actions = drawControlPanel(info);

  // Object ids over the scene, projected with the same camera, at the size
  // ImGui draws at (window units, not framebuffer pixels).
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const Camera view = camera.toCamera();
  const glm::mat4 viewProjection =
      projectionMatrix(view, static_cast<int>(display.x),
                       static_cast<int>(display.y)) *
      viewMatrix(view);
  if (overlays.isOn(Overlay::Labels)) {
    drawScreenLabels(objectLabels(frame.objects, viewProjection, view.position,
                                  display.x, display.y));
  }

  if (actions.togglePause) {
    pause.togglePause();
  }
  if (actions.step) {
    pause.requestSingleStep();
  }
  if (actions.reset) {
    resetScene();
  }
  if (actions.sensorMode) {
    sensorMode = *actions.sensorMode; // drawn from the next frame
  }
  sensorImageRect = actions.sensorImage;
  if (actions.toggleOverlay) {
    overlays.toggle(*actions.toggleOverlay);
  }
  if (actions.seek) {
    seekReplay(*actions.seek);
  }
  if (actions.cameraPreset >= 0) {
    applyCamera(cameraPresets[static_cast<std::size_t>(actions.cameraPreset)]);
  }
}

void Application::drawPanel() {
  if (!panelStarted) {
    return;
  }
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void Application::updateCamera() {
  // Dragging or scrolling over the panel is for the panel, not the camera.
  if (panelStarted && ImGui::GetIO().WantCaptureMouse) {
    return;
  }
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
