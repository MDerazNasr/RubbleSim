#include "rubblesim/rendering/Camera.h"

#include <doctest/doctest.h>
#include <glm/vec4.hpp>

#include <cmath>

using rubblesim::Camera;
using rubblesim::projectionMatrix;
using rubblesim::viewMatrix;

namespace {

void checkNear(const glm::vec3 &actual, const glm::vec3 &expected) {
  for (int i = 0; i < 3; ++i) {
    CAPTURE(i);
    CHECK(actual[i] == doctest::Approx(expected[i]));
  }
}

glm::vec3 toView(const Camera &camera, const glm::vec3 &worldPoint) {
  return glm::vec3(viewMatrix(camera) * glm::vec4(worldPoint, 1.0F));
}

// Projects a view-space point and divides by w, as the GPU does. Visible points
// end up between -1 and 1 on every axis (normalized device coordinates).
glm::vec3 toNdc(const glm::mat4 &projection, const glm::vec3 &viewPoint) {
  const glm::vec4 clip = projection * glm::vec4(viewPoint, 1.0F);
  return glm::vec3(clip) / clip.w;
}

} // namespace

TEST_CASE("View matrix puts the camera at the origin") {
  const Camera camera;

  checkNear(toView(camera, camera.position), glm::vec3(0.0F, 0.0F, 0.0F));
}

TEST_CASE("View matrix puts the target straight ahead, down -Z") {
  Camera camera;
  camera.position = {3.0F, 0.0F, 4.0F}; // 5 m from the origin

  checkNear(toView(camera, camera.target), glm::vec3(0.0F, 0.0F, -5.0F));
}

// From +X looking at the origin, world -Z is on the right and +Y is up.
TEST_CASE("View matrix keeps right and up the correct way round") {
  Camera camera;
  camera.position = {5.0F, 0.0F, 0.0F};

  checkNear(toView(camera, {0.0F, 0.0F, -1.0F}), glm::vec3(1.0F, 0.0F, -5.0F));
  checkNear(toView(camera, {0.0F, 1.0F, 0.0F}), glm::vec3(0.0F, 1.0F, -5.0F));
}

TEST_CASE("Projection maps near and far planes to -1 and 1") {
  Camera camera;
  camera.nearPlane = 1.0F;
  camera.farPlane = 10.0F;
  const glm::mat4 projection = projectionMatrix(camera, 800, 800);

  CHECK(toNdc(projection, {0.0F, 0.0F, -1.0F}).z == doctest::Approx(-1.0F));
  CHECK(toNdc(projection, {0.0F, 0.0F, -10.0F}).z == doctest::Approx(1.0F));
}

TEST_CASE("Projection makes an object twice as far look half as big") {
  const glm::mat4 projection = projectionMatrix(Camera{}, 800, 800);
  const float nearHeight = toNdc(projection, {0.0F, 1.0F, -5.0F}).y;
  const float farHeight = toNdc(projection, {0.0F, 1.0F, -10.0F}).y;

  CHECK(farHeight == doctest::Approx(nearHeight / 2.0F));
}

// At distance d the top edge of the picture is d * tan(fov / 2) up, and the
// right edge is that times width / height. 1280 x 720 is not a whole-number
// ratio, so this also catches integer division.
TEST_CASE("Projection edges follow the field of view and aspect ratio") {
  const Camera camera;
  const glm::mat4 projection = projectionMatrix(camera, 1280, 720);
  const float top = 5.0F * std::tan(camera.verticalFovRadians / 2.0F);
  const float right = top * 1280.0F / 720.0F;
  const glm::vec3 corner = toNdc(projection, {right, top, -5.0F});

  CHECK(corner.x == doctest::Approx(1.0F));
  CHECK(corner.y == doctest::Approx(1.0F));
}

TEST_CASE("Projection treats an empty framebuffer as square") {
  const Camera camera;
  const glm::mat4 square = projectionMatrix(camera, 800, 800);

  CHECK(projectionMatrix(camera, 0, 0) == square);
  CHECK(projectionMatrix(camera, 800, 0) == square);
}
