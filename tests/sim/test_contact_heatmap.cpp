// P9.6: adding up where the contacts pushed.
#include "rubblesim/rendering/HeatmapView.h"
#include "rubblesim/sim/ContactHeatmap.h"

#include <doctest/doctest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

using rubblesim::Contact;
using rubblesim::ContactHeatmap;

namespace {

Contact push(float x, float z, float impulse) {
  Contact contact;
  contact.point = {x, 0.3F, z};
  contact.normalImpulse = impulse;
  return contact;
}

} // namespace

TEST_CASE("Impulses add up in the cell under each contact point") {
  // 4 x 2 m in 1 m cells: 4 columns along x, 2 rows along z.
  ContactHeatmap heatmap({-2.0F, -1.0F}, {2.0F, 1.0F}, 1.0F);
  CHECK(heatmap.width() == 4);
  CHECK(heatmap.depth() == 2);
  const std::vector<Contact> step{
      push(-1.5F, -0.5F, 2.0F), push(-1.2F, -0.1F, 0.5F), // same cell
      push(1.5F, 0.5F, 4.0F), push(9.0F, 0.0F, 100.0F),   // outside
      push(0.5F, 0.5F, -3.0F)};                           // no pull
  heatmap.add(step);
  heatmap.add(step); // a second step: it all adds up again
  CHECK(heatmap.at(0, 0) == doctest::Approx(5.0));
  CHECK(heatmap.at(3, 1) == doctest::Approx(8.0));
  CHECK(heatmap.at(2, 1) == 0.0);
  CHECK(heatmap.largest() == doctest::Approx(8.0));
  CHECK(heatmap.total() == doctest::Approx(13.0));
  heatmap.clear();
  CHECK(heatmap.total() == 0.0);
  CHECK_THROWS_AS(ContactHeatmap({0.0F, 0.0F}, {1.0F, 1.0F}, 0.0F),
                  std::invalid_argument);
  CHECK_THROWS_AS(ContactHeatmap({1.0F, 0.0F}, {1.0F, 1.0F}, 0.5F),
                  std::invalid_argument);
}

TEST_CASE(
    "Points on a cell edge go to the cell above it; the far edge is out") {
  ContactHeatmap heatmap({0.0F, 0.0F}, {2.0F, 2.0F}, 1.0F);
  heatmap.add(std::vector{push(1.0F, 1.0F, 1.0F), push(2.0F, 0.5F, 7.0F),
                          push(0.0F, 0.0F, 3.0F)});
  CHECK(heatmap.at(1, 1) == 1.0); // (1, 1) starts cell (1, 1)
  CHECK(heatmap.at(0, 0) == 3.0); // the near corner is in
  CHECK(heatmap.total() == 4.0);  // x = 2 is past the last cell
}

TEST_CASE("The heat ramp and the picture, on a log scale") {
  CHECK(rubblesim::heatColour(0.0) == glm::u8vec4(0, 0, 0, 255));
  CHECK(rubblesim::heatColour(1.0) == glm::u8vec4(255, 255, 255, 255));
  CHECK(rubblesim::heatColour(2.0) == rubblesim::heatColour(1.0)); // clamped
  // Brighter as the share grows.
  int last = -1;
  for (double share = 0.0; share <= 1.0; share += 0.05) {
    const glm::u8vec4 c = rubblesim::heatColour(share);
    const int brightness = c.r + c.g + c.b;
    CHECK(brightness >= last);
    last = brightness;
  }
  ContactHeatmap heatmap({0.0F, 0.0F}, {3.0F, 1.0F}, 1.0F);
  heatmap.add(std::vector{push(0.5F, 0.5F, 1000.0F), push(1.5F, 0.5F, 1.0F)});
  const rubblesim::Image image = rubblesim::heatmapImage(heatmap);
  REQUIRE(image.width == 3);
  CHECK(image.pixel(0, 0) == glm::u8vec4(255, 255, 255, 255)); // the hottest
  CHECK(image.pixel(2, 0) == glm::u8vec4(0, 0, 0, 255));       // nothing
  // A thousandth of the hottest: log(2) / log(1001) = 10% of the way up,
  // visible (not black), where a linear scale would give 0.1%.
  CHECK(image.pixel(1, 0) ==
        rubblesim::heatColour(std::log(2.0) / std::log(1001.0)));
  CHECK(image.pixel(1, 0) != glm::u8vec4(0, 0, 0, 255));
  // Nothing at all: all black.
  ContactHeatmap empty({0.0F, 0.0F}, {1.0F, 1.0F}, 1.0F);
  CHECK(rubblesim::heatmapImage(empty).pixel(0, 0) ==
        glm::u8vec4(0, 0, 0, 255));
}
