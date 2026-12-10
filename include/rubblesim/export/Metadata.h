#pragma once

#include "rubblesim/sim/Object.h"
#include "rubblesim/sim/Scenario.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// One exported file, for the metadata's inventory (P9.8).
struct ExportedOutput {
  std::string kind;   // "rgb", "depth", "object_id", "occupancy", ...
  std::string path;   // as written
  std::string format; // "png", "pgm16", "json"
};

// Where the floor map's cells are (P9.8): enough to turn a pixel of the
// occupancy or heatmap picture back into metres.
struct GridInfo {
  float cellSize = 0.1F;
  float originX = 0.0F; // the corner at the lowest x and z
  float originZ = 0.0F;
  int width = 0; // columns along x
  int depth = 0; // rows along z
};

// Everything metadata.json says about a run (P9.8).
struct MetadataInput {
  std::string scenarioName;
  std::uint64_t seed = 0;
  std::span<const Object> objects;
  std::optional<PusherSpec> robot;
  bool robotModel = false; // drawn as the robot behind the blade
  double timestepSeconds = 1.0 / 120.0;
  std::uint64_t frameCount = 0; // ticks run
  std::string physicsEngine;    // "box" or "mujoco"
  SensorSpec sensor;
  std::optional<GridInfo> grid;
  bool benchmarkEnabled = false;
  std::vector<ExportedOutput> outputs;
  // The frames an export run saved (P9.9); output paths are then patterns.
  std::vector<std::uint64_t> exportedFrames;
  std::string buildType;
  std::string version;
};

// The metadata as JSON, with the scope's fields (scenario_name,
// scenario_seed, object_count, object_types, robot_tool_type,
// simulation_dt, frame_count, camera_params, benchmark_enabled,
// exported_outputs) and what a tool needs to read the exports: the sensor's
// pinhole intrinsics (fx, fy, cx, cy in pixels), the floor grid's geometry
// and colour legend, and the units of depth, masks and the heatmap.
std::string metadataJson(const MetadataInput &input);

// The sensor's focal lengths and image centre in pixels (square pixels):
// fy = (height / 2) / tan(fov / 2), fx = fy, cx = width / 2, cy = height / 2.
struct Intrinsics {
  double fx = 0.0;
  double fy = 0.0;
  double cx = 0.0;
  double cy = 0.0;
};
Intrinsics intrinsicsOf(const SensorSpec &sensor);

} // namespace rubblesim
