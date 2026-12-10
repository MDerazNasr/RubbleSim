#pragma once

#include "rubblesim/rendering/Image.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace rubblesim {

// The object-ID mask (P9.4): for every pixel, which object it shows. Values
// are object id + 1, so 0 means nothing (the background) and object 0 (the
// floor) is 1. Top row first.
struct IdImage {
  int width = 0;
  int height = 0;
  std::vector<std::uint32_t> ids;
  std::uint32_t at(int x, int y) const {
    return ids[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(x)];
  }
};

// From glReadPixels (one unsigned integer per pixel, bottom row first) to
// top row first. Throws std::invalid_argument if the size doesn't match.
IdImage idsFromBuffer(int width, int height,
                      std::span<const std::uint32_t> bottomUp);

// As a 16-bit PGM (exact values; P5, maxval 65535, high byte first). Throws
// ImageError if a value doesn't fit 16 bits or the file can't be written.
void saveIdPgm(const IdImage &mask, const std::filesystem::path &path);

// The same values as a 16-bit greyscale PNG (P9.9). Throws ImageError as
// saveIdPgm does.
void saveIdPng16(const IdImage &mask, const std::filesystem::path &path);

// A picture of it for people: each object its own colour (spread round the
// colour wheel by the golden ratio, so neighbouring ids look different),
// nothing black. The same id always gets the same colour.
Image idPreview(const IdImage &mask);
glm::u8vec4 idColour(std::uint32_t maskId);

} // namespace rubblesim
