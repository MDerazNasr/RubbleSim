// P9.7: a frame's poses and contacts as JSON.
#include "rubblesim/export/FrameExport.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <stdexcept>
#include <vector>

using nlohmann::json;

namespace {

struct TwoObjects {
  std::vector<rubblesim::Object> objects;
  std::vector<rubblesim::Contact> contacts;
  rubblesim::FrameSnapshot frame;

  TwoObjects() : objects(2), contacts(1) {
    objects[0].id = 0;
    objects[0].isStatic = true;
    objects[0].transform.scale = {8.0F, 0.1F, 8.0F};
    objects[1].id = 1;
    objects[1].shape = rubblesim::Shape::Cylinder;
    objects[1].transform.position = {0.1F, 0.25F, -2.0F};
    objects[1].transform.rotation =
        glm::angleAxis(0.7F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)));
    objects[1].transform.scale = {0.3F, 1.2F, 0.3F};
    objects[1].velocity = {0.5F, -0.125F, 2.0F};
    objects[1].angularVelocity = {0.0F, 3.0F, 0.0F};
    objects[1].mass = 12.5F;
    objects[1].friction = 0.6F;
    objects[1].restitution = 0.2F;
    objects[1].isSleeping = true;
    objects[1].bounds = {{-0.1F, 0.0F, -2.2F}, {0.3F, 0.5F, -1.8F}};
    contacts[0].first = 0;
    contacts[0].second = 1;
    contacts[0].point = {0.1F, 0.0F, -2.0F};
    contacts[0].normal = {0.0F, 1.0F, 0.0F};
    contacts[0].relativeVelocity = {0.0F, -0.25F, 0.0F};
    contacts[0].penetration = 0.003F;
    contacts[0].normalImpulse = 0.98F;
    contacts[0].frictionImpulse = {0.01F, 0.0F, -0.02F};
    frame.tick = 240;
    frame.timeSeconds = 2.0;
    frame.objects = objects;
    frame.contacts = contacts;
    frame.pusherId = 1;
  }
};

// The float exactly as written, read back: the JSON stores the float's
// double, so converting back to float must give the same bits.
float asFloat(const json &value) {
  return static_cast<float>(value.get<double>());
}

} // namespace

TEST_CASE("Poses: every field, every value exact") {
  const TwoObjects scene;
  const json poses = json::parse(rubblesim::posesJson(scene.frame));
  CHECK(poses["format"] == "rubblesim.poses");
  CHECK(poses["version"] == 1);
  CHECK(poses["frame_id"] == 240);
  CHECK(poses["time_seconds"] == 2.0);
  CHECK(poses["robot_object_id"] == 1);
  REQUIRE(poses["objects"].size() == 2);
  const json &o = poses["objects"][1];
  CHECK(o["object_id"] == 1);
  CHECK(o["shape_type"] == "cylinder");
  CHECK(asFloat(o["size"][1]) == 1.2F);
  CHECK(asFloat(o["position"][0]) == 0.1F);
  CHECK(asFloat(o["position"][2]) == -2.0F);
  const glm::quat &q = scene.objects[1].transform.rotation;
  CHECK(asFloat(o["orientation"]["w"]) == q.w);
  CHECK(asFloat(o["orientation"]["x"]) == q.x);
  CHECK(asFloat(o["orientation"]["y"]) == q.y);
  CHECK(asFloat(o["orientation"]["z"]) == q.z);
  CHECK(asFloat(o["linear_velocity"][1]) == -0.125F);
  CHECK(asFloat(o["angular_velocity"][1]) == 3.0F);
  CHECK(asFloat(o["mass"]) == 12.5F);
  CHECK(asFloat(o["friction"]) == 0.6F);
  CHECK(asFloat(o["restitution"]) == 0.2F);
  CHECK(o["is_static"] == false);
  CHECK(o["is_kinematic"] == false);
  CHECK(o["is_sleeping"] == true);
  CHECK(o["bounding_volume"]["type"] == "aabb");
  CHECK(asFloat(o["bounding_volume"]["min"][2]) == -2.2F);
  CHECK(asFloat(o["bounding_volume"]["max"][1]) == 0.5F);
  CHECK(poses["objects"][0]["is_static"] == true);
  // The same frame always gives the same bytes.
  CHECK(rubblesim::posesJson(scene.frame) == rubblesim::posesJson(scene.frame));
}

TEST_CASE("No robot: robot_object_id is null") {
  TwoObjects scene;
  scene.frame.pusherId.reset();
  CHECK(json::parse(rubblesim::posesJson(scene.frame))["robot_object_id"]
            .is_null());
}

TEST_CASE("Contacts: the pair, where, which way, and how hard") {
  const TwoObjects scene;
  const json contacts = json::parse(rubblesim::contactsJson(scene.frame));
  CHECK(contacts["format"] == "rubblesim.contacts");
  CHECK(contacts["frame_id"] == 240);
  REQUIRE(contacts["contact_pairs"].size() == 1);
  const json &c = contacts["contact_pairs"][0];
  CHECK(c["frame_id"] == 240);
  CHECK(c["object_a"] == 0);
  CHECK(c["object_b"] == 1);
  CHECK(asFloat(c["contact_position"][2]) == -2.0F);
  CHECK(asFloat(c["contact_normal"][1]) == 1.0F);
  CHECK(asFloat(c["relative_velocity"][1]) == -0.25F);
  CHECK(asFloat(c["penetration"]) == 0.003F);
  CHECK(asFloat(c["contact_strength_proxy"]) == 0.98F);
  CHECK(asFloat(c["friction_impulse"][2]) == -0.02F);
  TwoObjects none;
  none.frame.contacts = {};
  CHECK(json::parse(rubblesim::contactsJson(none.frame))["contact_pairs"]
            .empty());
}

TEST_CASE("Shape names, and files that can't be written") {
  using rubblesim::Shape;
  CHECK(std::string(rubblesim::shapeName(Shape::Box)) == "box");
  CHECK(std::string(rubblesim::shapeName(Shape::Sphere)) == "sphere");
  CHECK(std::string(rubblesim::shapeName(Shape::Capsule)) == "capsule");
  CHECK_THROWS_AS(rubblesim::writeText(std::filesystem::temp_directory_path() /
                                           "no/such/dir/poses.json",
                                       "{}"),
                  std::runtime_error);
}
