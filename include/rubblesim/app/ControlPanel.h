#pragma once

#include "rubblesim/profiling/FrameProfile.h"
#include "rubblesim/rendering/Overlays.h"
#include "rubblesim/rendering/ScreenLabels.h"
#include "rubblesim/rendering/SensorView.h"
#include "rubblesim/replay/Timeline.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Occupancy.h"
#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// Where a replay is, for its controls (P6.8).
struct ReplayStatus {
  std::uint64_t tick = 0;
  std::uint64_t length = 0;           // recorded ticks
  std::uint64_t ticksPerSecond = 120; // for the one-second jumps
  std::size_t keyframes = 0;
  std::size_t checkpointsReached = 0;
  std::size_t checkpoints = 0;
  std::optional<std::uint64_t> differsFrom; // the first mismatching tick
};

// The floor map's section (P7.10): its two pictures (OpenGL texture names),
// before and now, and how many cells are in each state now.
struct OccupancyPanel {
  unsigned int startTexture = 0;
  unsigned int nowTexture = 0;
  int width = 0; // cells
  int depth = 0;
  OccupancyCounts counts;
  // The scenario's path to clear and how clear it is (P7.11).
  std::optional<std::string> path;
  // The path's free share over time, oldest first (P7.13).
  std::vector<float> freeOverTime;
  std::vector<float> clearedOverTime;
};

// The sensor window (P9.10): the live picture (an OpenGL texture name), its
// size in pixels, which output it shows, and what drawing it cost.
struct SensorViewPanel {
  unsigned int texture = 0;
  int width = 0;
  int height = 0;
  SensorMode mode = SensorMode::Camera;
  double milliseconds = 0.0;
};

// Where a picture was drawn on screen, in window units.
struct ScreenRect {
  float x = 0.0F;
  float y = 0.0F;
  float width = 0.0F;
  float height = 0.0F;
};

// What the control panel shows this frame.
struct PanelInfo {
  std::string scenarioName;
  std::uint64_t tick = 0;
  double timeSeconds = 0.0;
  std::size_t objectCount = 0;
  std::uint64_t stateHash = 0;      // the world state's fingerprint (P6.1)
  std::string settling;             // when things moved and settled (P7.12)
  std::string drive;                // who drives: a script or you (P7.14)
  std::vector<std::string> metrics; // the run's measurements (P7.15)
  float framesPerSecond = 0.0F;
  bool paused = false;
  const std::vector<CameraSpec> *cameras = nullptr;
  // The last step's contacts, listed in the panel (P5.6), and the touching
  // groups they make (findContactGroups).
  std::span<const Contact> contacts;
  std::size_t groupCount = 0;
  std::size_t largestGroup = 0;
  OverlaySettings overlays; // which debug overlays are on (P5.9)
  // Where the time goes (P5.10): the recent frames' timings, and the
  // broadphase's candidate pairs (only engines with our grid have them).
  const FrameProfile *profile = nullptr;
  std::optional<ReplayStatus> replay;      // only while replaying
  std::optional<OccupancyPanel> occupancy; // scenarios only
  std::optional<SensorViewPanel> sensor;   // while its overlay is on
  // Every section open at its full size (--expand-panel), rather than the
  // compact panel (P10.1).
  bool expanded = false;
  // The sections that start open, if given (--panel-sections, P10.4):
  // replay, contacts, floor, timing, metrics, overlays, keys.
  std::optional<std::vector<std::string>> openSections;
  std::size_t candidatePairs = 0;
  bool hasBroadphase = false;
};

// What the user clicked this frame. The panel only reports; the application
// decides what to do, so the panel never touches the world.
struct PanelActions {
  bool togglePause = false;
  bool step = false;
  bool reset = false;
  int cameraPreset = -1;                 // index into PanelInfo::cameras, or -1
  std::optional<Overlay> toggleOverlay;  // a checkbox was clicked
  std::optional<std::uint64_t> seek;     // jump the replay to this tick
  std::optional<SensorMode> sensorMode;  // a sensor view was chosen
  std::optional<ScreenRect> sensorImage; // where its picture went
};

// Draws the panel with Dear ImGui. Call between ImGui::NewFrame() and
// ImGui::Render().
PanelActions drawControlPanel(const PanelInfo &info);

// Draws text labels over the scene (P5.7), behind the panel's windows: each
// on a small dark box so it reads over any background, with its bottom
// centre just above its pixel. Same timing as drawControlPanel.
void drawScreenLabels(std::span<const ScreenLabel> labels);

} // namespace rubblesim
