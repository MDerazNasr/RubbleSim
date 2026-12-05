#include "rubblesim/rendering/Image.h"

#include <doctest/doctest.h>

#include <filesystem>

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
