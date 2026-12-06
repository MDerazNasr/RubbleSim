#pragma once

#include "rubblesim/sim/Shape.h"
#include "rubblesim/sim/Transform.h"

#include <glm/vec3.hpp>

#include <string>
#include <vector>

namespace rubblesim {

// One piece of the robot model (P7.7): a shape placed in the world, with its
// texture (P7.3's robot pictures) and a tint.
struct ModelPart {
  Shape shape = Shape::Box;
  Transform transform;
  std::string texture;
  glm::vec3 color{1.0F, 1.0F, 1.0F};
};

// How the robot stands (P7.8 animates it): 0 is still and upright.
struct RobotPose {
  float walkPhase = 0.0F; // where in a stride, radians (one step per pi)
  float stride = 0.0F;    // how far the legs swing, 0 to 1
  float lean = 0.0F;      // forwards (+) into a push or back (-), radians
};

// The robot drawn behind the pusher's blade (P7.7), built from boxes, a
// cylinder and a ball in the learner's sprite design: dark body, cyan visor,
// amber chest grille and lights, arms reaching forward to grip the blade's
// top edge. Drawing only: the physics sees just the blade.
//
// `blade` is the pusher's transform (its scale is the blade's width, height
// and thickness); the robot stands on the floor behind the blade's back face
// (+z in the blade's own frame; the blade pushes towards -z) and turns with
// it. The parts are in world space.
std::vector<ModelPart> robotModel(const Transform &blade,
                                  const RobotPose &pose = {});

} // namespace rubblesim
