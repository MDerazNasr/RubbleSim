#include "rubblesim/rendering/RobotModel.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>

using rubblesim::ModelPart;
using rubblesim::robotModel;
using rubblesim::Transform;

namespace {

// The default pusher: a 1.4 x 0.5 x 0.15 m blade standing on the floor at
// the origin, pushing towards -z.
Transform blade(float headingRadians = 0.0F) {
  Transform t;
  t.position = {0.0F, 0.25F, 0.0F};
  t.rotation = glm::angleAxis(headingRadians, glm::vec3(0.0F, 1.0F, 0.0F));
  t.scale = {1.4F, 0.5F, 0.15F};
  return t;
}

// A part's lowest and highest points (its corners, turned).
std::pair<float, float> heightRange(const ModelPart &part) {
  float low = 1e9F;
  float high = -1e9F;
  for (const float x : {-0.5F, 0.5F}) {
    for (const float y : {-0.5F, 0.5F}) {
      for (const float z : {-0.5F, 0.5F}) {
        const glm::vec3 corner =
            part.transform.position +
            part.transform.rotation *
                (glm::vec3(x, y, z) * part.transform.scale);
        low = std::min(low, corner.y);
        high = std::max(high, corner.y);
      }
    }
  }
  return {low, high};
}

} // namespace

TEST_CASE(
    "The robot has legs, feet, a body, a head, an antenna, arms and hands") {
  const std::vector<ModelPart> parts = robotModel(blade());
  // 2 legs, 2 feet, body, head, antenna rod and ball, 2 arms, 2 hands.
  CHECK(parts.size() == 12);
  const auto count = [&](const std::string &texture) {
    return std::count_if(parts.begin(), parts.end(), [&](const ModelPart &p) {
      return p.texture == texture;
    });
  };
  CHECK(count("robot/head.png") == 1);
  CHECK(count("robot/body.png") == 1);
  CHECK(count("robot/limb.png") == 8);
}

TEST_CASE("It stands on the floor behind the blade, about 1.5 m tall") {
  const std::vector<ModelPart> parts = robotModel(blade());
  float lowest = 1e9F;
  float highest = -1e9F;
  for (const ModelPart &part : parts) {
    const auto [low, high] = heightRange(part);
    lowest = std::min(lowest, low);
    highest = std::max(highest, high);
    // Everything but the hands is behind the blade's back face (z = 0.075).
    if (part.transform.scale != glm::vec3(0.12F, 0.09F, 0.11F) &&
        part.texture != "robot/limb.png") {
      CHECK(part.transform.position.z > 0.075F);
    }
  }
  CHECK(lowest == doctest::Approx(0.0F).epsilon(0.001)); // feet on the floor
  CHECK(highest > 1.3F);
  CHECK(highest < 1.6F);
  // The head is above the body, and both face forward (-z): their front
  // picture, on the box's +z face, is turned half round.
  const ModelPart &body = parts[4];
  const ModelPart &head = parts[5];
  CHECK(body.texture == "robot/body.png");
  CHECK(head.transform.position.y > body.transform.position.y);
  const glm::vec3 front = head.transform.rotation * glm::vec3(0, 0, 1);
  CHECK(glm::length(front - glm::vec3(0, 0, -1)) < 1e-4F);
}

TEST_CASE("The hands grip the blade's top edge and the arms reach them") {
  const std::vector<ModelPart> parts = robotModel(blade());
  for (const std::size_t hand : {9U, 11U}) {
    const ModelPart &grip = parts[hand];
    const ModelPart &arm = parts[hand - 1];
    // On the blade's back, near its top (0.5 m).
    CHECK(grip.transform.position.y == doctest::Approx(0.47F));
    CHECK(grip.transform.position.z > 0.075F);
    CHECK(grip.transform.position.z < 0.2F);
    // The arm's far end is at the hand: centre + half its length along it.
    const glm::vec3 along = arm.transform.rotation * glm::vec3(0, 1, 0);
    const glm::vec3 end =
        arm.transform.position + along * (arm.transform.scale.y / 2.0F);
    CHECK(glm::length(end - grip.transform.position) < 1e-3F);
  }
}

TEST_CASE("The robot turns and moves with the blade") {
  const std::vector<ModelPart> straight = robotModel(blade());
  Transform turned = blade(glm::half_pi<float>()); // heading a quarter turn
  turned.position = {2.0F, 0.25F, -1.0F};
  const std::vector<ModelPart> moved = robotModel(turned);
  REQUIRE(moved.size() == straight.size());
  for (std::size_t i = 0; i < moved.size(); ++i) {
    CAPTURE(i);
    // Each part is the straight one turned about y and moved.
    const glm::vec3 offset =
        straight[i].transform.position - glm::vec3(0, 0.25F, 0);
    const glm::vec3 expected = turned.position + turned.rotation * offset;
    CHECK(glm::length(moved[i].transform.position - expected) < 1e-4F);
  }
}

TEST_CASE("Leaning tips the upper body; the hands stay on the blade") {
  rubblesim::RobotPose lean;
  lean.lean = 0.2F; // forwards
  const std::vector<ModelPart> upright = robotModel(blade());
  const std::vector<ModelPart> leaning = robotModel(blade(), lean);
  // The head moves forwards (towards -z, the blade) and down a little.
  CHECK(leaning[5].transform.position.z <
        upright[5].transform.position.z - 0.1F);
  CHECK(leaning[5].transform.position.y < upright[5].transform.position.y);
  // Hands: the same place.
  CHECK(leaning[9].transform.position == upright[9].transform.position);
  // Feet stay on the floor.
  CHECK(heightRange(leaning[1]).first == doctest::Approx(0.0F).epsilon(0.001));
}
