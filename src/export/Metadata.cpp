#include "rubblesim/export/Metadata.h"

#include "rubblesim/export/FrameExport.h"
#include "rubblesim/rendering/OccupancyView.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <map>

namespace rubblesim {

namespace {

using json = nlohmann::ordered_json;

json vec(const glm::vec3 &v) {
  return json::array({static_cast<double>(v.x), static_cast<double>(v.y),
                      static_cast<double>(v.z)});
}

json rgb(const glm::u8vec4 &c) { return json::array({c.r, c.g, c.b}); }

} // namespace

Intrinsics intrinsicsOf(const SensorSpec &sensor) {
  const double halfFov = static_cast<double>(sensor.verticalFovDegrees) *
                         3.14159265358979323846 / 360.0;
  Intrinsics k;
  k.fy = (sensor.height / 2.0) / std::tan(halfFov);
  k.fx = k.fy;
  k.cx = sensor.width / 2.0;
  k.cy = sensor.height / 2.0;
  return k;
}

std::string metadataJson(const MetadataInput &input) {
  json out;
  out["format"] = "rubblesim.metadata";
  out["version"] = 1;
  out["scenario_name"] = input.scenarioName;
  out["scenario_seed"] = input.seed;
  out["object_count"] = input.objects.size();
  // How many of each shape, and how many can move.
  std::map<std::string, int> shapes;
  int moving = 0;
  for (const Object &object : input.objects) {
    ++shapes[shapeName(object.shape)];
    moving += !object.isStatic && !object.isKinematic;
  }
  json types;
  for (const auto &[name, count] : shapes) {
    types[name] = count;
  }
  out["object_types"] = types;
  out["free_object_count"] = moving;
  if (input.robot) {
    out["robot_tool_type"] = {
        {"type", "box_blade"},
        {"width", static_cast<double>(input.robot->width)},
        {"height", static_cast<double>(input.robot->height)},
        {"thickness", static_cast<double>(input.robot->thickness)},
        {"max_speed", static_cast<double>(input.robot->maxSpeed)},
        {"drawn_as_robot", input.robotModel}};
  } else {
    out["robot_tool_type"] = nullptr;
  }
  out["simulation_dt"] = input.timestepSeconds;
  out["frame_count"] = input.frameCount;
  out["physics_engine"] = input.physicsEngine;
  const SensorSpec &s = input.sensor;
  const Intrinsics k = intrinsicsOf(s);
  out["camera_params"] = {
      {"position", vec(s.position)},
      {"look_at", vec(s.lookAt)},
      {"up", json::array({0.0, 1.0, 0.0})},
      {"vertical_fov_degrees", static_cast<double>(s.verticalFovDegrees)},
      {"near", static_cast<double>(s.nearMetres)},
      {"far", static_cast<double>(s.farMetres)},
      {"width", s.width},
      {"height", s.height},
      {"intrinsics", {{"fx", k.fx}, {"fy", k.fy}, {"cx", k.cx}, {"cy", k.cy}}},
      {"image_origin", "top_left"}};
  out["benchmark_enabled"] = input.benchmarkEnabled;
  json outputs = json::array();
  for (const ExportedOutput &o : input.outputs) {
    outputs.push_back(
        {{"kind", o.kind}, {"path", o.path}, {"format", o.format}});
  }
  out["exported_outputs"] = outputs;
  if (!input.exportedFrames.empty()) {
    // Fill a pattern's {frame} with each of these to get the files (P9.9).
    out["exported_frames"] = input.exportedFrames;
  }
  // How to read the exports.
  json conventions;
  conventions["units"] = {
      {"length", "metre"}, {"time", "second"}, {"mass", "kilogram"}};
  conventions["world_up"] = "+y";
  conventions["depth"] = {
      {"unit", "millimetre"}, {"along", "optical_axis"}, {"no_return", 0}};
  conventions["object_id"] = {{"value", "object_id + 1"}, {"background", 0}};
  if (input.grid) {
    const GridInfo &g = *input.grid;
    conventions["floor_grid"] = {
        {"cell_size", static_cast<double>(g.cellSize)},
        {"origin_xz", json::array({static_cast<double>(g.originX),
                                   static_cast<double>(g.originZ)})},
        {"width", g.width},
        {"depth", g.depth},
        {"pixel_row_0", "lowest_z"},
        // The colours the occupancy picture uses (from the same function,
        // so they can't drift apart).
        {"occupancy_legend",
         {{"free", rgb(cellColour(CellState::Free))},
          {"occupied", rgb(cellColour(CellState::Occupied))},
          {"robot", rgb(cellColour(CellState::Robot))},
          {"cleared", rgb(cellColour(CellState::Cleared))}}},
        {"heatmap", {{"unit", "newton_second"}, {"scale", "log"}}}};
  }
  out["conventions"] = conventions;
  out["build"] = {{"type", input.buildType}, {"version", input.version}};
  return out.dump(2) + "\n";
}

} // namespace rubblesim
