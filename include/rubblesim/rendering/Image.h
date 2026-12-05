#pragma once

#include <glm/vec4.hpp>

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace rubblesim {

// A picture in memory (P7.2): width x height pixels, 4 bytes each (red,
// green, blue, alpha, 0 to 255), stored row by row from the TOP row down,
// the way PNG files and screens order them. No OpenGL here, so loading and
// generating images is tested in the core.
struct Image {
  int width = 0;
  int height = 0;
  std::vector<std::uint8_t> rgba; // width * height * 4 bytes

  Image() = default;
  // A picture filled with one colour.
  Image(int widthPixels, int heightPixels, glm::u8vec4 fill);

  glm::u8vec4 pixel(int x, int y) const;
  void setPixel(int x, int y, glm::u8vec4 colour);
};

class ImageError : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

// PNG (or any format stb_image reads) to an Image, always 4 channels. Throws
// ImageError naming the file if it can't be read.
Image loadImage(const std::filesystem::path &path);
// An Image to a PNG file. Throws ImageError if it can't be written.
void savePng(const Image &image, const std::filesystem::path &path);

// A test pattern: `cells` x `cells` squares alternating between two colours,
// `size` pixels across. The built-in texture "checker".
Image makeChecker(int size, int cells, glm::u8vec4 a, glm::u8vec4 b);

} // namespace rubblesim
