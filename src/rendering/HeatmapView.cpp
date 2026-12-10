#include "rubblesim/rendering/HeatmapView.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace rubblesim {

glm::u8vec4 heatColour(double share) {
  // Stops along the ramp, evenly spaced from 0 to 1.
  static constexpr std::array<glm::u8vec3, 6> kStops{{{0, 0, 0},
                                                      {90, 10, 10},
                                                      {200, 30, 20},
                                                      {245, 130, 30},
                                                      {250, 220, 70},
                                                      {255, 255, 255}}};
  const double t = std::clamp(share, 0.0, 1.0) * (kStops.size() - 1);
  const auto i = std::min(static_cast<std::size_t>(t), kStops.size() - 2);
  const double f = t - static_cast<double>(i);
  const auto mix = [f](std::uint8_t a, std::uint8_t b) {
    return static_cast<std::uint8_t>(std::lround(a + (b - a) * f));
  };
  return {mix(kStops[i].r, kStops[i + 1].r), mix(kStops[i].g, kStops[i + 1].g),
          mix(kStops[i].b, kStops[i + 1].b), 255};
}

Image heatmapImage(const ContactHeatmap &heatmap) {
  Image image(heatmap.width(), heatmap.depth(), heatColour(0.0));
  const double largest = heatmap.largest();
  if (largest <= 0.0) {
    return image;
  }
  const double unit = largest / 1000.0;
  const double top = std::log1p(largest / unit);
  for (int row = 0; row < heatmap.depth(); ++row) {
    for (int column = 0; column < heatmap.width(); ++column) {
      const double value = heatmap.at(column, row);
      if (value > 0.0) {
        image.setPixel(column, row, heatColour(std::log1p(value / unit) / top));
      }
    }
  }
  return image;
}

} // namespace rubblesim
