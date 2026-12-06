#include "rubblesim/rendering/RobotModel.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace rubblesim {

namespace {

// Measurements, metres, in the blade's frame: x across, y up, z backwards
// (away from what the blade pushes).
constexpr float kStandBack = 0.42F; // the body's centre behind the blade
constexpr float kLegLength = 0.42F;
constexpr glm::vec3 kLeg{0.12F, kLegLength, 0.14F};
constexpr glm::vec3 kFoot{0.15F, 0.06F, 0.22F};
constexpr glm::vec3 kTorso{0.46F, 0.48F, 0.32F};
constexpr glm::vec3 kHead{0.38F, 0.30F, 0.30F};
constexpr float kArmThickness = 0.1F;
constexpr glm::vec3 kHand{0.12F, 0.09F, 0.11F};

// The turn that takes +y to `direction` (a unit vector): about the axis
// perpendicular to both, by the angle between them.
glm::quat pointingAlong(const glm::vec3 &direction) {
  const glm::vec3 up{0.0F, 1.0F, 0.0F};
  const glm::vec3 axis = glm::cross(up, direction);
  const float length = glm::length(axis);
  if (length < 1e-6F) {
    return direction.y > 0.0F
               ? glm::quat(1, 0, 0, 0)
               : glm::angleAxis(glm::pi<float>(), glm::vec3(1, 0, 0));
  }
  const float angle = std::atan2(length, glm::dot(up, direction));
  return glm::angleAxis(angle, axis / length);
}

} // namespace

std::vector<ModelPart> robotModel(const Transform &blade,
                                  const RobotPose &pose) {
  const glm::vec3 bladeSize = blade.scale;
  const float floor = -bladeSize.y / 2.0F; // in the blade's frame
  // Leaning turns the upper body about the hips (a turn about x: forwards
  // is towards -z).
  const glm::vec3 hips{0.0F, floor + kLegLength, kStandBack};
  const glm::quat leanTurn = glm::angleAxis(-pose.lean, glm::vec3(1, 0, 0));
  const auto upper = [&](const glm::vec3 &point) {
    return hips + leanTurn * (point - hips);
  };
  // The robot's own front faces -z: turn the textured boxes (whose front
  // picture is on +z) half round.
  const glm::quat facing =
      glm::angleAxis(glm::pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F));

  // Parts in the blade's frame first; placed in the world at the end.
  std::vector<ModelPart> parts;
  const auto add = [&parts](Shape shape, const glm::vec3 &centre,
                            const glm::quat &turn, const glm::vec3 &size,
                            const std::string &texture,
                            const glm::vec3 &color = glm::vec3(1.0F)) {
    parts.push_back({shape, {centre, turn, size}, texture, color});
  };

  // Legs and feet: each leg swings about its hip, opposite to the other.
  for (const float side : {-1.0F, 1.0F}) {
    const float swing = pose.stride * 0.45F * std::sin(pose.walkPhase) * side;
    const glm::quat legTurn = glm::angleAxis(swing, glm::vec3(1, 0, 0));
    const glm::vec3 hip{side * 0.12F, floor + kLegLength, kStandBack};
    const glm::vec3 knee = hip + legTurn * glm::vec3(0, -kLegLength / 2.0F, 0);
    add(Shape::Box, knee, legTurn, kLeg, "robot/limb.png");
    const glm::vec3 ankle = hip + legTurn * glm::vec3(0, -kLegLength, 0);
    add(Shape::Box,
        {ankle.x, floor + kFoot.y / 2.0F + std::max(0.0F, ankle.y - floor),
         ankle.z - 0.03F},
        facing, kFoot, "robot/limb.png", glm::vec3(0.8F));
  }

  // Body and head, leaning with the pose.
  const glm::vec3 chest{0.0F, hips.y + kTorso.y / 2.0F + 0.02F, kStandBack};
  add(Shape::Box, upper(chest), leanTurn * facing, kTorso, "robot/body.png");
  const glm::vec3 head{0.0F, chest.y + kTorso.y / 2.0F + kHead.y / 2.0F + 0.02F,
                       kStandBack};
  add(Shape::Box, upper(head), leanTurn * facing, kHead, "robot/head.png");
  const glm::vec3 antenna =
      head + glm::vec3(0.0F, kHead.y / 2.0F + 0.09F, 0.0F);
  add(Shape::Cylinder, upper(antenna), leanTurn, {0.03F, 0.18F, 0.03F}, "",
      {0.25F, 0.26F, 0.3F});
  add(Shape::Sphere, upper(antenna + glm::vec3(0.0F, 0.11F, 0.0F)), leanTurn,
      glm::vec3(0.07F), "", {0.95F, 0.66F, 0.16F});

  // Arms: from the shoulders forward to the blade's top edge, where the
  // hands grip it (they stay on the blade whatever the lean).
  for (const float side : {-1.0F, 1.0F}) {
    const glm::vec3 shoulder =
        upper({side * (kTorso.x / 2.0F + kArmThickness / 2.0F),
               chest.y + kTorso.y / 2.0F - 0.08F, kStandBack});
    const glm::vec3 grip{side * 0.36F, bladeSize.y / 2.0F - 0.03F,
                         bladeSize.z / 2.0F + kHand.z / 2.0F};
    const glm::vec3 along = grip - shoulder;
    const float length = glm::length(along);
    add(Shape::Box, shoulder + along * 0.5F, pointingAlong(along / length),
        {kArmThickness, length, kArmThickness}, "robot/limb.png");
    add(Shape::Box, grip, facing, kHand, "robot/limb.png", glm::vec3(0.8F));
  }

  // Into the world: the blade's turn and position.
  for (ModelPart &part : parts) {
    part.transform.position =
        blade.position + blade.rotation * part.transform.position;
    part.transform.rotation = blade.rotation * part.transform.rotation;
  }
  return parts;
}

} // namespace rubblesim
