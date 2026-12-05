#include "rubblesim/rendering/PixelLook.h"

#include <doctest/doctest.h>

using rubblesim::pixelResolution;

TEST_CASE("The pixel look keeps the window's shape at fewer rows") {
  CHECK(pixelResolution(1280, 720, 240) == glm::ivec2(427, 240));
  CHECK(pixelResolution(1280, 720, 180) == glm::ivec2(320, 180));
  CHECK(pixelResolution(2560, 1440, 240) == glm::ivec2(427, 240)); // Retina
  CHECK(pixelResolution(720, 1280, 240) == glm::ivec2(135, 240));  // tall
  CHECK(pixelResolution(1000, 100, 1) == glm::ivec2(10, 1));
  CHECK(pixelResolution(1, 1000, 10) == glm::ivec2(1, 10)); // never 0 wide
}

TEST_CASE("Off, or no smaller than the window: full resolution") {
  CHECK(pixelResolution(1280, 720, 0) == glm::ivec2(1280, 720));
  CHECK(pixelResolution(1280, 720, -5) == glm::ivec2(1280, 720));
  CHECK(pixelResolution(1280, 720, 720) == glm::ivec2(1280, 720));
  CHECK(pixelResolution(1280, 720, 2000) == glm::ivec2(1280, 720));
  CHECK(pixelResolution(0, 0, 240) == glm::ivec2(0, 0)); // minimised
}
