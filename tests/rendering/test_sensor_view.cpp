// P9.10: the sensor in the app: its frustum and its contacts picture.
#include "rubblesim/rendering/Sensor.h"
#include "rubblesim/rendering/SensorView.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <cmath>

using rubblesim::SensorSpec;

namespace {

SensorSpec tiltedSensor() {
  SensorSpec sensor;
  sensor.position = {2.0F, 5.0F, 6.0F};
  sensor.lookAt = {-1.0F, 0.0F, 0.5F};
  sensor.verticalFovDegrees = 50.0F;
  sensor.width = 640;
  sensor.height = 360;
  return sensor;
}

} // namespace

TEST_CASE("Sensor modes by name") {
  for (const rubblesim::SensorMode mode : rubblesim::kSensorModes) {
    CHECK(rubblesim::sensorModeNamed(rubblesim::sensorModeName(mode)) == mode);
  }
  CHECK(rubblesim::sensorModeName(rubblesim::SensorMode::ObjectIds) == "ids");
  CHECK_FALSE(rubblesim::sensorModeNamed("rgb"));
}

TEST_CASE("Frustum corners land on the image's corners") {
  const SensorSpec sensor = tiltedSensor();
  const auto corners = rubblesim::frustumCorners(sensor, 4.0F);
  const glm::vec3 axis = glm::normalize(sensor.lookAt - sensor.position);
  const glm::vec3 centre = sensor.position + axis * 4.0F;
  // Halfway from the centre to each corner is a quarter of the way into the
  // picture from that corner: top-left, top-right, bottom-right, bottom-left.
  const glm::vec2 expected[4] = {
      {160.0F, 90.0F}, {480.0F, 90.0F}, {480.0F, 270.0F}, {160.0F, 270.0F}};
  for (int i = 0; i < 4; ++i) {
    CAPTURE(i);
    // Each corner is `distance` along the axis.
    CHECK(glm::dot(corners[i] - sensor.position, axis) ==
          doctest::Approx(4.0F));
    const auto pixel =
        rubblesim::projectToPixel(sensor, (centre + corners[i]) * 0.5F);
    REQUIRE(pixel);
    CHECK(pixel->x == doctest::Approx(expected[i].x).epsilon(1e-3));
    CHECK(pixel->y == doctest::Approx(expected[i].y).epsilon(1e-3));
  }
  // The rectangle has the image's shape.
  CHECK(glm::length(corners[1] - corners[0]) /
            glm::length(corners[3] - corners[0]) ==
        doctest::Approx(640.0 / 360.0));
}

TEST_CASE("The frustum overlay: lens, rectangle, up triangle and target") {
  rubblesim::DebugLines lines;
  rubblesim::addSensorFrustum(lines, tiltedSensor());
  // 4 from the lens, 4 round the rectangle, 2 for the triangle, 2 for the
  // cross; all on top, all magenta.
  CHECK(lines.lineCount() == 12);
  CHECK(lines.data(rubblesim::DebugLayer::Scene).empty());
  for (const auto &v : lines.data(rubblesim::DebugLayer::OnTop)) {
    CHECK(v.color == rubblesim::kSensorColour);
  }
  // Lens first; the triangle's tip (vertex 17) stands above the top edge,
  // further from the bottom edge than the top edge is.
  const auto &v = lines.data(rubblesim::DebugLayer::OnTop);
  CHECK(v[0].position == tiltedSensor().position);
  const SensorSpec sensor = tiltedSensor();
  const auto corners = rubblesim::frustumCorners(
      sensor, glm::length(sensor.lookAt - sensor.position));
  const glm::vec3 topMiddle = (corners[0] + corners[1]) * 0.5F;
  const glm::vec3 bottomMiddle = (corners[2] + corners[3]) * 0.5F;
  CHECK(glm::length(v[17].position - bottomMiddle) >
        glm::length(topMiddle - bottomMiddle) + 0.1F);
}

TEST_CASE("Contacts are marked where the sensor sees them") {
  const SensorSpec sensor = tiltedSensor();
  rubblesim::Image picture(640, 360, {0, 0, 0, 255});
  rubblesim::Contact seen;
  seen.point = sensor.lookAt; // the picture's centre
  seen.normalImpulse = 1.0F;  // half = 1 + 4 = 5 pixels
  rubblesim::Contact behind;
  behind.point = sensor.position + (sensor.position - sensor.lookAt);
  const rubblesim::Contact both[] = {seen, behind};
  CHECK(rubblesim::markContacts(picture, sensor, both) == 1);
  const glm::u8vec4 orange{255, 80, 30, 255};
  CHECK(picture.pixel(320, 180) == orange);
  CHECK(picture.pixel(325, 185) == orange);
  CHECK(picture.pixel(326, 180) != orange); // the rim
  CHECK(picture.pixel(340, 180) == glm::u8vec4{0, 0, 0, 255});
  // A harder push makes a bigger mark; a half-size picture halves positions.
  rubblesim::Image half(320, 180, {0, 0, 0, 255});
  seen.normalImpulse = 4.0F; // half = 1 + 8 = 9
  const rubblesim::Contact one[] = {seen};
  rubblesim::markContacts(half, sensor, one);
  CHECK(half.pixel(160 + 9, 90) == orange);
  CHECK(half.pixel(160 + 10, 90) != orange);
}
