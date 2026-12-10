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
#include <cstdlib>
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

namespace {

// The CRC-32 every PNG chunk ends with (the same one zip files use), so a
// reader can tell a damaged chunk. Bit by bit: slower than a table, but the
// chunks we check are small.
std::uint32_t crc32(std::span<const std::uint8_t> bytes,
                    std::uint32_t crc = 0xFFFFFFFFU) {
  for (const std::uint8_t byte : bytes) {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
  }
  return crc;
}

void appendBigEndian(std::vector<std::uint8_t> &out, std::uint32_t value) {
  out.push_back(static_cast<std::uint8_t>(value >> 24));
  out.push_back(static_cast<std::uint8_t>(value >> 16));
  out.push_back(static_cast<std::uint8_t>(value >> 8));
  out.push_back(static_cast<std::uint8_t>(value));
}

// A PNG chunk: its length, its four-letter type, the data, then the CRC of
// the type and data.
void appendChunk(std::vector<std::uint8_t> &out, const char (&type)[5],
                 std::span<const std::uint8_t> data) {
  appendBigEndian(out, static_cast<std::uint32_t>(data.size()));
  const std::size_t typeAt = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  const std::span<const std::uint8_t> checked(out.data() + typeAt,
                                              4 + data.size());
  appendBigEndian(out, crc32(checked) ^ 0xFFFFFFFFU);
}

} // namespace

void savePng16(const Grey16Image &image, const std::filesystem::path &path) {
  const auto width = static_cast<std::size_t>(image.width);
  const auto height = static_cast<std::size_t>(image.height);
  if (image.width <= 0 || image.height <= 0 ||
      image.values.size() != width * height) {
    throw ImageError("can't write " + path.string() + ": wrong image size");
  }
  // Each row: a filter byte, then 2 bytes a pixel, high byte first. Filter
  // 2 ("up") stores each byte minus the one above it: neighbouring rows of
  // a depth image are alike, so most differences are small and compress
  // well.
  const std::size_t stride = width * 2;
  std::vector<std::uint8_t> rows(height * (stride + 1));
  std::vector<std::uint8_t> above(stride, 0);
  std::vector<std::uint8_t> row(stride);
  for (std::size_t y = 0; y < height; ++y) {
    for (std::size_t x = 0; x < width; ++x) {
      const std::uint16_t v = image.values[y * width + x];
      row[2 * x] = static_cast<std::uint8_t>(v >> 8);
      row[2 * x + 1] = static_cast<std::uint8_t>(v & 0xFF);
    }
    std::uint8_t *out = rows.data() + y * (stride + 1);
    out[0] = 2;
    for (std::size_t i = 0; i < stride; ++i) {
      out[1 + i] = static_cast<std::uint8_t>(row[i] - above[i]);
    }
    above = row;
  }
  // zlib-compressed by stb_image_write's compressor (the same one savePng
  // uses), freed with free() as it was allocated with malloc().
  int compressedSize = 0;
  const std::unique_ptr<std::uint8_t, decltype(&std::free)> compressed(
      stbi_zlib_compress(rows.data(), static_cast<int>(rows.size()),
                         &compressedSize, 8),
      &std::free);
  if (!compressed) {
    throw ImageError("can't compress " + path.string());
  }

  std::vector<std::uint8_t> file = {0x89, 'P',  'N',  'G',
                                    '\r', '\n', 0x1A, '\n'};
  std::vector<std::uint8_t> header;
  appendBigEndian(header, static_cast<std::uint32_t>(width));
  appendBigEndian(header, static_cast<std::uint32_t>(height));
  // 16 bits, colour type 0 (greyscale), deflate, standard filters, no
  // interlacing.
  header.insert(header.end(), {16, 0, 0, 0, 0});
  appendChunk(file, "IHDR", header);
  appendChunk(file, "IDAT",
              std::span<const std::uint8_t>(
                  compressed.get(), static_cast<std::size_t>(compressedSize)));
  appendChunk(file, "IEND", {});

  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char *>(file.data()),
            static_cast<std::streamsize>(file.size()));
  out.close();
  if (out.fail()) {
    throw ImageError("can't write " + path.string());
  }
}

Grey16Image loadPng16(const std::filesystem::path &path) {
  int width = 0;
  int height = 0;
  int channels = 0;
  // stb_image reads 16-bit PNGs into native 16-bit numbers; asking for one
  // channel would quietly convert colour, so check what the file holds.
  const std::unique_ptr<std::uint16_t, decltype(&stbi_image_free)> pixels(
      stbi_load_16(path.string().c_str(), &width, &height, &channels, 0),
      &stbi_image_free);
  if (!pixels) {
    throw ImageError("can't read " + path.string() + ": " +
                     stbi_failure_reason());
  }
  if (channels != 1 || !stbi_is_16_bit(path.string().c_str())) {
    throw ImageError(path.string() + " isn't a 16-bit greyscale PNG");
  }
  Grey16Image image;
  image.width = width;
  image.height = height;
  image.values.assign(pixels.get(),
                      pixels.get() + static_cast<std::size_t>(width) * height);
  return image;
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
