#include "rubblesim/rendering/Image.h"

// stb_image and stb_image_write are single-header libraries: this one file
// compiles their code (the _IMPLEMENTATION defines); every other file would
// only see declarations.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include <stb_image.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace rubblesim {

Image::Image(int widthPixels, int heightPixels, glm::u8vec4 fill)
    : width(widthPixels), height(heightPixels) {
  rgba.resize(static_cast<std::size_t>(width) * height * 4);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      setPixel(x, y, fill);
    }
  }
}

glm::u8vec4 Image::pixel(int x, int y) const {
  const std::size_t i = (static_cast<std::size_t>(y) * width + x) * 4;
  return {rgba[i], rgba[i + 1], rgba[i + 2], rgba[i + 3]};
}

void Image::setPixel(int x, int y, glm::u8vec4 colour) {
  const std::size_t i = (static_cast<std::size_t>(y) * width + x) * 4;
  rgba[i] = colour.r;
  rgba[i + 1] = colour.g;
  rgba[i + 2] = colour.b;
  rgba[i + 3] = colour.a;
}

Image loadImage(const std::filesystem::path &path) {
  int width = 0;
  int height = 0;
  int channels = 0;
  // 4: give back RGBA whatever the file holds (grey, RGB...). stb allocates
  // with malloc; the unique_ptr hands it back with stbi_image_free.
  const std::unique_ptr<stbi_uc, void (*)(void *)> pixels(
      stbi_load(path.string().c_str(), &width, &height, &channels, 4),
      stbi_image_free);
  if (!pixels) {
    throw ImageError("can't read image " + path.string() + ": " +
                     stbi_failure_reason());
  }
  Image image;
  image.width = width;
  image.height = height;
  image.rgba.resize(static_cast<std::size_t>(width) * height * 4);
  std::memcpy(image.rgba.data(), pixels.get(), image.rgba.size());
  return image;
}

void savePng(const Image &image, const std::filesystem::path &path) {
  const int ok =
      stbi_write_png(path.string().c_str(), image.width, image.height, 4,
                     image.rgba.data(), image.width * 4);
  if (ok == 0) {
    throw ImageError("can't write " + path.string());
  }
}

void savePpm(const Image &image, const std::filesystem::path &path) {
  std::ofstream file(path, std::ios::binary);
  file << "P6\n" << image.width << " " << image.height << "\n255\n";
  std::vector<char> row(static_cast<std::size_t>(image.width) * 3);
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < image.width; ++x) {
      const glm::u8vec4 p = image.pixel(x, y);
      row[static_cast<std::size_t>(x) * 3] = static_cast<char>(p.r);
      row[static_cast<std::size_t>(x) * 3 + 1] = static_cast<char>(p.g);
      row[static_cast<std::size_t>(x) * 3 + 2] = static_cast<char>(p.b);
    }
    file.write(row.data(), static_cast<std::streamsize>(row.size()));
  }
  file.close();
  if (file.fail()) {
    throw ImageError("can't write " + path.string());
  }
}

Image fromBottomUpRows(int width, int height,
                       std::span<const std::uint8_t> rgba) {
  const std::size_t rowBytes = static_cast<std::size_t>(width) * 4;
  if (width < 0 || height < 0 ||
      rgba.size() != rowBytes * static_cast<std::size_t>(height)) {
    throw std::invalid_argument("fromBottomUpRows: the pixels don't match "
                                "the size");
  }
  Image image;
  image.width = width;
  image.height = height;
  image.rgba.resize(rgba.size());
  for (int y = 0; y < height; ++y) {
    // OpenGL's row 0 is the bottom: it becomes the file's last row.
    const std::size_t from =
        static_cast<std::size_t>(height - 1 - y) * rowBytes;
    std::copy_n(rgba.begin() + static_cast<std::ptrdiff_t>(from), rowBytes,
                image.rgba.begin() +
                    static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) *
                                                rowBytes));
  }
  return image;
}

Image makeChecker(int size, int cells, glm::u8vec4 a, glm::u8vec4 b) {
  Image image(size, size, a);
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const int cx = x * cells / size;
      const int cy = y * cells / size;
      if ((cx + cy) % 2 == 1) {
        image.setPixel(x, y, b);
      }
    }
  }
  return image;
}

} // namespace rubblesim
