// tellt he compiler to include this file only once in each source file that
// uses it
#pragma once

// cpp time tools
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "rubblesim/app/ControlPanel.h"
#include "rubblesim/app/DemoScene.h"
#include "rubblesim/app/Input.h"
#include "rubblesim/export/ExportStats.h"
#include "rubblesim/export/Metadata.h"
#include "rubblesim/profiling/BenchmarkCsv.h"
#include "rubblesim/profiling/FrameProfile.h"
#include "rubblesim/rendering/Depth.h"
#include "rubblesim/rendering/IdMask.h"
#include "rubblesim/rendering/OrbitCamera.h"
#include "rubblesim/rendering/Renderer.h"
#include "rubblesim/rendering/RobotAnimator.h"
#include "rubblesim/rendering/SensorView.h"
#include "rubblesim/rendering/Texture.h"
#include "rubblesim/replay/Keyframes.h"
#include "rubblesim/replay/Player.h"
#include "rubblesim/replay/Recording.h"
#include "rubblesim/replay/Timeline.h"
#include "rubblesim/sim/ContactHeatmap.h"
#include "rubblesim/sim/FixedStepClock.h"
#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/PathTimeline.h"
#include "rubblesim/sim/PauseControl.h"
#include "rubblesim/sim/RunMetrics.h"
#include "rubblesim/sim/Settling.h"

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
// One moment through the sensor (P9.1 to P9.4).
struct SensorCapture {
  Image picture;
  std::optional<DepthImage> depth;
  std::optional<IdImage> ids;
};

// Checks an export folder (P9.11) and prints what it found. Returns the exit
// code: 0 if everything is valid. Needs no window.
int checkExport(const std::filesystem::path &folder);

class Application {
public:
  Application();
  int run();

  // Where the camera starts, around its usual target.
  void setView(float yawRadians, float pitchRadians, float distance);
  // Starts at the scene's camera preset with this name (--camera, P10.4);
  // false, naming the presets, if there is none.
  bool useCamera(std::string_view name);

  // Replaces the demo scene with a scenario file's, and starts at its first
  // camera. Prints the problem and returns false if the file has an error.
  // seed, if given, replaces the file's seed.
  bool loadScenario(const std::filesystem::path &path,
                    std::optional<std::uint64_t> seed = std::nullopt);

  // Plays a recording (P6.4): builds its scene and steers the robot with its
  // commands, in the window, headless or in screenshots, stopping at its end.
  // Warns if the scene doesn't start as recorded. False if it can't be read.
  bool loadReplay(const std::filesystem::path &path);
  // How many ticks the replay holds; 0 if not replaying.
  std::uint64_t replayLength() const;
  // After a headless run or before a screenshot, jump the replay to `tick`
  // (P6.8, --seek), the way the timeline does. Several jumps happen in the
  // order given (P6.9).
  void seekAfterRun(std::uint64_t tick) { seekTargets.push_back(tick); }

  // Runs the simulation for `ticks` ticks with no window at all, steered by
  // the demo drive (or the replay), and prints a summary. Returns the exit
  // code.
  int runHeadless(std::int64_t ticks);

  // Builds the scene twice and runs both for `ticks` ticks with the demo
  // drive's commands, comparing their state hashes every tick (P6.2).
  // Prints the result; returns 0 if they never differed, 1 if they did.
  int checkDeterminism(std::int64_t ticks);

  // The benchmark (P8.2): `warmup` ticks, dropped, then `ticks` measured,
  // with the scenario's drive. `draw`: each tick is a frame drawn offscreen
  // (hidden window, no vsync, waiting for the GPU); otherwise the
  // simulation only, with no window at all.
  int runBenchmark(std::int64_t ticks, std::int64_t warmup, bool draw);
  // Where runBenchmark writes its samples as CSV (P8.3), if anywhere.
  void writeBenchmarkTo(std::filesystem::path path) {
    csvPath = std::move(path);
  }
  // With a screenshot, also save the sensor camera's view (P9.1).
  void saveSensorTo(std::filesystem::path path) {
    sensorPath = std::move(path);
  }
  // With it, the sensor's depth in millimetres (P9.3): a 16-bit PGM, and a
  // preview PNG beside it.
  void saveDepthTo(std::filesystem::path path) { depthPath = std::move(path); }
  // With it, the object-ID mask (P9.4): a 16-bit PGM of object id + 1 per
  // pixel, and a coloured preview beside it.
  void saveIdsTo(std::filesystem::path path) { idsPath = std::move(path); }
  // At the end of a headless run or with a screenshot: the floor map as a
  // PNG, one pixel per cell (P9.5).
  void saveOccupancyTo(std::filesystem::path path) {
    occupancyPath = std::move(path);
  }
  // metadata.json for the run's exports (P9.8).
  void saveMetadataTo(std::filesystem::path path) {
    metadataPath = std::move(path);
  }
  // Likewise the final frame's poses and contacts as JSON (P9.7).
  void savePosesTo(std::filesystem::path path) { posesPath = std::move(path); }
  void saveContactsTo(std::filesystem::path path) {
    contactsPath = std::move(path);
  }
  // Likewise the contact heatmap of the whole run (P9.6).
  void saveHeatmapTo(std::filesystem::path path) {
    heatmapPath = std::move(path);
  }
  // Where it writes its one-row summary (P8.5), if anywhere.
  void writeSummaryTo(std::filesystem::path path) {
    summaryPath = std::move(path);
  }

  // Records the run from now on (P6.3): the setup and every tick's command,
  // saved to `path` when the run ends. Reset starts the recording again.
  void recordTo(const std::filesystem::path &path);

  // Draws the control panel into screenshots too (for demo pictures).
  void showPanelInScreenshots() { panelInScreenshots = true; }
  // Every panel section open at full size, as before P10.1.
  void expandPanel() { panelExpanded = true; }
  // Exactly these panel sections start open (--panel-sections, P10.4).
  void openPanelSections(std::vector<std::string> sections) {
    panelSections = std::move(sections);
  }
  // Shows the sensor window (and its frustum) in this mode (P9.10).
  void showSensorView(SensorMode mode) {
    sensorMode = mode;
    overlays.set(Overlay::Sensor, true);
  }

  // A scripted run's length in ticks (the scenario's run_seconds), if any.
  std::optional<std::uint64_t> scriptedRunTicks() const;

  // The pixel look (P7.9): rows to draw the scene at, 0 for full
  // resolution (from --pixel; a scenario's "look" sets it too).
  void setPixelHeight(int rows) { pixelHeight = rows; }

  // Turns a debug overlay on or off (from --show / --hide).
  void setOverlay(Overlay overlay, bool on) { overlays.set(overlay, on); }

  // Draws one frame without showing a window, saves it as a PPM image and
  // returns the exit code (0 on success). For checking rendering automatically.
  // ticks: how many simulation steps to run before drawing.
  int saveScreenshot(const std::filesystem::path &path, int ticks = 0);

  // Runs the scenario or replay for `ticks` (default: the replay's length
  // or the scripted run's), drawing `fps` pictures per second of simulated
  // time offscreen into folder/frame_00000.png, ... for a video (P10.3).
  // Picture i is what a screenshot after i x (ticks per second / fps)
  // ticks would show. Returns the exit code; 2 if fps doesn't divide the
  // ticks per second or the folder already holds pictures.
  int saveVideo(const std::filesystem::path &folder,
                std::optional<std::uint64_t> ticks, int fps);

  // Runs the scenario (or replay) to the last of `frames`, saving every
  // output of each frame into the next root/scenario_NNNN folder in the
  // scope's layout, with metadata.json, replay.json and benchmark.csv
  // (P9.9). Draws offscreen; no window appears. Returns the exit code.
  int exportFrames(const std::filesystem::path &root,
                   std::span<const std::uint64_t> frames);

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

  void updateCamera();
  // Rebuilds the scene from the scenario (or the demo scene), back to tick 0.
  void resetScene();
  void applyCamera(const CameraSpec &view);
  // Dear ImGui: set up after the window, shut down before it goes.
  void startPanel();
  void stopPanel();
  // Describes this frame's panel and acts on its clicks; then draws it.
  void updatePanel(const FrameSnapshot &frame, bool fixedSize);
  void drawPanel();
  // Shows the tick, simulated time and pause state in the window title.
  void showStatus(const FrameSnapshot &frame);
  // Runs one world step, adding its time (and its parts') to `sections`.
  void timedStep(const InputCommand &command, FrameSections &sections);

  // stores whether the app should keep looping
  bool isRunning;
  GLFWwindow *window;

  // steady_clock is a clock from the cpp library
  // time_point stores one moment in time
  // previousFrameTime stores when the prev grame started
  std::chrono::steady_clock::time_point previousFrameTime;

  // Everything on the GPU. Empty until startup() creates it; reset before the
  // OpenGL context is destroyed.
  std::optional<Renderer> renderer;
  // Refilled every frame; kept so its memory is reused.
  DebugLines debugLines;
  TrajectoryTrails trails; // recent positions, for the trails overlay
  // The floor map (P7.10): built with the scene, updated before drawing.
  std::optional<OccupancyGrid> floorMap;
  std::optional<Texture> mapNow;   // its picture, for the panel
  std::optional<Texture> mapStart; // and as it was at the start
  void updateFloorMap(const FrameSnapshot &frame);
  SettleTimer settling;  // times chain reactions (P7.12)
  RunMetrics runMetrics; // counts, contacts, displacement, graph (P7.15)
  // Starts settling, the run metrics and the path timeline from the world
  // as it is now (after a reset or a replay jump).
  void restartMeasurements();
  // The run's measurements, the same lines in every mode (P7.14):
  // occupancy, the path and its timeline, settling.
  std::vector<std::string> metricLines();
  // The window's input: a replay, the scenario's drive with a takeover, or
  // the keyboard.
  std::unique_ptr<InputSource> liveCommands();
  // In the window: says when you take over; at the scripted run's end,
  // prints the metrics and pauses (once per run).
  void checkScriptedRun();
  bool reportedRun = false;
  std::optional<std::filesystem::path> csvPath;       // P8.3
  std::optional<std::filesystem::path> summaryPath;   // P8.5
  std::optional<std::filesystem::path> sensorPath;    // P9.1
  std::optional<std::filesystem::path> depthPath;     // P9.3
  std::optional<std::filesystem::path> idsPath;       // P9.4
  std::optional<std::filesystem::path> occupancyPath; // P9.5
  std::optional<std::filesystem::path> heatmapPath;   // P9.6
  std::optional<std::filesystem::path> posesPath;     // P9.7
  std::optional<std::filesystem::path> contactsPath;  // P9.7
  bool saveFrameJson();
  std::optional<std::filesystem::path> metadataPath; // P9.8
  bool saveMetadata();
  MetadataInput metadataInput() const; // all but the outputs
  // What a benchmark CSV's rows say they ran on; `drawn` adds the GPU.
  BenchmarkInfo benchmarkInfo(const char *mode, bool drawn) const;
  std::optional<ContactHeatmap> heatmap; // every step's pushes, added up
  bool saveHeatmap();
  // Saves the floor map if asked; false if it couldn't.
  bool saveOccupancy();
  // Draws the sensor's view offscreen and saves it as a PPM.
  bool saveSensorFrame(const std::filesystem::path &path);
  // The scenario's sensor, or the default one for the demo scene.
  SensorSpec sensorSpec() const;
  // Draws the sensor's view offscreen and reads it back: the picture, and
  // depth and ids if asked (each read waits for the GPU).
  // Draws the current moment offscreen to path, with the panel when it
  // was started; firstPanelFrame lays the panel out once before drawing.
  // drawSeconds receives the drawing's time (see saveFrame).
  bool drawStill(const std::filesystem::path &path, bool firstPanelFrame,
                 double *drawSeconds = nullptr);
  bool showFloorGrid() const;
  SensorCapture captureSensor(bool withDepth, bool withIds);
  // The sensor window's picture (P9.10), redrawn while its overlay is on:
  // every call if `always`, else at most 10 times a second.
  void updateSensorView(bool always);
  std::chrono::steady_clock::time_point lastSensorView;
  SensorMode sensorMode = SensorMode::Camera;
  std::optional<Texture> sensorTexture;
  double sensorViewSeconds = 0.0;            // what the last update cost
  std::optional<ScreenRect> sensorImageRect; // where the window drew it
  bool announcedTakeover = false;
  PathTimeline pathTimeline; // the path's clearance over time (P7.13)
  // Adds a sample to pathTimeline when one is due (updating the floor map).
  void samplePath();
  // The scenario's path to clear (P7.11), if it has one.
  const PathSpec *pathToClear() const;
  OverlaySettings overlays; // which debug overlays are on
  FrameProfile profile;     // where recent frames' time went (P5.10)
  RobotAnimator robot;      // how the robot model stands (P7.8)
  // Moves the robot's pose on by `seconds` from the pusher in `frame`.
  void animateRobot(const FrameSnapshot &frame, float seconds);
  // The simulation and how to colour it.
  Scene scene;
  // Decides how many simulation steps each frame runs.
  FixedStepClock clock;
  // Space pauses and resumes; N runs one tick while paused.
  PauseControl pause;
  // What the title shows, to skip retitling when nothing changed.
  std::uint64_t shownTenths = ~std::uint64_t{0};
  bool shownPaused = false;
  // Where each tick's command comes from: the keyboard, once the window exists.
  std::unique_ptr<InputSource> commands;

  Input input;
  OrbitCamera camera;

  // Where the scene came from, so Reset can rebuild it; empty for the demo.
  std::optional<Scenario> scenario;
  std::string scenarioText;  // the scenario file as loaded, for recordings
  std::string catalogueText; // the object catalogue it used (P7.5)
  // The recording in progress and where it goes (P6.3); empty if not asked.
  std::optional<Recording> recording;
  std::filesystem::path recordPath;
  // Saves the recording, if there is one, and says where. False on failure.
  bool finishRecording();
  // The recording being played (P6.4) and its checkpoint checks (P6.5);
  // empty when not replaying.
  std::optional<Recording> replay;
  std::optional<ReplayVerifier> verifier;
  // Snapshots of the replayed world every 120 ticks (P6.6), for jumping
  // around the timeline. Kept across resets: the replay is the same run.
  KeyframeStore keyframes;
  // The replay's commands, looked up by tick when jumping around.
  std::optional<ReplayInput> replayInput;
  std::vector<std::uint64_t> seekTargets; // --seek, in order
  // Moves the replay to `tick` (clamped to its length) through the
  // keyframes; returns what the jump did.
  SeekResult seekReplay(std::uint64_t tick);
  // Replay keys: arrows step a tick (a second with Shift), Home/End.
  void scrubWithKeys();
  // Makes `loaded` the scene's source, with the text it came from; `source`
  // names it in warnings.
  void useScenario(Scenario loaded, std::string text,
                   const std::string &source);
  // What steers the robot with no keyboard: the replay, or the demo drive.
  std::unique_ptr<InputSource> scriptedCommands() const;
  std::vector<CameraSpec> cameraPresets;
  bool panelStarted = false;
  bool panelInScreenshots = false;
  bool panelExpanded = false;
  std::optional<std::vector<std::string>> panelSections;
  // A video's last frame time (steps + drawing), shown as the panel's FPS.
  std::optional<double> shownFrameSeconds;
  // Depth and id previews (PNG for people) beside the exact files; an
  // export run (P9.9) leaves them out of its layout.
  bool writePreviews = true;
  std::filesystem::path replaySource; // the recording loaded, if any
  // Saves every output of the current frame into `folder` (P9.9), adding
  // each file's time and size to `timings` (P9.11).
  bool exportFrame(const std::filesystem::path &folder,
                   std::vector<ExportTiming> &timings);
  int pixelHeight = 0;   // the pixel look's rows; 0 for off
  int pixelOnRows = 240; // what P switches it to when it's off
};

} // namespace rubblesim
