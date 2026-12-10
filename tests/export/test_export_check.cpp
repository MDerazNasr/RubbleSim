// P9.11: checking exports, and what each file cost.
#include "rubblesim/export/ExportCheck.h"
#include "rubblesim/export/ExportStats.h"
#include "rubblesim/export/FrameExport.h"
#include "rubblesim/export/Metadata.h"

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

using nlohmann::json;

namespace {

// A real frame's files, made by the exporters themselves: three objects
// (0 the floor, 1 a crate, 2 the robot) and one contact.
struct Frame {
  std::vector<rubblesim::Object> objects{3};
  std::vector<rubblesim::Contact> contacts{1};
  json poses;
  json contacts_;

  Frame() {
    for (std::uint32_t i = 0; i < 3; ++i) {
      objects[i].id = i;
    }
    objects[0].isStatic = true;
    contacts[0].first = 0;
    contacts[0].second = 1;
    contacts[0].normal = {0.0F, 1.0F, 0.0F};
    contacts[0].normalImpulse = 0.5F;
    rubblesim::FrameSnapshot frame;
    frame.tick = 60;
    frame.objects = objects;
    frame.contacts = contacts;
    frame.pusherId = 2;
    poses = json::parse(rubblesim::posesJson(frame));
    contacts_ = json::parse(rubblesim::contactsJson(frame));
  }
};

bool mentions(const std::vector<std::string> &problems,
              const std::string &text) {
  return std::any_of(problems.begin(), problems.end(),
                     [&text](const std::string &problem) {
                       return problem.find(text) != std::string::npos;
                     });
}

} // namespace

TEST_CASE("The exporters' own files pass their schemas") {
  const Frame frame;
  CHECK(rubblesim::checkPosesJson(frame.poses, "poses").empty());
  CHECK(rubblesim::checkContactsJson(frame.contacts_, "contacts").empty());

  std::vector<rubblesim::Object> objects(2);
  rubblesim::MetadataInput input;
  input.objects = objects;
  input.outputs.push_back({"poses", "p.json", "json"});
  const json metadata = json::parse(rubblesim::metadataJson(input));
  CHECK(rubblesim::checkMetadataJson(metadata, "metadata").empty());
}

TEST_CASE("Poses: missing fields, wrong types and broken values are named") {
  Frame frame;
  json poses = frame.poses;
  poses["objects"][1].erase("mass");
  CHECK(
      mentions(rubblesim::checkPosesJson(poses, "p"), "p [1] has no \"mass\""));

  poses = frame.poses;
  poses["objects"][1]["position"] = json::array({1.0, 2.0});
  CHECK(mentions(rubblesim::checkPosesJson(poses, "p"),
                 "\"position\" should be three numbers"));

  poses = frame.poses;
  poses["objects"][2]["object_id"] = 1; // two objects called 1
  CHECK(mentions(rubblesim::checkPosesJson(poses, "p"), "appears twice"));

  poses = frame.poses;
  poses["objects"][1]["orientation"]["w"] = 0.5; // not a rotation
  CHECK(mentions(rubblesim::checkPosesJson(poses, "p"), "unit length"));

  poses = frame.poses;
  poses["robot_object_id"] = 7;
  CHECK(mentions(rubblesim::checkPosesJson(poses, "p"),
                 "robot_object_id isn't one of the objects"));

  poses = frame.poses;
  poses["format"] = "rubblesim.contacts";
  CHECK(mentions(rubblesim::checkPosesJson(poses, "p"), "format"));

  CHECK(mentions(rubblesim::checkPosesJson(json::array(), "p"),
                 "isn't a JSON object"));
}

TEST_CASE("Contacts: schema, unit normals, no negative push") {
  Frame frame;
  json contacts = frame.contacts_;
  contacts["contact_pairs"][0]["contact_normal"] = json::array({0, 2, 0});
  CHECK(mentions(rubblesim::checkContactsJson(contacts, "c"), "unit length"));

  contacts = frame.contacts_;
  contacts["contact_pairs"][0]["contact_strength_proxy"] = -1.0;
  CHECK(mentions(rubblesim::checkContactsJson(contacts, "c"), "negative"));

  contacts = frame.contacts_;
  contacts["contact_pairs"][0]["frame_id"] = 59;
  CHECK(mentions(rubblesim::checkContactsJson(contacts, "c"),
                 "frame_id differs"));

  contacts = frame.contacts_;
  contacts["contact_pairs"][0]["object_a"] = -3;
  CHECK(mentions(rubblesim::checkContactsJson(contacts, "c"),
                 "\"object_a\" should be a whole number"));
}

TEST_CASE("Metadata: the scope's fields must be there") {
  std::vector<rubblesim::Object> objects(1);
  rubblesim::MetadataInput input;
  input.objects = objects;
  json metadata = json::parse(rubblesim::metadataJson(input));
  metadata.erase("simulation_dt");
  metadata["camera_params"].erase("intrinsics");
  const auto problems = rubblesim::checkMetadataJson(metadata, "m");
  CHECK(mentions(problems, "has no \"simulation_dt\""));
  // The rest isn't looked at until the top level is right; then the camera.
  metadata["simulation_dt"] = 0.01;
  CHECK(mentions(rubblesim::checkMetadataJson(metadata, "m"),
                 "m camera_params has no \"intrinsics\""));
}

TEST_CASE("Mask ids must be objects in the poses") {
  const Frame frame;
  // Background, object 1 (value 2) and the robot (value 3): all listed.
  rubblesim::Grey16Image mask{4, 1, {0, 2, 3, 2}};
  CHECK(rubblesim::checkMaskIds(mask, frame.poses, "m").empty());
  // Value 9 is object 8, which isn't there.
  mask.values[0] = 9;
  const auto problems = rubblesim::checkMaskIds(mask, frame.poses, "m");
  REQUIRE(problems.size() == 1);
  CHECK(problems[0] == "m: mask value 9 is object 8, which the poses don't "
                       "list");
}

TEST_CASE("Export stats: one row per file, totals per kind") {
  const std::vector<rubblesim::ExportTiming> timings = {
      {0, "rgb", 2.0, 1000},
      {0, "depth", 1.0, 400},
      {60, "rgb", 4.0, 1200},
      {60, "depth", 3.0, 500}};
  std::ostringstream csv;
  rubblesim::writeExportStatsCsv(csv, timings);
  CHECK(csv.str() == "frame,kind,ms,bytes\n0,rgb,2.000,1000\n"
                     "0,depth,1.000,400\n60,rgb,4.000,1200\n"
                     "60,depth,3.000,500\n");
  const auto kinds = rubblesim::summariseExport(timings);
  REQUIRE(kinds.size() == 2);
  CHECK(kinds[0].kind == "rgb");
  CHECK(kinds[0].files == 2);
  CHECK(kinds[0].meanMilliseconds == doctest::Approx(3.0));
  CHECK(kinds[0].maxMilliseconds == 4.0);
  CHECK(kinds[0].totalBytes == 2200);
  CHECK(kinds[1].meanMilliseconds == doctest::Approx(2.0));
}
