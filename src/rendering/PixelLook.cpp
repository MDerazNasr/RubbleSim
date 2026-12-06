#include "rubblesim/rendering/PixelLook.h"

#include <algorithm>
#include <cmath>

namespace rubblesim {

glm::ivec2 pixelResolution(int windowWidth, int windowHeight, int height) {
  if (height <= 0 || height >= windowHeight || windowHeight <= 0) {
    return {windowWidth, windowHeight};
  }
  const double scale =
      static_cast<double>(height) / static_cast<double>(windowHeight);
  const int width = static_cast<int>(std::lround(windowWidth * scale));
  return {std::max(width, 1), height};
}

} // namespace rubblesim
