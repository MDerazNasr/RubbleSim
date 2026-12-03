#pragma once

#include "rubblesim/rendering/Renderer.h"

#include <filesystem>
#include <vector>

namespace rubblesim {

// Draws one 1280 x 720 frame offscreen and saves it as a PPM image. Prints the
// problem and returns false if drawing or saving fails.
bool saveFrame(const Renderer &renderer, const std::vector<DrawItem> &items,
               const Camera &camera, const std::filesystem::path &path);

} // namespace rubblesim
