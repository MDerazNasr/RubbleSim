#include "rubblesim/rendering/OrbitCamera.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <cmath>

using rubblesim::Camera;
using rubblesim::OrbitCamera;

TEST_CASE("Orbit camera looks from +Z at zero angles") {
  OrbitCamera orbit;
  orbit.distance = 5.0F;
  orbit.yawRadians = 0.0F;
  orbit.pitchRadians = 0.0F;

  CHECK(orbit.toCamera().position == glm::vec3(0.0F, 0.0F, 5.0F));
}

TEST_CASE("Orbiting keeps the distance to the target") {
  OrbitCamera orbit;
  orbit.target = {1.0F, 2.0F, 3.0F};
  orbit.orbit({120.0F, -40.0F});
  const Camera camera = orbit.toCamera();

  CHECK(camera.target == orbit.target);
  CHECK(glm::distance(camera.position, camera.target) ==
        doctest::Approx(orbit.distance));
}

// Dragging right and down turns the scene that way: the camera goes left and
// up.
TEST_CASE("Orbiting follows the mouse direction") {
  OrbitCamera orbit;
  orbit.yawRadians = 0.0F;
  orbit.pitchRadians = 0.0F;
  orbit.orbit({50.0F, 50.0F});

  CHECK(orbit.toCamera().position.x < 0.0F);
  CHECK(orbit.toCamera().position.y > 0.0F);
}

TEST_CASE("Orbiting cannot flip over the top or break the view matrix") {
  for (const float drag : {100000.0F, -100000.0F}) {
    OrbitCamera orbit;
    orbit.orbit({0.0F, drag});

    CHECK(std::abs(orbit.pitchRadians) < 1.5708F);
    CHECK(std::isfinite(viewMatrix(orbit.toCamera())[0][0]));
  }
}

// After panning by (64, 36) units in a 1280 x 720 window, the old target must
// appear 64 to the right of the centre and 36 below it.
TEST_CASE("Panning moves the scene exactly with the mouse") {
  OrbitCamera orbit;
  const glm::vec4 oldTarget(orbit.target, 1.0F);
  orbit.pan({64.0F, 36.0F}, 720);

  const Camera camera = orbit.toCamera();
  const glm::vec4 clip =
      projectionMatrix(camera, 1280, 720) * viewMatrix(camera) * oldTarget;
  CHECK(clip.x / clip.w * 640.0F == doctest::Approx(64.0F).epsilon(0.001));
  CHECK(clip.y / clip.w * 360.0F == doctest::Approx(-36.0F).epsilon(0.001));
}

TEST_CASE("Panning a window with no height does nothing") {
  OrbitCamera orbit;
  orbit.pan({10.0F, 10.0F}, 0);

  CHECK(orbit.target == glm::vec3(0.0F, 0.0F, 0.0F));
}

TEST_CASE("Zooming is reversible and limited") {
  OrbitCamera orbit;
  const float start = orbit.distance;
  orbit.zoom(1.0F);
  CHECK(orbit.distance < start);
  orbit.zoom(-1.0F);
  CHECK(orbit.distance == doctest::Approx(start));

  orbit.zoom(1000.0F);
  CHECK(orbit.distance == doctest::Approx(0.5F));
  orbit.zoom(-1000.0F);
  CHECK(orbit.distance == doctest::Approx(50.0F));
}
