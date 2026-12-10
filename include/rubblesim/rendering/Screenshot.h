#pragma once

#include "rubblesim/rendering/Renderer.h"

#include <filesystem>
#include <functional>
#include <vector>

namespace rubblesim {

// Draws one 1280 x 720 frame offscreen and saves it as a PPM image. Prints the
// problem and returns false if drawing or saving fails. overlay, if given,
// draws on top of the scene (the control panel) before the pixels are read.
// drawSeconds, if given, receives the time from the first draw call to the
// pixels being read (the GPU's work included), not saving the file.
// Saves RGB pixels read from OpenGL (first row = the bottom of the picture)
// as a binary PPM, top row first. False if the file can't be written.
bool writePpm(const std::filesystem::path &path, int width, int height,
              const std::vector<char> &pixels);

bool saveFrame(Renderer &renderer, const std::vector<DrawItem> &items,
               const DebugLines &lines, const Camera &camera,
               const std::filesystem::path &path,
               const std::function<void()> &overlay = {},
               double *drawSeconds = nullptr);

} // namespace rubblesim
