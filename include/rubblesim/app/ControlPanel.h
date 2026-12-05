#pragma once

#include "rubblesim/profiling/FrameProfile.h"
#include "rubblesim/rendering/Overlays.h"
#include "rubblesim/rendering/ScreenLabels.h"
#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// What the control panel shows this frame.
struct PanelInfo {
  std::string scenarioName;
  std::uint64_t tick = 0;
  double timeSeconds = 0.0;
  std::size_t objectCount = 0;
  std::uint64_t stateHash = 0; // the world state's fingerprint (P6.1)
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
  std::size_t candidatePairs = 0;
  bool hasBroadphase = false;
};

// What the user clicked this frame. The panel only reports; the application
// decides what to do, so the panel never touches the world.
struct PanelActions {
  bool togglePause = false;
  bool step = false;
  bool reset = false;
  int cameraPreset = -1;                // index into PanelInfo::cameras, or -1
  std::optional<Overlay> toggleOverlay; // a checkbox was clicked
};

// Draws the panel with Dear ImGui. Call between ImGui::NewFrame() and
// ImGui::Render().
PanelActions drawControlPanel(const PanelInfo &info);

// Draws text labels over the scene (P5.7), behind the panel's windows: each
// on a small dark box so it reads over any background, with its bottom
// centre just above its pixel. Same timing as drawControlPanel.
void drawScreenLabels(std::span<const ScreenLabel> labels);

} // namespace rubblesim
