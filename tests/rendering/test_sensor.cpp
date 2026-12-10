// P9.1: the sensor camera and where points land in its image.
#include "rubblesim/rendering/Sensor.h"

#include <doctest/doctest.h>

#include <cmath>

using rubblesim::projectToPixel;
using rubblesim::SensorSpec;

namespace {

// Looking along -z from (0, 0, 5) at the origin, 90 degrees tall, 400 x 200.
SensorSpec straightAhead() {
  SensorSpec sensor;
  sensor.position = {0.0F, 0.0F, 5.0F};
  sensor.lookAt = {0.0F, 0.0F, 0.0F};
  sensor.verticalFovDegrees = 90.0F;
  sensor.width = 400;
  sensor.height = 200;
  sensor.nearMetres = 0.5F;
  sensor.farMetres = 20.0F;
  return sensor;
}

} // namespace

TEST_CASE("Where points land in the sensor's image") {
  const SensorSpec sensor = straightAhead();
  // The point looked at is the image's centre.
  const auto centre = projectToPixel(sensor, {0.0F, 0.0F, 0.0F});
  REQUIRE(centre);
  CHECK(centre->x == doctest::Approx(200.0F));
  CHECK(centre->y == doctest::Approx(100.0F));
  // 90 degrees tall: at 5 m away the picture is 10 m tall (tan 45 = 1) and,
  // at 2:1, 20 m wide. Half way to the right edge and to the top:
  const auto upRight = projectToPixel(sensor, {5.0F, 2.5F, 0.0F});
  REQUIRE(upRight);
  CHECK(upRight->x == doctest::Approx(300.0F)); // right: x grows
  CHECK(upRight->y == doctest::Approx(50.0F));  // up: y shrinks (rows down)
  // Further away, the same offset looks smaller.
  const auto far = projectToPixel(sensor, {5.0F, 2.5F, -5.0F});
  REQUIRE(far);
  CHECK(far->x == doctest::Approx(250.0F));
  CHECK(far->y == doctest::Approx(75.0F));
}

TEST_CASE("Points the sensor can't see have no pixel") {
  const SensorSpec sensor = straightAhead();
  CHECK_FALSE(projectToPixel(sensor, {0.0F, 0.0F, 6.0F}));   // behind it
  CHECK_FALSE(projectToPixel(sensor, {0.0F, 0.0F, 4.8F}));   // nearer than near
  CHECK_FALSE(projectToPixel(sensor, {0.0F, 0.0F, -16.0F})); // past far
  CHECK_FALSE(projectToPixel(sensor, {11.0F, 0.0F, 0.0F}));  // off the side
  CHECK_FALSE(projectToPixel(sensor, {0.0F, -5.5F, 0.0F}));  // below
  CHECK(projectToPixel(sensor, {0.0F, 0.0F, -14.9F}));       // just in range
}

TEST_CASE("A scenario's sensor, or the default one") {
  rubblesim::Scenario scenario;
  scenario.arena.width = 10.0F;
  scenario.arena.depth = 6.0F;
  const SensorSpec fallback = rubblesim::sensorOf(scenario);
  CHECK(fallback.position == glm::vec3(0.0F, 8.0F, 8.0F)); // 0.8 x 10 m
  CHECK(fallback.lookAt == glm::vec3(0.0F));
  CHECK(fallback.width == 640);
  CHECK(fallback.height == 480);
  CHECK(fallback.farMetres == doctest::Approx(30.0F));
  // The whole floor is in view: every corner lands in the image.
  for (const float x : {-5.0F, 5.0F}) {
    for (const float z : {-3.0F, 3.0F}) {
      CHECK(projectToPixel(fallback, {x, 0.0F, z}));
    }
  }
  SensorSpec mine = straightAhead();
  scenario.sensor = mine;
  CHECK(rubblesim::sensorOf(scenario).width == 400);
}

TEST_CASE("A sensor in a scenario file is read and checked") {
  const std::string base = R"({"name": "S", "seed": 1,
    "arena": {"width": 6, "depth": 6}, "objects": [])";
  const auto parse = [&base](const std::string &sensor) {
    return rubblesim::parseScenario(base + R"(, "sensor": )" + sensor + "}",
                                    "s.json");
  };
  const auto scenario = parse(R"({"position": [1, 2, 3], "look_at": [0, 0, 0],
      "fov_degrees": 45, "width": 320, "height": 200, "near": 0.2,
      "far": 9})");
  REQUIRE(scenario.sensor);
  CHECK(scenario.sensor->position == glm::vec3(1.0F, 2.0F, 3.0F));
  CHECK(scenario.sensor->verticalFovDegrees == 45.0F);
  CHECK(scenario.sensor->width == 320);
  CHECK(scenario.sensor->farMetres == 9.0F);
  using doctest::Contains;
  CHECK_THROWS_WITH(parse(R"({"near": 5, "far": 2})"),
                    Contains("far must be beyond near"));
  CHECK_THROWS_WITH(parse(R"({"position": [0, 5, 0], "look_at": [0, 0, 0]})"),
                    Contains("straight up or down"));
  CHECK_THROWS_WITH(parse(R"({"position": [1, 1, 1], "look_at": [1, 1, 1]})"),
                    Contains("must differ"));
  CHECK_THROWS_WITH(parse(R"({"width": 8})"), Contains("/sensor/width"));
}
