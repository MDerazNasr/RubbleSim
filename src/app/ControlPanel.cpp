#include "rubblesim/app/ControlPanel.h"

#include <imgui.h>

#include <algorithm>
#include <string>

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

  // The contact list (P5.6): one row per touching pair, scrolling, with only
  // the visible rows laid out (the clipper), so thousands cost nothing.
  ImGui::Separator();
  ImGui::Text("Contacts %zu   groups %zu (largest %zu)", info.contacts.size(),
              info.groupCount, info.largestGroup);
  if (!info.contacts.empty() &&
      ImGui::CollapsingHeader("Contact list", ImGuiTreeNodeFlags_DefaultOpen)) {
    constexpr ImGuiTableFlags kFlags =
        ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
        ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit;
    const float rows =
        static_cast<float>(std::min<std::size_t>(info.contacts.size(), 8));
    const float height = (rows + 1.5F) * ImGui::GetTextLineHeightWithSpacing();
    if (ImGui::BeginTable("contacts", 4, kFlags, {340.0F, height})) {
      ImGui::TableSetupScrollFreeze(0, 1); // header row stays put
      ImGui::TableSetupColumn("Pair", ImGuiTableColumnFlags_WidthFixed, 48.0F);
      ImGui::TableSetupColumn("Normal", ImGuiTableColumnFlags_WidthFixed,
                              130.0F);
      ImGui::TableSetupColumn("Depth mm", ImGuiTableColumnFlags_WidthFixed,
                              60.0F);
      ImGui::TableSetupColumn("Push N s", ImGuiTableColumnFlags_WidthFixed,
                              60.0F);
      ImGui::TableHeadersRow();
      ImGuiListClipper clipper;
      clipper.Begin(static_cast<int>(info.contacts.size()));
      while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
          const Contact &c = info.contacts[static_cast<std::size_t>(row)];
          ImGui::TableNextRow();
          ImGui::TableNextColumn();
          ImGui::Text("%u-%u", c.first, c.second);
          ImGui::TableNextColumn();
          ImGui::Text("%+.2f %+.2f %+.2f", c.normal.x, c.normal.y, c.normal.z);
          ImGui::TableNextColumn();
          ImGui::Text("%.1f", c.penetration * 1000.0F);
          ImGui::TableNextColumn();
          ImGui::Text("%.2f", c.normalImpulse);
        }
      }
      ImGui::EndTable();
    }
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

  // The overlays (P5.9): a checkbox each, with its number key. Closed at the
  // start, so the panel stays short.
  ImGui::Separator();
  if (ImGui::CollapsingHeader("Overlays")) {
    for (const OverlayInfo &overlay : overlayList()) {
      bool on = info.overlays.isOn(overlay.overlay);
      const std::string label =
          std::string(1, overlay.key) + "  " + std::string(overlay.title);
      if (ImGui::Checkbox(label.c_str(), &on)) {
        actions.toggleOverlay = overlay.overlay;
      }
    }
  }

  ImGui::Separator();
  ImGui::TextDisabled("W A S D drive   Space pause");
  ImGui::TextDisabled("N step   R reset   1-8 overlays");
  ImGui::TextDisabled("Mouse: drag orbit, right-drag pan,");
  ImGui::TextDisabled("scroll zoom");
  ImGui::End();
  return actions;
}

void drawScreenLabels(std::span<const ScreenLabel> labels) {
  // The background draw list: over the 3D scene, under every ImGui window.
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  constexpr float kPad = 2.0F;  // around the text, pixels
  constexpr float kLift = 4.0F; // gap between the label and its point
  for (const ScreenLabel &label : labels) {
    const ImVec2 size = ImGui::CalcTextSize(label.text.c_str());
    const ImVec2 corner{label.position.x - 0.5F * size.x,
                        label.position.y - size.y - kLift};
    draw->AddRectFilled({corner.x - kPad, corner.y - kPad},
                        {corner.x + size.x + kPad, corner.y + size.y + kPad},
                        IM_COL32(10, 12, 16, 200), 3.0F);
    draw->AddText(corner,
                  ImGui::GetColorU32(ImVec4(label.color.r, label.color.g,
                                            label.color.b, 1.0F)),
                  label.text.c_str());
  }
}

} // namespace rubblesim
