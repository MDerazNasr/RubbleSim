#include "rubblesim/app/ControlPanel.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace rubblesim {

namespace {

// One row of the timing table: average and worst over the history, in ms.
void timingRow(const char *name, const FrameTimeHistory &history) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::TextUnformatted(name);
  ImGui::TableNextColumn();
  ImGui::Text("%6.2f", history.average() * 1000.0);
  ImGui::TableNextColumn();
  ImGui::Text("%6.2f", history.worst() * 1000.0);
}

// The timing section (P5.10): a graph of the recent frame times, then where
// each frame's time went.
void drawTiming(const PanelInfo &info) {
  const FrameProfile &profile = *info.profile;
  // The graph's values, oldest first (240 floats: nothing to reuse for).
  std::vector<float> graph;
  profile.frame.copyMilliseconds(graph);
  // From 0 to at least two frames at 60 Hz, so a steady 16.7 ms sits in the
  // middle and a hitch shows as a spike.
  const float top =
      std::max(33.4F, static_cast<float>(profile.frame.worst() * 1000.0));
  char caption[48];
  std::snprintf(caption, sizeof(caption), "frame %.1f ms",
                profile.frame.latest() * 1000.0);
  ImGui::PlotLines("##frame", graph.data(), static_cast<int>(graph.size()), 0,
                   caption, 0.0F, top, {340.0F, 60.0F});

  constexpr ImGuiTableFlags kFlags =
      ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
  if (ImGui::BeginTable("timing", 3, kFlags)) {
    ImGui::TableSetupColumn("ms per frame", ImGuiTableColumnFlags_WidthFixed,
                            120.0F);
    ImGui::TableSetupColumn("average", ImGuiTableColumnFlags_WidthFixed, 60.0F);
    ImGui::TableSetupColumn("worst", ImGuiTableColumnFlags_WidthFixed, 60.0F);
    ImGui::TableHeadersRow();
    timingRow("Frame", profile.frame);
    timingRow("Simulation", profile.simulation);
    // Parts of the simulation, indented under it.
    if (profile.phasesMeasured) {
      timingRow("  broadphase", profile.broadphase);
      timingRow("  contacts", profile.contacts);
    }
    timingRow("Render (CPU)", profile.render);
    ImGui::EndTable();
  }
  if (info.hasBroadphase) {
    ImGui::Text("Candidates %zu   contacts %zu", info.candidatePairs,
                info.contacts.size());
  } else {
    ImGui::Text("Contacts %zu (engine's own broadphase)", info.contacts.size());
  }
}

// The floor map (P7.10): before and now side by side, north at the top, then
// how much of the floor is in each state.
void drawOccupancy(const OccupancyPanel &map, bool expanded) {
  // Compact (P10.1): smaller pictures and narrower text.
  const float side = expanded ? 160.0F : 120.0F;
  const float wrap = expanded ? 340.0F : 250.0F;
  const ImVec2 size{side, side * static_cast<float>(map.depth) /
                              static_cast<float>(std::max(map.width, 1))};
  const auto picture = [&size](const char *title, unsigned int texture) {
    ImGui::BeginGroup();
    ImGui::TextUnformatted(title);
    ImGui::Image(static_cast<ImTextureID>(texture), size);
    ImGui::EndGroup();
  };
  picture("Start", map.startTexture);
  ImGui::SameLine();
  picture("Now", map.nowTexture);
  const double total =
      static_cast<double>(std::max<std::size_t>(map.counts.total(), 1));
  const auto share = [total](std::size_t cells) {
    return 100.0 * static_cast<double>(cells) / total;
  };
  ImGui::TextColored({0.35F, 0.86F, 0.43F, 1.0F}, "Cleared %.1f%%",
                     share(map.counts.cleared));
  ImGui::SameLine();
  ImGui::TextColored({0.84F, 0.50F, 0.20F, 1.0F}, "  Occupied %.1f%%",
                     share(map.counts.occupied));
  ImGui::SameLine();
  ImGui::TextColored({0.27F, 0.59F, 0.94F, 1.0F}, "  Robot %.1f%%",
                     share(map.counts.robot));
  if (map.path) {
    // "path       Doorway passage: ..." without the report's column label.
    const std::string &line = *map.path;
    const std::size_t start = line.find_first_not_of(' ', 4);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap);
    ImGui::TextUnformatted(line.c_str() + start);
    ImGui::PopTextWrapPos();
  }
  if (map.freeOverTime.size() >= 2) { // P7.13: the path over time
    const auto plot = [wrap](const char *id, const char *name,
                             const std::vector<float> &values, float bottom) {
      char caption[32];
      std::snprintf(caption, sizeof(caption), "%s %.1f%%", name,
                    static_cast<double>(values.back()));
      ImGui::PlotLines(id, values.data(), static_cast<int>(values.size()), 0,
                       caption, bottom, 100.0F, {wrap, 40.0F});
    };
    // Cleared from 0 to 100%; free from just under its lowest, so its
    // smaller changes show.
    plot("##cleared", "cleared", map.clearedOverTime, 0.0F);
    const float lowest =
        *std::min_element(map.freeOverTime.begin(), map.freeOverTime.end());
    plot("##free", "free", map.freeOverTime, std::max(0.0F, lowest - 5.0F));
  }
}

} // namespace

namespace {

// The sensor's window (P9.10), in the bottom-right corner: a button per
// output, then the picture, 400 units wide, in the sensor's shape.
void drawSensorView(const SensorViewPanel &view, PanelActions &actions) {
  const float width = 400.0F;
  const float height = width * static_cast<float>(view.height) /
                       static_cast<float>(std::max(view.width, 1));
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x - 12.0F, display.y - 12.0F},
                          ImGuiCond_Always, {1.0F, 1.0F});
  ImGui::SetNextWindowBgAlpha(0.85F);
  ImGui::Begin("Sensor", nullptr,
               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoCollapse);
  for (const SensorMode mode : kSensorModes) {
    if (mode != kSensorModes.front()) {
      ImGui::SameLine();
    }
    const std::string title(sensorModeTitle(mode));
    if (ImGui::RadioButton(title.c_str(), view.mode == mode)) {
      actions.sensorMode = mode;
    }
  }
  ImGui::Image(static_cast<ImTextureID>(view.texture), {width, height});
  const ImVec2 at = ImGui::GetItemRectMin();
  actions.sensorImage = ScreenRect{at.x, at.y, width, height};
  ImGui::TextDisabled("%d x %d, 10 a second, %.1f ms each", view.width,
                      view.height, view.milliseconds);
  ImGui::End();
}

} // namespace

PanelActions drawControlPanel(const PanelInfo &info) {
  PanelActions actions;

  // Immediate mode: the whole panel is described again every frame, and each
  // widget function returns true on the frame it is clicked.
  // Compact by default (P10.1): only status, buttons and the floor map
  // open; `expanded` opens every section at the old sizes.
  // `openSections` (--panel-sections, P10.4) names exactly which start
  // open instead.
  const auto startOpen = [&info](std::string_view section, bool byDefault) {
    const bool open =
        info.openSections
            ? std::find(info.openSections->begin(), info.openSections->end(),
                        section) != info.openSections->end()
            : byDefault;
    return open ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
  };
  const float wide = info.expanded ? 340.0F : 250.0F;
  ImGui::SetNextWindowPos({12.0F, 12.0F}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowBgAlpha(0.85F);
  ImGui::Begin("RubbleSim", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

  ImGui::TextUnformatted(info.scenarioName.c_str());
  ImGui::Separator();
  ImGui::Text("Tick     %llu  (%.2f s)",
              static_cast<unsigned long long>(info.tick), info.timeSeconds);
  ImGui::Text("Objects  %zu", info.objectCount);
  if (!info.drive.empty()) {
    // Compact: who drives, in a word (the full sentence is the tooltip).
    const bool you = info.drive.rfind("you", 0) == 0;
    ImGui::Text("Driver   %s", info.expanded ? info.drive.c_str()
                               : you         ? "you"
                                             : "script (arrows take over)");
    if (!info.expanded && ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", info.drive.c_str());
    }
  }
  ImGui::Text("Hash     %016llx",
              static_cast<unsigned long long>(info.stateHash));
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

  // The replay's timeline (P6.8): drag to scrub, or jump with the buttons.
  if (info.replay) {
    const ReplayStatus &replay = *info.replay;
    ImGui::Separator();
    if (ImGui::CollapsingHeader("Replay", startOpen("replay", true))) {
      std::uint64_t tick = replay.tick;
      const std::uint64_t first = 0;
      ImGui::SetNextItemWidth(wide);
      if (ImGui::SliderScalar("##timeline", ImGuiDataType_U64, &tick, &first,
                              &replay.length, "tick %llu")) {
        actions.seek = tick;
      }
      struct Jump {
        const char *label;
        ScrubAction action;
      };
      constexpr Jump kJumps[] = {
          {"|<", ScrubAction::Start},          {"-1s", ScrubAction::BackSecond},
          {"-1", ScrubAction::BackTick},       {"+1", ScrubAction::ForwardTick},
          {"+1s", ScrubAction::ForwardSecond}, {">|", ScrubAction::End}};
      for (std::size_t i = 0; i < std::size(kJumps); ++i) {
        if (i != 0) {
          ImGui::SameLine();
        }
        if (ImGui::Button(kJumps[i].label,
                          {info.expanded ? 52.0F : 36.0F, 0.0F})) {
          actions.seek = scrubTarget(replay.tick, replay.length,
                                     replay.ticksPerSecond, kJumps[i].action);
        }
      }
      if (replay.differsFrom) {
        ImGui::TextColored(
            {1.0F, 0.45F, 0.35F, 1.0F},
            "DIFFERS from the recording at tick %llu",
            static_cast<unsigned long long>(*replay.differsFrom));
      } else {
        ImGui::Text("Checkpoints %zu of %zu match   keyframes %zu",
                    replay.checkpointsReached, replay.checkpoints,
                    replay.keyframes);
      }
    }
  }

  // The contact list (P5.6): one row per touching pair, scrolling, with only
  // the visible rows laid out (the clipper), so thousands cost nothing.
  ImGui::Separator();
  ImGui::Text("Contacts %zu   groups %zu (largest %zu)", info.contacts.size(),
              info.groupCount, info.largestGroup);
  if (!info.contacts.empty() &&
      ImGui::CollapsingHeader("Contact list",
                              startOpen("contacts", info.expanded))) {
    constexpr ImGuiTableFlags kFlags =
        ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
        ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit;
    const float rows =
        static_cast<float>(std::min<std::size_t>(info.contacts.size(), 6));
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

  // The floor map (P7.10), under the contacts so they keep their place.
  if (info.occupancy) {
    ImGui::Separator();
    if (ImGui::CollapsingHeader("Floor map", startOpen("floor", true))) {
      drawOccupancy(*info.occupancy, info.expanded);
    }
  }

  // Settling (P7.12), below the sections the screenshot tests measure.
  // Compact: it moves into Metrics, which starts closed.
  if (!info.settling.empty() && info.expanded) {
    ImGui::Separator();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wide);
    ImGui::TextUnformatted(("Settling: " + info.settling).c_str());
    ImGui::PopTextWrapPos();
  }

  if (info.profile != nullptr) {
    ImGui::Separator();
    // Closed at first during a replay, so the panel fits with the timeline.
    if (ImGui::CollapsingHeader(
            "Timing", startOpen("timing", !info.replay && info.expanded))) {
      drawTiming(info);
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

  // The run's metrics (P7.15), closed at the start so the panel stays short
  // (they're printed when a scripted run ends, too).
  if (!info.metrics.empty()) {
    ImGui::Separator();
    if (ImGui::CollapsingHeader("Metrics", startOpen("metrics", false))) {
      ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wide);
      if (!info.expanded && !info.settling.empty()) {
        ImGui::TextUnformatted(("Settling: " + info.settling).c_str());
      }
      for (const std::string &line : info.metrics) {
        ImGui::TextUnformatted(line.c_str() + 11); // without "metrics    "
      }
      ImGui::PopTextWrapPos();
    }
  }

  // The overlays (P5.9): a checkbox each, with its number key. Closed at the
  // start, so the panel stays short.
  ImGui::Separator();
  if (ImGui::CollapsingHeader("Overlays", startOpen("overlays", false))) {
    for (const OverlayInfo &overlay : overlayList()) {
      bool on = info.overlays.isOn(overlay.overlay);
      const std::string label =
          std::string(1, overlay.key) + "  " + std::string(overlay.title);
      if (ImGui::Checkbox(label.c_str(), &on)) {
        actions.toggleOverlay = overlay.overlay;
      }
    }
  }

  // The keys: open in the expanded panel, a header in the compact one.
  ImGui::Separator();
  if ((info.expanded && !info.openSections) ||
      ImGui::CollapsingHeader("Keys", startOpen("keys", false))) {
    ImGui::TextDisabled("W A S D drive   Space pause");
    ImGui::TextDisabled("N step   R reset   0-9 overlays");
    ImGui::TextDisabled("P pixel look");
    if (info.replay) {
      ImGui::TextDisabled("Left/Right tick, +Shift second,");
      ImGui::TextDisabled("Home/End start/end");
    }
    ImGui::TextDisabled("Mouse: drag orbit, right-drag pan,");
    ImGui::TextDisabled("scroll zoom");
  }
  ImGui::End();

  if (info.sensor) {
    drawSensorView(*info.sensor, actions);
  }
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
