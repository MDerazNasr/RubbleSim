#include "rubblesim/rendering/IdMask.h"

#include <cmath>
#include <fstream>
#include <stdexcept>

namespace rubblesim {

IdImage idsFromBuffer(int width, int height,
                      std::span<const std::uint32_t> bottomUp) {
  if (width < 0 || height < 0 ||
      bottomUp.size() !=
          static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
    throw std::invalid_argument("idsFromBuffer: the values don't match the "
                                "size");
  }
  IdImage mask;
  mask.width = width;
  mask.height = height;
  mask.ids.resize(bottomUp.size());
  for (int y = 0; y < height; ++y) {
    const auto from = static_cast<std::size_t>(height - 1 - y) *
                      static_cast<std::size_t>(width);
    const auto to =
        static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    for (int x = 0; x < width; ++x) {
      mask.ids[to + static_cast<std::size_t>(x)] =
          bottomUp[from + static_cast<std::size_t>(x)];
    }
  }
  return mask;
}

void saveIdPgm(const IdImage &mask, const std::filesystem::path &path) {
  std::vector<char> bytes(mask.ids.size() * 2);
  for (std::size_t i = 0; i < mask.ids.size(); ++i) {
    if (mask.ids[i] > 65535) {
      throw ImageError("object id " + std::to_string(mask.ids[i] - 1) +
                       " doesn't fit a 16-bit mask");
    }
    bytes[2 * i] = static_cast<char>(mask.ids[i] >> 8);
    bytes[2 * i + 1] = static_cast<char>(mask.ids[i] & 0xFF);
  }
  std::ofstream file(path, std::ios::binary);
  file << "P5\n" << mask.width << " " << mask.height << "\n65535\n";
  file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  file.close();
  if (file.fail()) {
    throw ImageError("can't write " + path.string());
  }
}

void saveIdPng16(const IdImage &mask, const std::filesystem::path &path) {
  Grey16Image image{mask.width, mask.height, {}};
  image.values.reserve(mask.ids.size());
  for (const std::uint32_t id : mask.ids) {
    if (id > 65535) {
      throw ImageError("object id " + std::to_string(id - 1) +
                       " doesn't fit a 16-bit mask");
    }
    image.values.push_back(static_cast<std::uint16_t>(id));
  }
  savePng16(image, path);
}

glm::u8vec4 idColour(std::uint32_t maskId) {
  if (maskId == 0) {
    return {0, 0, 0, 255};
  }
  // Hue steps of the golden ratio's fraction (0.618...) never repeat and
  // keep consecutive ids far apart on the wheel.
  const double hue =
      std::fmod(static_cast<double>(maskId) * 0.618033988749895, 1.0) * 6.0;
  const int sector = static_cast<int>(hue);
  const double f = hue - sector;
  const double v = 0.95;
  const double s = 0.75;
  const double p = v * (1 - s);
  const double q = v * (1 - s * f);
  const double t = v * (1 - s * (1 - f));
  double r = v;
  double g = t;
  double b = p;
  switch (sector) {
  case 1:
    r = q;
    g = v;
    b = p;
    break;
  case 2:
    r = p;
    g = v;
    b = t;
    break;
  case 3:
    r = p;
    g = q;
    b = v;
    break;
  case 4:
    r = t;
    g = p;
    b = v;
    break;
  case 5:
    r = v;
    g = p;
    b = q;
    break;
  default:
    break;
  }
  const auto byte = [](double x) {
    return static_cast<std::uint8_t>(std::lround(x * 255.0));
  };
  return {byte(r), byte(g), byte(b), 255};
}

Image idPreview(const IdImage &mask) {
  Image image(mask.width, mask.height, {0, 0, 0, 255});
  for (int y = 0; y < mask.height; ++y) {
    for (int x = 0; x < mask.width; ++x) {
      image.setPixel(x, y, idColour(mask.at(x, y)));
    }
  }
  return image;
}

} // namespace rubblesim
