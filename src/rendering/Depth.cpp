#include "rubblesim/rendering/Depth.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace rubblesim {

double linearDepth(double depth, double nearMetres, double farMetres) {
  const double ndc = 2.0 * depth - 1.0;
  return 2.0 * nearMetres * farMetres /
         (farMetres + nearMetres - ndc * (farMetres - nearMetres));
}

DepthImage depthFromBuffer(int width, int height,
                           std::span<const float> bottomUp, double nearMetres,
                           double farMetres) {
  if (width < 0 || height < 0 ||
      bottomUp.size() !=
          static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
    throw std::invalid_argument("depthFromBuffer: the values don't match the "
                                "size");
  }
  DepthImage image;
  image.width = width;
  image.height = height;
  image.millimetres.resize(bottomUp.size());
  for (int y = 0; y < height; ++y) {
    // OpenGL's row 0 is the bottom (as in P9.2).
    const std::size_t from = static_cast<std::size_t>(height - 1 - y) *
                             static_cast<std::size_t>(width);
    const std::size_t to =
        static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    for (int x = 0; x < width; ++x) {
      const float depth = bottomUp[from + static_cast<std::size_t>(x)];
      std::uint16_t mm = 0; // nothing hit
      if (depth < 1.0F) {
        const double metres = linearDepth(depth, nearMetres, farMetres);
        mm = static_cast<std::uint16_t>(
            std::min(std::llround(metres * 1000.0), 65535LL));
      }
      image.millimetres[to + static_cast<std::size_t>(x)] = mm;
    }
  }
  return image;
}

void savePgm16(const DepthImage &depth, const std::filesystem::path &path) {
  std::ofstream file(path, std::ios::binary);
  file << "P5\n" << depth.width << " " << depth.height << "\n65535\n";
  std::vector<char> bytes(depth.millimetres.size() * 2);
  for (std::size_t i = 0; i < depth.millimetres.size(); ++i) {
    bytes[2 * i] = static_cast<char>(depth.millimetres[i] >> 8); // high first
    bytes[2 * i + 1] = static_cast<char>(depth.millimetres[i] & 0xFF);
  }
  file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  file.close();
  if (file.fail()) {
    throw ImageError("can't write " + path.string());
  }
}

Image depthPreview(const DepthImage &depth) {
  std::uint16_t nearest = 65535;
  std::uint16_t furthest = 0;
  for (const std::uint16_t mm : depth.millimetres) {
    if (mm != 0) {
      nearest = std::min(nearest, mm);
      furthest = std::max(furthest, mm);
    }
  }
  constexpr double kFarLevel = 40.0; // the furthest hit: dark, not black
  Image image(depth.width, depth.height, {0, 0, 0, 255});
  for (int y = 0; y < depth.height; ++y) {
    for (int x = 0; x < depth.width; ++x) {
      const std::uint16_t mm = depth.at(x, y);
      if (mm == 0) {
        continue; // nothing hit: black
      }
      const double share =
          furthest > nearest
              ? static_cast<double>(mm - nearest) / (furthest - nearest)
              : 0.0;
      const auto level = static_cast<std::uint8_t>(
          std::lround(255.0 - share * (255.0 - kFarLevel)));
      image.setPixel(x, y, {level, level, level, 255});
    }
  }
  return image;
}

void saveDepthPng16(const DepthImage &depth,
                    const std::filesystem::path &path) {
  savePng16(Grey16Image{depth.width, depth.height, depth.millimetres}, path);
}

} // namespace rubblesim
