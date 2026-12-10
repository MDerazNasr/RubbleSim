#include "rubblesim/rendering/Image.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

using rubblesim::Image;

TEST_CASE("An image holds rows from the top, 4 bytes a pixel") {
  Image image(3, 2, {10, 20, 30, 255});
  CHECK(image.rgba.size() == 3 * 2 * 4);
  image.setPixel(2, 1, {1, 2, 3, 4});
  CHECK(image.pixel(2, 1) == glm::u8vec4(1, 2, 3, 4));
  CHECK(image.rgba[(1 * 3 + 2) * 4 + 3] == 4); // row 1, column 2, alpha
  CHECK(image.pixel(0, 0) == glm::u8vec4(10, 20, 30, 255));
}

TEST_CASE("A checker alternates its two colours") {
  const Image checker =
      rubblesim::makeChecker(8, 2, {255, 0, 0, 255}, {0, 0, 255, 255});
  CHECK(checker.pixel(0, 0) == glm::u8vec4(255, 0, 0, 255)); // top-left
  CHECK(checker.pixel(7, 0) == glm::u8vec4(0, 0, 255, 255)); // top-right
  CHECK(checker.pixel(0, 7) == glm::u8vec4(0, 0, 255, 255)); // bottom-left
  CHECK(checker.pixel(7, 7) == glm::u8vec4(255, 0, 0, 255));
  CHECK(checker.pixel(3, 3) == glm::u8vec4(255, 0, 0, 255)); // cell edges
  CHECK(checker.pixel(4, 3) == glm::u8vec4(0, 0, 255, 255));
}

TEST_CASE("A PNG written and read back has the same pixels") {
  const auto path =
      std::filesystem::temp_directory_path() / "rubblesim_test_image.png";
  Image original(5, 3, {0, 0, 0, 255});
  original.setPixel(0, 0, {255, 0, 0, 255}); // top-left red
  original.setPixel(4, 2, {0, 255, 0, 128}); // bottom-right half-clear green
  original.setPixel(2, 1, {12, 34, 56, 0});  // fully clear
  rubblesim::savePng(original, path);
  const Image loaded = rubblesim::loadImage(path);
  CHECK(loaded.width == 5);
  CHECK(loaded.height == 3);
  CHECK(loaded.rgba == original.rgba); // lossless, same row order
  std::filesystem::remove(path);
}

TEST_CASE("A missing or broken image is an error naming the file") {
  const auto missing =
      std::filesystem::temp_directory_path() / "rubblesim_no_such_image.png";
  CHECK_THROWS_WITH_AS(rubblesim::loadImage(missing),
                       doctest::Contains("rubblesim_no_such_image.png"),
                       rubblesim::ImageError);
}

TEST_CASE("OpenGL's bottom-up rows become a top-down image (P9.2)") {
  // 2 x 3 pixels as glReadPixels gives them: row 0 is the BOTTOM. Each
  // pixel's red is its row as read, green its column.
  std::vector<std::uint8_t> gl;
  for (std::uint8_t row = 0; row < 3; ++row) {
    for (std::uint8_t column = 0; column < 2; ++column) {
      gl.insert(gl.end(), {row, column, 7, 255});
    }
  }
  const rubblesim::Image image = rubblesim::fromBottomUpRows(2, 3, gl);
  REQUIRE(image.width == 2);
  REQUIRE(image.height == 3);
  // The image's top row is OpenGL's last row; left and right are unchanged.
  CHECK(image.pixel(0, 0) == glm::u8vec4(2, 0, 7, 255));
  CHECK(image.pixel(1, 0) == glm::u8vec4(2, 1, 7, 255));
  CHECK(image.pixel(0, 2) == glm::u8vec4(0, 0, 7, 255));
  CHECK(image.pixel(1, 1) == glm::u8vec4(1, 1, 7, 255));
  CHECK_THROWS_AS(rubblesim::fromBottomUpRows(2, 2, gl), std::invalid_argument);
  CHECK(rubblesim::fromBottomUpRows(0, 0, {}).rgba.empty());
}

TEST_CASE("PNG and PPM files hold the same pixels, top row first") {
  rubblesim::Image image(3, 2, {10, 20, 30, 255});
  image.setPixel(0, 0, {200, 0, 0, 255}); // top left: red
  image.setPixel(2, 1, {0, 0, 200, 255}); // bottom right: blue
  const auto folder = std::filesystem::temp_directory_path();
  const auto png = folder / "rubblesim_p92.png";
  const auto ppm = folder / "rubblesim_p92.ppm";
  rubblesim::savePng(image, png);
  rubblesim::savePpm(image, ppm);
  const rubblesim::Image back = rubblesim::loadImage(png);
  CHECK(back.width == 3);
  CHECK(back.height == 2);
  CHECK(back.rgba == image.rgba);
  // The PPM: a header, then RGB top row first.
  std::ifstream file(ppm, std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(file)),
                          std::istreambuf_iterator<char>());
  const std::string header = "P6\n3 2\n255\n";
  REQUIRE(bytes.size() == header.size() + 3 * 2 * 3);
  CHECK(bytes.substr(0, header.size()) == header);
  const auto at = [&](int x, int y, int channel) {
    return static_cast<unsigned char>(
        bytes[header.size() +
              static_cast<std::size_t>((y * 3 + x) * 3 + channel)]);
  };
  CHECK(at(0, 0, 0) == 200); // top left red
  CHECK(at(2, 1, 2) == 200); // bottom right blue
  CHECK(at(1, 0, 1) == 20);
  file.close();
  std::filesystem::remove(png);
  std::filesystem::remove(ppm);
  CHECK_THROWS_AS(rubblesim::savePpm(image, folder / "no/such/dir/x.ppm"),
                  rubblesim::ImageError);
}
