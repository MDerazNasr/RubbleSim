// P9.3: depth from the GPU's depth buffer to millimetres.
#include "rubblesim/rendering/Depth.h"

#include "rubblesim/rendering/Camera.h"

#include <doctest/doctest.h>

#include <glm/vec4.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using rubblesim::linearDepth;

namespace {

// What the GPU stores for a point `metres` in front of the camera: project
// it with our own projection matrix, divide by w, map -1..1 to 0..1.
double bufferValue(double metres, float nearMetres, float farMetres) {
  rubblesim::Camera camera;
  camera.nearPlane = nearMetres;
  camera.farPlane = farMetres;
  const glm::mat4 projection = rubblesim::projectionMatrix(camera, 100, 100);
  const glm::vec4 clip =
      projection * glm::vec4(0.0F, 0.0F, -static_cast<float>(metres), 1.0F);
  return 0.5 * (static_cast<double>(clip.z / clip.w) + 1.0);
}

} // namespace

TEST_CASE("Linear depth: the ends are near and far") {
  CHECK(linearDepth(0.0, 0.1, 30.0) == doctest::Approx(0.1));
  CHECK(linearDepth(1.0, 0.1, 30.0) == doctest::Approx(30.0));
}

TEST_CASE("Linear depth undoes the projection, at any distance") {
  for (const double metres : {0.15, 0.5, 1.0, 3.87, 10.0, 25.0}) {
    CAPTURE(metres);
    const double stored = bufferValue(metres, 0.1F, 30.0F);
    CHECK(linearDepth(stored, 0.1, 30.0) ==
          doctest::Approx(metres).epsilon(1e-4));
  }
}

TEST_CASE("The buffer isn't linear: half of it is used up very close") {
  // Halfway through the buffer is only 2 near far / (far + near) away:
  // 0.2 m when near is 0.1 m and far 30 m.
  CHECK(linearDepth(0.5, 0.1, 30.0) == doctest::Approx(0.19934).epsilon(1e-4));
  // And 1 m, a hundredth of the way to far, is already 90% through it.
  CHECK(bufferValue(1.0, 0.1F, 30.0F) > 0.9);
}

TEST_CASE("Depth images: millimetres, top row first, 0 for nothing") {
  const double nearM = 0.1;
  const double farM = 30.0;
  // 2 x 2 as glReadPixels returns it: BOTTOM row first.
  const std::vector<float> buffer{
      static_cast<float>(bufferValue(1.0, 0.1F, 30.0F)),     // bottom left
      static_cast<float>(bufferValue(2.5, 0.1F, 30.0F)),     // bottom right
      1.0F,                                                  // top left: none
      static_cast<float>(bufferValue(0.1234, 0.1F, 30.0F))}; // top right
  const rubblesim::DepthImage depth =
      rubblesim::depthFromBuffer(2, 2, buffer, nearM, farM);
  CHECK(depth.at(0, 1) == 1000); // the bottom row is now the last
  CHECK(depth.at(1, 1) == 2500);
  CHECK(depth.at(0, 0) == 0);   // nothing hit
  CHECK(depth.at(1, 0) == 123); // 123.4 mm rounds to 123
  CHECK_THROWS_AS(rubblesim::depthFromBuffer(3, 2, buffer, nearM, farM),
                  std::invalid_argument);
  // Past 65.535 m, 16 bits can't hold it: capped, not wrapped round.
  const std::vector<float> distant{
      static_cast<float>(bufferValue(80.0, 0.5F, 100.0F))};
  CHECK(rubblesim::depthFromBuffer(1, 1, distant, 0.5, 100.0).at(0, 0) ==
        65535);
}

TEST_CASE("A 16-bit PGM: header, then two bytes a pixel, high byte first") {
  rubblesim::DepthImage depth;
  depth.width = 2;
  depth.height = 1;
  depth.millimetres = {0x1234, 65535};
  const auto path =
      std::filesystem::temp_directory_path() / "rubblesim_p93.pgm";
  rubblesim::savePgm16(depth, path);
  std::ifstream file(path, std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(file)),
                          std::istreambuf_iterator<char>());
  const std::string header = "P5\n2 1\n65535\n";
  REQUIRE(bytes.size() == header.size() + 4);
  CHECK(bytes.substr(0, header.size()) == header);
  CHECK(static_cast<unsigned char>(bytes[header.size()]) == 0x12);
  CHECK(static_cast<unsigned char>(bytes[header.size() + 1]) == 0x34);
  CHECK(static_cast<unsigned char>(bytes[header.size() + 2]) == 0xFF);
  file.close();
  std::filesystem::remove(path);
}

TEST_CASE("The preview: nearest white, furthest dark grey, nothing black") {
  rubblesim::DepthImage depth;
  depth.width = 4;
  depth.height = 1;
  depth.millimetres = {2000, 4000, 6000, 0}; // nearest, middle, furthest, none
  const rubblesim::Image preview = rubblesim::depthPreview(depth);
  CHECK(preview.pixel(0, 0) == glm::u8vec4(255, 255, 255, 255));
  CHECK(preview.pixel(1, 0).r == 148); // half way from 255 to 40: 147.5
  CHECK(preview.pixel(2, 0) == glm::u8vec4(40, 40, 40, 255));
  CHECK(preview.pixel(3, 0) == glm::u8vec4(0, 0, 0, 255));
  // One distance everywhere: all white (no division by zero).
  depth.millimetres = {1500, 1500, 1500, 0};
  CHECK(rubblesim::depthPreview(depth).pixel(2, 0).r == 255);
}
