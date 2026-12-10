#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace rubblesim {

// Where an export run puts its files (P9.9), the layout the project scope
// describes:
//
//   output/scenario_0001/
//     metadata.json  replay.json  benchmark.csv
//     frames/rgb/frame_0000.png        frames/depth/frame_0000.png
//     frames/object_id/frame_0000.png  frames/occupancy/frame_0000.png
//     frames/contact_heatmap/frame_0000.png
//     frames/poses/frame_0000.json     frames/contacts/frame_0000.json
//
// A frame's number is the world's tick when it was saved, the same number as
// the "frame_id" inside its JSON. No OpenGL here: tested in the core.

// One kind of per-frame file: its folder under frames/, its extension and
// the format named in metadata.json.
struct FrameOutput {
  std::string_view kind;
  std::string_view extension;
  std::string_view format;
};

// Every kind, in the scope's order. depth and object_id are 16-bit
// greyscale PNGs holding exact values (millimetres; object id + 1).
inline constexpr std::array<FrameOutput, 7> kFrameOutputs = {{
    {"rgb", "png", "png"},
    {"depth", "png", "png16"},
    {"object_id", "png", "png16"},
    {"occupancy", "png", "png"},
    {"contact_heatmap", "png", "png"},
    {"poses", "json", "json"},
    {"contacts", "json", "json"},
}};

// "frame_0042.png": the number padded to at least 4 digits, so names sort in
// order up to tick 9999 and stay readable after it.
std::string frameFileName(std::uint64_t frame, std::string_view extension);

// folder/frames/<kind>/frame_NNNN.<ext>
std::filesystem::path framePath(const std::filesystem::path &folder,
                                const FrameOutput &output, std::uint64_t frame);

// The path pattern written into metadata.json, relative to the folder, in
// Python's format syntax: "frames/rgb/frame_{frame:04d}.png".
std::string framePattern(const FrameOutput &output);

// root/scenario_0001, or the first scenario_NNNN that doesn't exist yet, so
// a new export never overwrites an old one.
std::filesystem::path nextScenarioFolder(const std::filesystem::path &root);

// The frames to export: sorted, each once.
std::vector<std::uint64_t> exportPlan(std::span<const std::uint64_t> frames);

} // namespace rubblesim
