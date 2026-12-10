#pragma once

#include "rubblesim/rendering/Image.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace rubblesim {

// Depth export (P9.3). The GPU's depth buffer doesn't hold distances: it
// holds a number from 0 (the near plane) to 1 (the far plane) that grows
// with 1 / distance, so most of its range is spent close to the camera.
// These functions turn it back into metres and save it.

// The distance in metres, along the camera's viewing direction, of a
// depth-buffer value `depth` (0 to 1) for a perspective camera with these
// near and far planes:
//
//   ndc = 2 depth - 1                    (back to -1..1)
//   distance = 2 near far / (far + near - ndc (far - near))
//
// depth 0 gives near, depth 1 gives far. (Along the view axis, not along
// the ray through the pixel: a flat wall facing the camera has the same
// depth everywhere, as depth cameras report it.)
double linearDepth(double depth, double nearMetres, double farMetres);

// A depth image: millimetres per pixel, top row first; 0 means nothing was
// hit (the background), the usual convention for depth cameras.
struct DepthImage {
  int width = 0;
  int height = 0;
  std::vector<std::uint16_t> millimetres;
  std::uint16_t at(int x, int y) const {
    return millimetres[static_cast<std::size_t>(y) *
                           static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(x)];
  }
};

// From the depth buffer as glReadPixels returns it (floats, bottom row
// first) to millimetres, top row first. A depth of 1 (nothing drawn there)
// becomes 0; distances are rounded to the nearest millimetre and capped at
// 65,535 (65.5 m, the most 16 bits hold). Throws std::invalid_argument if
// the size doesn't match.
DepthImage depthFromBuffer(int width, int height,
                           std::span<const float> bottomUp, double nearMetres,
                           double farMetres);

// A 16-bit PGM ("P5", maxval 65535, two bytes per pixel, high byte first as
// the format requires): exact millimetres, readable by numpy and OpenCV.
// (stb_image_write can't write 16-bit PNG.) Throws ImageError on failure.
void savePgm16(const DepthImage &depth, const std::filesystem::path &path);

// The same millimetres as a 16-bit greyscale PNG (P9.9), the export
// layout's format and the one depth datasets use. Throws ImageError.
void saveDepthPng16(const DepthImage &depth, const std::filesystem::path &path);

// An 8-bit picture of it for people: the nearest thing in the image white,
// the furthest dark grey (40), nothing hit black; linear in millimetres
// between them. Stretched to the image's own range, because the sensor's
// far plane is usually well beyond the scene and a near-to-far scale would
// leave everything one grey.
Image depthPreview(const DepthImage &depth);

} // namespace rubblesim
