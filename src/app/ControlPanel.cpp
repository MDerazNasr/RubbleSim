#include "rubblesim/app/ControlPanel.h"

#include <imgui.h>

namespace rubblesim {

PanelActions drawControlPanel(const PanelInfo &info) {
  PanelActions actions;

  // Immediate mode: the whole panel is described again every frame, and each
  // widget function returns true on the frame it is clicked.
  ImGui::SetNextWindowPos({12.0F, 12.0F}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowBgAlpha(0.85F);
  ImGui::Begin("RubbleSim", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

  ImGui::TextUnformatted(info.scenarioName.c_str());
  ImGui::Separator();
  ImGui::Text("Tick     %llu", static_cast<unsigned long long>(info.tick));
  ImGui::Text("Time     %.2f s", info.timeSeconds);
  ImGui::Text("Objects  %zu", info.objectCount);
  ImGui::Text("FPS      %.0f (%.1f ms)", info.framesPerSecond,
              info.framesPerSecond > 0.0F ? 1000.0F / info.framesPerSecond
                                          : 0.0F);

  ImGui::Separator();
  if (ImGui::Button(info.paused ? "Resume" : "Pause", {70.0F, 0.0F})) {
    actions.togglePause = true;
  }
  ImGui::SameLine();
  ImGui::BeginDisabled(!info.paused); // stepping only makes sense while paused
  if (ImGui::Button("Step", {70.0F, 0.0F})) {
    actions.step = true;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Reset", {70.0F, 0.0F})) {
    actions.reset = true;
  }

  if (info.cameras != nullptr && !info.cameras->empty()) {
    ImGui::Separator();
    ImGui::TextUnformatted("Camera");
    for (std::size_t i = 0; i < info.cameras->size(); ++i) {
      if (i % 3 != 0) {
        ImGui::SameLine();
      }
      // PushID keeps buttons with the same label apart.
      ImGui::PushID(static_cast<int>(i));
      if (ImGui::Button((*info.cameras)[i].name.c_str(), {70.0F, 0.0F})) {
        actions.cameraPreset = static_cast<int>(i);
      }
      ImGui::PopID();
    }
  }

  ImGui::Separator();
  ImGui::TextDisabled("W A S D drive   Space pause");
  ImGui::TextDisabled("N step   R reset");
  ImGui::TextDisabled("Mouse: drag orbit, right-drag pan,");
  ImGui::TextDisabled("scroll zoom");
  ImGui::End();
  return actions;
}

} // namespace rubblesim
