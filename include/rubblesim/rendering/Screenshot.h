#pragma once

#include "rubblesim/rendering/Renderer.h"

#include <filesystem>
#include <functional>
#include <vector>

namespace rubblesim {

// Draws one 1280 x 720 frame offscreen and saves it as a PPM image. Prints the
// problem and returns false if drawing or saving fails. overlay, if given,
// draws on top of the scene (the control panel) before the pixels are read.
bool saveFrame(Renderer &renderer, const std::vector<DrawItem> &items,
               const DebugLines &lines, const Camera &camera,
               const std::filesystem::path &path,
               const std::function<void()> &overlay = {});

} // namespace rubblesim
