#pragma once

#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <string>
#include <vector>

namespace rubblesim {

// What the control panel shows this frame.
struct PanelInfo {
  std::string scenarioName;
  std::uint64_t tick = 0;
  double timeSeconds = 0.0;
  std::size_t objectCount = 0;
  float framesPerSecond = 0.0F;
  bool paused = false;
  const std::vector<CameraSpec> *cameras = nullptr;
};

// What the user clicked this frame. The panel only reports; the application
// decides what to do, so the panel never touches the world.
struct PanelActions {
  bool togglePause = false;
  bool step = false;
  bool reset = false;
  int cameraPreset = -1; // index into PanelInfo::cameras, or -1
};

// Draws the panel with Dear ImGui. Call between ImGui::NewFrame() and
// ImGui::Render().
PanelActions drawControlPanel(const PanelInfo &info);

} // namespace rubblesim
