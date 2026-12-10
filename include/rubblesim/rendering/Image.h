#pragma once

#include <glm/vec4.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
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

// An Image to a binary PPM (RGB; alpha dropped). Throws ImageError if it
// can't be written.
void savePpm(const Image &image, const std::filesystem::path &path);

// Pixels as OpenGL reads them back (P9.2): RGBA, the FIRST row being the
// BOTTOM of the picture. Returns an Image the way files and screens count,
// top row first: row y of the result is row (height - 1 - y) of `rgba`.
// Throws std::invalid_argument if the size doesn't match.
Image fromBottomUpRows(int width, int height,
                       std::span<const std::uint8_t> rgba);

// A one-channel picture with 16 bits a pixel (P9.9): exact values such as
// depth in millimetres or object ids, which 8 bits (0 to 255) can't hold.
// Top row first, like Image.
struct Grey16Image {
  int width = 0;
  int height = 0;
  std::vector<std::uint16_t> values; // width * height
};

// A Grey16Image to a 16-bit greyscale PNG, the format depth datasets use.
// PNG stores 16-bit samples big-endian (high byte first) and compresses
// without loss. Throws ImageError if it can't be written or the size is
// wrong.
void savePng16(const Grey16Image &image, const std::filesystem::path &path);

// Reads a 16-bit greyscale PNG back exactly. Throws ImageError if the file
// can't be read or isn't one.
Grey16Image loadPng16(const std::filesystem::path &path);

// A test pattern: `cells` x `cells` squares alternating between two colours,
// `size` pixels across. The built-in texture "checker".
Image makeChecker(int size, int cells, glm::u8vec4 a, glm::u8vec4 b);

} // namespace rubblesim
