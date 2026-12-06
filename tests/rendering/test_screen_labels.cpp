// P5.7: world points projected to screen pixels, and object id labels.
#include "rubblesim/rendering/Camera.h"
#include "rubblesim/rendering/DebugOverlays.h"
#include "rubblesim/rendering/ScreenLabels.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using rubblesim::Object;
using rubblesim::projectToScreen;

namespace {

constexpr float kWidth = 1280.0F;
constexpr float kHeight = 720.0F;

// 5 m in front of the origin, looking at it; 60 degrees top to bottom.
rubblesim::Camera frontCamera() {
  rubblesim::Camera camera;
  camera.position = {0.0F, 0.0F, 5.0F};
  camera.target = {0.0F, 0.0F, 0.0F};
  return camera;
}

glm::mat4 viewProjection(const rubblesim::Camera &camera) {
  return rubblesim::projectionMatrix(camera, 1280, 720) *
         rubblesim::viewMatrix(camera);
}

} // namespace

TEST_CASE("Points project to the pixels perspective puts them on") {
  const glm::mat4 vp = viewProjection(frontCamera());
  // The target is the centre of the picture.
  const auto centre = projectToScreen({0, 0, 0}, vp, kWidth, kHeight);
  REQUIRE(centre);
  CHECK(centre->x == doctest::Approx(640.0F));
  CHECK(centre->y == doctest::Approx(360.0F));
  // 1 m up at 5 m away: up by 1 / (5 tan 30°) of half the height. Screen y
  // counts down, so the pixel row is smaller.
  const float halfHeightAt5 = 5.0F * std::tan(0.5236F);
  const auto up = projectToScreen({0, 1, 0}, vp, kWidth, kHeight);
  REQUIRE(up);
  CHECK(up->y == doctest::Approx(360.0F * (1.0F - 1.0F / halfHeightAt5)));
  // 1 m right: the picture is 16/9 as wide as it is high.
  const auto right = projectToScreen({1, 0, 0}, vp, kWidth, kHeight);
  REQUIRE(right);
  CHECK(right->x == doctest::Approx(640.0F * (1.0F + 1.0F / (halfHeightAt5 *
                                                             16.0F / 9.0F))));
  // Twice as far, half as far from the centre.
  const auto further = projectToScreen({0, 1, -5}, vp, kWidth, kHeight);
  REQUIRE(further);
  CHECK(360.0F - further->y == doctest::Approx(0.5F * (360.0F - up->y)));
}

TEST_CASE("Points behind the camera or outside the picture have no pixel") {
  const glm::mat4 vp = viewProjection(frontCamera());
  CHECK_FALSE(projectToScreen({0, 0, 10}, vp, kWidth, kHeight));   // behind
  CHECK_FALSE(projectToScreen({0, 0, 5}, vp, kWidth, kHeight));    // at the eye
  CHECK_FALSE(projectToScreen({100, 0, 0}, vp, kWidth, kHeight));  // far right
  CHECK_FALSE(projectToScreen({0, -50, 0}, vp, kWidth, kHeight));  // below
  CHECK_FALSE(projectToScreen({0, 0, -200}, vp, kWidth, kHeight)); // too far
}

TEST_CASE("Each visible object gets its id above it, far labels first") {
  const rubblesim::Camera camera = frontCamera();
  const glm::mat4 vp = viewProjection(camera);
  std::vector<Object> objects(3);
  for (std::uint32_t id = 0; id < 3; ++id) {
    objects[id].id = id;
    objects[id].bounds = {{-0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, 0.5F}};
  }
  objects[0].transform.position = {0, 0, 0}; // near, awake
  objects[0].bounds.max.y = 0.5F;
  objects[1].transform.position = {0, 0, 20}; // behind the camera
  objects[2].transform.position = {1, 0, -3}; // further, asleep
  objects[2].bounds = {{0.5F, -0.5F, -3.5F}, {1.5F, 0.5F, -2.5F}};
  objects[2].isSleeping = true;

  const auto labels =
      rubblesim::objectLabels(objects, vp, camera.position, kWidth, kHeight);
  REQUIRE(labels.size() == 2);
  // Far to near: object 2 (8 m) before object 0 (5 m).
  CHECK(labels[0].text == "2");
  CHECK(labels[1].text == "0");
  CHECK(labels[0].distance > labels[1].distance);
  CHECK(labels[0].color == rubblesim::debugColor::kAsleep);
  CHECK(labels[1].color == rubblesim::debugColor::kAwake);
  // Pinned at the top of the bounds above the centre, not at the centre.
  const auto top = projectToScreen({0, 0.5F, 0}, vp, kWidth, kHeight);
  REQUIRE(top);
  CHECK(labels[1].position.x == doctest::Approx(top->x));
  CHECK(labels[1].position.y == doctest::Approx(top->y));
}
