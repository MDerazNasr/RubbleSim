#pragma once

#include "rubblesim/rendering/Overlays.h"
#include "rubblesim/rendering/SensorView.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rubblesim {

// What the user asked for on the command line.
struct Options {
  std::optional<std::filesystem::path> scenario;   // --scenario FILE
  std::optional<std::uint64_t> seed;               // --seed N
  std::optional<std::int64_t> ticks;               // --ticks N
  bool headless = false;                           // --headless
  bool checkDeterminism = false;                   // --check-determinism
  std::optional<std::filesystem::path> record;     // --record FILE
  std::optional<std::filesystem::path> replay;     // --replay FILE
  std::vector<std::uint64_t> seeks;                // each --seek TICK, in order
  std::optional<std::filesystem::path> screenshot; // --screenshot FILE
  std::optional<glm::vec3> view; // --view YAW PITCH DISTANCE (degrees, metres)
  bool panel = false;            // --panel
  bool expandPanel = false;      // --expand-panel (P10.1)
  bool benchmark = false;        // --benchmark (P8.2)
  std::int64_t warmup = 120;     // --warmup N: ticks dropped first
  std::optional<std::filesystem::path> csv;       // --csv FILE (P8.3)
  std::optional<std::filesystem::path> summary;   // --summary FILE (P8.5)
  std::optional<std::filesystem::path> sensor;    // --sensor FILE (P9.1)
  std::optional<std::filesystem::path> depth;     // --depth FILE (P9.3)
  std::optional<std::filesystem::path> ids;       // --ids FILE (P9.4)
  std::optional<std::filesystem::path> occupancy; // --occupancy FILE (P9.5)
  std::optional<std::filesystem::path> heatmap;   // --heatmap FILE (P9.6)
  std::optional<std::filesystem::path> poses;     // --poses FILE (P9.7)
  std::optional<std::filesystem::path> contacts;  // --contacts FILE (P9.7)
  std::optional<std::filesystem::path> metadata;  // --metadata FILE (P9.8)
  std::optional<int> pixelHeight;                 // --pixel ROWS (0: off)
  std::vector<std::uint64_t> exportFrames; // each --export-frame N (P9.9)
  std::optional<std::filesystem::path> outputRoot;  // --output DIR
  std::optional<std::filesystem::path> checkExport; // --check-export DIR
  std::optional<SensorMode> sensorView;       // --sensor-view MODE (P9.10)
  std::optional<std::filesystem::path> video; // --video DIR (P10.3)
  std::optional<int> fps;                     // --fps N, with --video
  std::optional<std::string> camera;          // --camera NAME (P10.4)
  // --panel-sections a,b,...: the panel sections that start open (P10.4).
  std::optional<std::vector<std::string>> panelSections;
  // --show NAME / --hide NAME, in order: each overlay switched on or off.
  std::vector<std::pair<Overlay, bool>> overlayChanges;
  bool help = false; // --help or -h
};

// Either options, or the reason the command line is wrong.
struct ParsedCommandLine {
  Options options;
  std::string error; // empty when the command line is fine
};

// Reads the arguments after the program's name. Unknown options, missing or
// malformed values and combinations that make no sense are errors.
ParsedCommandLine parseCommandLine(std::span<const std::string_view> args);

// The text --help prints.
std::string usageText();

} // namespace rubblesim
