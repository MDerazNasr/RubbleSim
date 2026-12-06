#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>

using rubblesim::aabbOfShape;
using rubblesim::Shape;
using rubblesim::Transform;

namespace {

Transform turned(const glm::vec3 &scale, float degrees, const glm::vec3 &axis) {
  Transform transform;
  transform.position = {1.0F, 2.0F, 3.0F};
  transform.scale = scale;
  transform.rotation = glm::angleAxis(glm::radians(degrees), axis);
  return transform;
}

// Half the box's size on each axis.
glm::vec3 reach(const rubblesim::Aabb &box) {
  return 0.5F * (box.max - box.min);
}

void checkNear(const glm::vec3 &a, const glm::vec3 &b) {
  for (int i = 0; i < 3; ++i) {
    CHECK(a[i] == doctest::Approx(b[i]).epsilon(1e-5));
  }
}

} // namespace

TEST_CASE("A turned ball's bounds stay the ball's") {
  const Transform ball =
      turned(glm::vec3(0.4F), 37.0F, glm::normalize(glm::vec3(1, 2, 3)));
  const rubblesim::Aabb box = aabbOfShape(Shape::Sphere, ball);
  checkNear(reach(box), glm::vec3(0.2F));
  checkNear(0.5F * (box.min + box.max), ball.position);
  // The turned-cube box is bigger: the reason for aabbOfShape.
  CHECK(reach(rubblesim::aabbFromTransform(ball)).x > 0.25F);
}

TEST_CASE("A cylinder's bounds follow its axis") {
  // 0.2 across, 1.0 long. Upright: 0.1, 0.5, 0.1.
  checkNear(reach(aabbOfShape(Shape::Cylinder,
                              turned({0.2F, 1.0F, 0.2F}, 0.0F, {0, 0, 1}))),
            {0.1F, 0.5F, 0.1F});
  // Lying along x: 0.5, 0.1, 0.1.
  checkNear(reach(aabbOfShape(Shape::Cylinder,
                              turned({0.2F, 1.0F, 0.2F}, 90.0F, {0, 0, 1}))),
            {0.5F, 0.1F, 0.1F});
  // Tilted 45 degrees towards x: the ends' discs reach out too.
  const float s = std::sqrt(0.5F);
  checkNear(reach(aabbOfShape(Shape::Cylinder,
                              turned({0.2F, 1.0F, 0.2F}, 45.0F, {0, 0, 1}))),
            {0.5F * s + 0.1F * s, 0.5F * s + 0.1F * s, 0.1F});
}

TEST_CASE("A capsule's bounds: its straight part along the axis, plus radius") {
  // 0.2 across, 1.0 long including the ends: straight half-length 0.4.
  checkNear(reach(aabbOfShape(Shape::Capsule,
                              turned({0.2F, 1.0F, 0.2F}, 90.0F, {0, 0, 1}))),
            {0.5F, 0.1F, 0.1F});
  const float s = std::sqrt(0.5F);
  checkNear(reach(aabbOfShape(Shape::Capsule,
                              turned({0.2F, 1.0F, 0.2F}, 45.0F, {1, 0, 0}))),
            {0.1F, 0.4F * s + 0.1F, 0.4F * s + 0.1F});
}

TEST_CASE("Boxes are the same either way") {
  const Transform box = turned({0.3F, 0.5F, 0.7F}, 30.0F, {0, 1, 0});
  const rubblesim::Aabb a = aabbOfShape(Shape::Box, box);
  const rubblesim::Aabb b = rubblesim::aabbFromTransform(box);
  checkNear(a.min, b.min);
  checkNear(a.max, b.max);
}

// Each engine decides an object's bounds, from the moment it is added.
TEST_CASE("Added objects get their engine's bounds") {
  rubblesim::Object pipe;
  pipe.shape = Shape::Cylinder;
  pipe.transform = turned({0.2F, 1.0F, 0.2F}, 45.0F, {0, 0, 1});
  for (const auto engine :
       {rubblesim::PhysicsEngine::Box, rubblesim::PhysicsEngine::Mujoco}) {
    rubblesim::PhysicsSettings settings;
    settings.engine = engine;
    rubblesim::World world(1.0F / 120.0F, settings);
    const rubblesim::Aabb bounds =
        world.objects()[world.addObject(pipe)].bounds;
    const rubblesim::Aabb expected =
        engine == rubblesim::PhysicsEngine::Box
            ? rubblesim::aabbFromTransform(pipe.transform)
            : aabbOfShape(Shape::Cylinder, pipe.transform);
    checkNear(bounds.min, expected.min);
    checkNear(bounds.max, expected.max);
  }
}

// After stepping too: a ball rolling on MuJoCo keeps tight bounds, never the
// turned cube's.
TEST_CASE("A rolling ball's bounds on MuJoCo stay its own") {
  rubblesim::PhysicsSettings settings;
  settings.engine = rubblesim::PhysicsEngine::Mujoco;
  rubblesim::World world(1.0F / 120.0F, settings);
  rubblesim::Object ball;
  ball.shape = Shape::Sphere;
  ball.transform.position = {0.0F, 0.1F, 0.0F};
  ball.transform.scale = glm::vec3(0.2F);
  ball.velocity = {1.0F, 0.0F, 0.0F};
  ball.angularVelocity = {0.0F, 0.0F, -10.0F}; // rolling
  world.addObject(ball);
  for (int tick = 0; tick < 30; ++tick) {
    world.step({});
    const rubblesim::Object &now = world.objects()[0];
    CAPTURE(tick);
    checkNear(reach(now.bounds), glm::vec3(0.1F));
  }
}
