#pragma once

#include "rubblesim/rendering/Image.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace rubblesim {

// Checks an export the way a tool reading it would (P9.11): that every file
// is there, readable, the right size and the right shape, and that the
// files agree with each other. Each function returns the problems it
// found, one sentence each, naming the file and field; none means it passed.

// The poses file's schema: format "rubblesim.poses", version, frame_id,
// time_seconds, robot_object_id (a number or null) and objects, each with
// its id, shape type, size, position, orientation (w, x, y, z), velocities,
// mass, friction, restitution, flags and bounding box. Ids are unique and
// the robot's id is one of them.
std::vector<std::string> checkPosesJson(const nlohmann::json &poses,
                                        const std::string &where);

// The contacts file's schema: format, version, frame_id, time_seconds and
// contact_pairs, each with frame_id, object_a, object_b, contact_position,
// contact_normal (unit length), relative_velocity, penetration,
// contact_strength_proxy (0 or more) and friction_impulse.
std::vector<std::string> checkContactsJson(const nlohmann::json &contacts,
                                           const std::string &where);

// metadata.json's schema: the scope's fields with their types, the
// camera's size and intrinsics, and every exported output's kind, path and
// format.
std::vector<std::string> checkMetadataJson(const nlohmann::json &metadata,
                                           const std::string &where);

// Every non-zero value in the object-ID mask (object id + 1) must name an
// object in the poses file; a mask showing an object the poses don't list
// means the two files disagree.
std::vector<std::string> checkMaskIds(const Grey16Image &mask,
                                      const nlohmann::json &poses,
                                      const std::string &where);

// What checking a whole export folder found.
struct ExportCheckReport {
  std::vector<std::string> problems;
  std::size_t framesChecked = 0;
  std::size_t filesChecked = 0;
  std::uintmax_t totalBytes = 0;
  bool ok() const { return problems.empty(); }
};

// Reads folder/metadata.json and checks everything it lists for every
// exported frame: each file exists and isn't empty; the pictures are the
// camera's or the floor grid's size; depth and ids are 16-bit; poses and
// contacts pass their schemas and carry the frame's number; contacts and
// the mask only name objects in the poses.
ExportCheckReport checkExportFolder(const std::filesystem::path &folder);

} // namespace rubblesim
