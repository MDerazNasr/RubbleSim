#include "rubblesim/export/ExportCheck.h"

#include "rubblesim/export/OutputLayout.h"

#include <cmath>
#include <fstream>
#include <set>
#include <span>
#include <string_view>

namespace rubblesim {

namespace {

using nlohmann::json;

// What a field must hold.
enum class Kind { Text, Whole, Number, Flag, Vec3, Object, List, IdOrNull };

struct Field {
  std::string_view name;
  Kind kind;
};

bool isVec3(const json &value) {
  return value.is_array() && value.size() == 3 && value[0].is_number() &&
         value[1].is_number() && value[2].is_number();
}

bool holds(const json &value, Kind kind) {
  switch (kind) {
  case Kind::Text:
    return value.is_string();
  case Kind::Whole:
    return value.is_number_unsigned() ||
           (value.is_number_integer() && value.get<std::int64_t>() >= 0);
  case Kind::Number:
    return value.is_number() && std::isfinite(value.get<double>());
  case Kind::Flag:
    return value.is_boolean();
  case Kind::Vec3:
    return isVec3(value);
  case Kind::Object:
    return value.is_object();
  case Kind::List:
    return value.is_array();
  case Kind::IdOrNull:
    return value.is_null() || holds(value, Kind::Whole);
  }
  return false;
}

const char *kindName(Kind kind) {
  switch (kind) {
  case Kind::Text:
    return "text";
  case Kind::Whole:
    return "a whole number of 0 or more";
  case Kind::Number:
    return "a number";
  case Kind::Flag:
    return "true or false";
  case Kind::Vec3:
    return "three numbers";
  case Kind::Object:
    return "an object";
  case Kind::List:
    return "a list";
  case Kind::IdOrNull:
    return "an id or null";
  }
  return "?";
}

// Checks each field is there and holds the right kind of value. False if
// anything was wrong (the caller then skips checks that need the fields).
bool checkFields(const json &value, std::span<const Field> fields,
                 const std::string &where, std::vector<std::string> &problems) {
  if (!value.is_object()) {
    problems.push_back(where + " isn't a JSON object");
    return false;
  }
  bool good = true;
  for (const Field &field : fields) {
    const std::string name(field.name);
    if (!value.contains(name)) {
      problems.push_back(where + " has no \"" + name + "\"");
      good = false;
    } else if (!holds(value[name], field.kind)) {
      problems.push_back(where + ": \"" + name + "\" should be " +
                         kindName(field.kind));
      good = false;
    }
  }
  return good;
}

void checkFormat(const json &value, std::string_view format,
                 const std::string &where, std::vector<std::string> &problems) {
  if (value.value("format", "") != format) {
    problems.push_back(where + ": format should be \"" + std::string(format) +
                       "\"");
  }
  if (value.value("version", 0) != 1) {
    problems.push_back(where + ": version should be 1");
  }
}

constexpr Field kPoseFileFields[] = {
    {"format", Kind::Text},    {"version", Kind::Whole},
    {"frame_id", Kind::Whole}, {"time_seconds", Kind::Number},
    {"objects", Kind::List},   {"robot_object_id", Kind::IdOrNull}};

constexpr Field kObjectFields[] = {{"object_id", Kind::Whole},
                                   {"shape_type", Kind::Text},
                                   {"size", Kind::Vec3},
                                   {"position", Kind::Vec3},
                                   {"orientation", Kind::Object},
                                   {"linear_velocity", Kind::Vec3},
                                   {"angular_velocity", Kind::Vec3},
                                   {"mass", Kind::Number},
                                   {"friction", Kind::Number},
                                   {"restitution", Kind::Number},
                                   {"is_static", Kind::Flag},
                                   {"is_kinematic", Kind::Flag},
                                   {"is_sleeping", Kind::Flag},
                                   {"bounding_volume", Kind::Object}};

constexpr Field kContactFileFields[] = {{"format", Kind::Text},
                                        {"version", Kind::Whole},
                                        {"frame_id", Kind::Whole},
                                        {"time_seconds", Kind::Number},
                                        {"contact_pairs", Kind::List}};

constexpr Field kContactFields[] = {
    {"frame_id", Kind::Whole},       {"object_a", Kind::Whole},
    {"object_b", Kind::Whole},       {"contact_position", Kind::Vec3},
    {"contact_normal", Kind::Vec3},  {"relative_velocity", Kind::Vec3},
    {"penetration", Kind::Number},   {"contact_strength_proxy", Kind::Number},
    {"friction_impulse", Kind::Vec3}};

constexpr Field kMetadataFields[] = {
    {"format", Kind::Text},          {"version", Kind::Whole},
    {"scenario_name", Kind::Text},   {"scenario_seed", Kind::Whole},
    {"object_count", Kind::Whole},   {"object_types", Kind::Object},
    {"simulation_dt", Kind::Number}, {"frame_count", Kind::Whole},
    {"camera_params", Kind::Object}, {"benchmark_enabled", Kind::Flag},
    {"exported_outputs", Kind::List}};

constexpr Field kCameraFields[] = {
    {"position", Kind::Vec3},     {"look_at", Kind::Vec3},
    {"near", Kind::Number},       {"far", Kind::Number},
    {"width", Kind::Whole},       {"height", Kind::Whole},
    {"intrinsics", Kind::Object}, {"vertical_fov_degrees", Kind::Number}};

constexpr Field kOutputFields[] = {
    {"kind", Kind::Text}, {"path", Kind::Text}, {"format", Kind::Text}};

std::set<std::uint64_t> poseIds(const json &poses) {
  std::set<std::uint64_t> ids;
  if (poses.contains("objects") && poses["objects"].is_array()) {
    for (const json &object : poses["objects"]) {
      if (object.contains("object_id") &&
          holds(object["object_id"], Kind::Whole)) {
        ids.insert(object["object_id"].get<std::uint64_t>());
      }
    }
  }
  return ids;
}

std::string at(const std::string &where, std::size_t index) {
  return where + " [" + std::to_string(index) + "]";
}

} // namespace

std::vector<std::string> checkPosesJson(const json &poses,
                                        const std::string &where) {
  std::vector<std::string> problems;
  if (!checkFields(poses, kPoseFileFields, where, problems)) {
    return problems;
  }
  checkFormat(poses, "rubblesim.poses", where, problems);
  std::set<std::uint64_t> seen;
  for (std::size_t i = 0; i < poses["objects"].size(); ++i) {
    const json &object = poses["objects"][i];
    if (!checkFields(object, kObjectFields, at(where, i), problems)) {
      continue;
    }
    if (!seen.insert(object["object_id"].get<std::uint64_t>()).second) {
      problems.push_back(at(where, i) + ": object_id " +
                         object["object_id"].dump() + " appears twice");
    }
    const json &q = object["orientation"];
    const bool quaternion = q.contains("w") && q.contains("x") &&
                            q.contains("y") && q.contains("z") &&
                            q["w"].is_number() && q["x"].is_number() &&
                            q["y"].is_number() && q["z"].is_number();
    if (!quaternion) {
      problems.push_back(at(where, i) + ": orientation needs w, x, y, z");
    } else {
      const double length =
          std::sqrt(q["w"].get<double>() * q["w"].get<double>() +
                    q["x"].get<double>() * q["x"].get<double>() +
                    q["y"].get<double>() * q["y"].get<double>() +
                    q["z"].get<double>() * q["z"].get<double>());
      if (std::abs(length - 1.0) > 1e-3) {
        problems.push_back(at(where, i) + ": orientation isn't unit length");
      }
    }
  }
  if (!poses["robot_object_id"].is_null() &&
      !seen.contains(poses["robot_object_id"].get<std::uint64_t>())) {
    problems.push_back(where + ": robot_object_id isn't one of the objects");
  }
  return problems;
}

std::vector<std::string> checkContactsJson(const json &contacts,
                                           const std::string &where) {
  std::vector<std::string> problems;
  if (!checkFields(contacts, kContactFileFields, where, problems)) {
    return problems;
  }
  checkFormat(contacts, "rubblesim.contacts", where, problems);
  for (std::size_t i = 0; i < contacts["contact_pairs"].size(); ++i) {
    const json &pair = contacts["contact_pairs"][i];
    if (!checkFields(pair, kContactFields, at(where, i), problems)) {
      continue;
    }
    if (pair["frame_id"] != contacts["frame_id"]) {
      problems.push_back(at(where, i) + ": frame_id differs from the file's");
    }
    const json &n = pair["contact_normal"];
    const double length = std::sqrt(n[0].get<double>() * n[0].get<double>() +
                                    n[1].get<double>() * n[1].get<double>() +
                                    n[2].get<double>() * n[2].get<double>());
    if (std::abs(length - 1.0) > 1e-3) {
      problems.push_back(at(where, i) + ": contact_normal isn't unit length");
    }
    if (pair["contact_strength_proxy"].get<double>() < 0.0) {
      problems.push_back(at(where, i) + ": contact_strength_proxy is negative");
    }
  }
  return problems;
}

std::vector<std::string> checkMetadataJson(const json &metadata,
                                           const std::string &where) {
  std::vector<std::string> problems;
  if (!checkFields(metadata, kMetadataFields, where, problems)) {
    return problems;
  }
  checkFormat(metadata, "rubblesim.metadata", where, problems);
  checkFields(metadata["camera_params"], kCameraFields,
              where + " camera_params", problems);
  for (std::size_t i = 0; i < metadata["exported_outputs"].size(); ++i) {
    checkFields(metadata["exported_outputs"][i], kOutputFields,
                at(where + " exported_outputs", i), problems);
  }
  if (metadata.contains("exported_frames") &&
      !metadata["exported_frames"].is_array()) {
    problems.push_back(where + ": exported_frames should be a list");
  }
  return problems;
}

std::vector<std::string> checkMaskIds(const Grey16Image &mask,
                                      const json &poses,
                                      const std::string &where) {
  const std::set<std::uint64_t> ids = poseIds(poses);
  std::set<std::uint16_t> missing;
  for (const std::uint16_t value : mask.values) {
    if (value != 0 && !ids.contains(value - 1U)) {
      missing.insert(value);
    }
  }
  std::vector<std::string> problems;
  for (const std::uint16_t value : missing) {
    problems.push_back(where + ": mask value " + std::to_string(value) +
                       " is object " + std::to_string(value - 1) +
                       ", which the poses don't list");
  }
  return problems;
}

ExportCheckReport checkExportFolder(const std::filesystem::path &folder) {
  ExportCheckReport report;
  std::vector<std::string> &problems = report.problems;
  const auto read = [&](const std::filesystem::path &path) -> json {
    std::ifstream file(path);
    if (!file) {
      problems.push_back(path.string() + " is missing");
      return json();
    }
    try {
      return json::parse(file);
    } catch (const json::exception &) {
      problems.push_back(path.string() + " isn't valid JSON");
      return json();
    }
  };
  const json metadata = read(folder / "metadata.json");
  if (metadata.is_null()) {
    return report;
  }
  for (std::string &p : checkMetadataJson(metadata, "metadata.json")) {
    problems.push_back(std::move(p));
  }
  if (!problems.empty() || !metadata.contains("exported_frames")) {
    if (problems.empty()) {
      problems.push_back("metadata.json lists no exported_frames: not an "
                         "export folder");
    }
    return report;
  }
  const json &camera = metadata["camera_params"];
  const int cameraWidth = camera["width"].get<int>();
  const int cameraHeight = camera["height"].get<int>();
  int gridWidth = 0;
  int gridDepth = 0;
  if (metadata.contains("conventions") &&
      metadata["conventions"].contains("floor_grid")) {
    gridWidth = metadata["conventions"]["floor_grid"].value("width", 0);
    gridDepth = metadata["conventions"]["floor_grid"].value("depth", 0);
  }
  for (const auto &file : {"replay.json", "benchmark.csv"}) {
    if (!std::filesystem::exists(folder / file)) {
      problems.push_back(std::string(file) + " is missing");
    }
  }

  for (const json &frameValue : metadata["exported_frames"]) {
    const auto frame = frameValue.get<std::uint64_t>();
    ++report.framesChecked;
    const auto path = [&](std::size_t kind) {
      return framePath(folder, kFrameOutputs[kind], frame);
    };
    const auto name = [&](std::size_t kind) {
      return std::filesystem::relative(path(kind), folder).string();
    };
    bool allThere = true;
    for (std::size_t kind = 0; kind < kFrameOutputs.size(); ++kind) {
      std::error_code error;
      const std::uintmax_t bytes =
          std::filesystem::file_size(path(kind), error);
      if (error || bytes == 0) {
        problems.push_back(name(kind) + (error ? " is missing" : " is empty"));
        allThere = false;
        continue;
      }
      ++report.filesChecked;
      report.totalBytes += bytes;
    }
    if (!allThere) {
      continue;
    }
    try {
      const auto expectSize = [&](std::size_t kind, int w, int h, int fileW,
                                  int fileH) {
        if (fileW != w || fileH != h) {
          problems.push_back(name(kind) + " is " + std::to_string(fileW) +
                             " x " + std::to_string(fileH) + ", expected " +
                             std::to_string(w) + " x " + std::to_string(h));
        }
      };
      const Image rgb = loadImage(path(0));
      expectSize(0, cameraWidth, cameraHeight, rgb.width, rgb.height);
      const Grey16Image depth = loadPng16(path(1));
      expectSize(1, cameraWidth, cameraHeight, depth.width, depth.height);
      const Grey16Image mask = loadPng16(path(2));
      expectSize(2, cameraWidth, cameraHeight, mask.width, mask.height);
      if (gridWidth > 0) {
        for (const std::size_t kind : {3U, 4U}) {
          const Image map = loadImage(path(kind));
          expectSize(kind, gridWidth, gridDepth, map.width, map.height);
        }
      }
      const json poses = read(path(5));
      const json contacts = read(path(6));
      const std::size_t before = problems.size();
      for (std::string &p : checkPosesJson(poses, name(5))) {
        problems.push_back(std::move(p));
      }
      for (std::string &p : checkContactsJson(contacts, name(6))) {
        problems.push_back(std::move(p));
      }
      if (problems.size() > before) {
        continue; // the cross-checks need well-formed files
      }
      for (const auto &[kind, file] :
           {std::pair{5U, &poses}, std::pair{6U, &contacts}}) {
        if ((*file)["frame_id"].get<std::uint64_t>() != frame) {
          problems.push_back(name(kind) + ": frame_id isn't " +
                             std::to_string(frame));
        }
      }
      for (std::string &p : checkMaskIds(mask, poses, name(2))) {
        problems.push_back(std::move(p));
      }
      const std::set<std::uint64_t> ids = poseIds(poses);
      for (const json &pair : contacts["contact_pairs"]) {
        for (const char *end : {"object_a", "object_b"}) {
          if (!ids.contains(pair[end].get<std::uint64_t>())) {
            problems.push_back(name(6) + ": " + end + " " + pair[end].dump() +
                               " isn't an object in the poses");
          }
        }
      }
    } catch (const ImageError &error) {
      problems.push_back(error.what());
    }
  }
  return report;
}

} // namespace rubblesim
