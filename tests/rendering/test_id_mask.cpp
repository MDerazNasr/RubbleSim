// P9.4: the object-ID mask.
#include "rubblesim/rendering/Batching.h"
#include "rubblesim/rendering/IdMask.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

TEST_CASE("ID buffers become top-down masks, values unchanged") {
  // 3 x 2 as glReadPixels returns it, bottom row first.
  const std::vector<std::uint32_t> gl{1, 1, 6, // bottom row
                                      0, 7, 2};
  const rubblesim::IdImage mask = rubblesim::idsFromBuffer(3, 2, gl);
  CHECK(mask.at(0, 0) == 0); // the top row was OpenGL's last
  CHECK(mask.at(1, 0) == 7);
  CHECK(mask.at(2, 0) == 2);
  CHECK(mask.at(2, 1) == 6);
  CHECK_THROWS_AS(rubblesim::idsFromBuffer(2, 2, gl), std::invalid_argument);
}

TEST_CASE("The mask as a 16-bit PGM; ids past 16 bits are refused") {
  rubblesim::IdImage mask;
  mask.width = 3;
  mask.height = 1;
  mask.ids = {0, 6, 300};
  const auto path =
      std::filesystem::temp_directory_path() / "rubblesim_p94.pgm";
  rubblesim::saveIdPgm(mask, path);
  std::ifstream file(path, std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(file)),
                          std::istreambuf_iterator<char>());
  file.close();
  const std::string header = "P5\n3 1\n65535\n";
  REQUIRE(bytes.size() == header.size() + 6);
  CHECK(bytes.substr(0, header.size()) == header);
  CHECK(static_cast<unsigned char>(bytes[header.size() + 3]) == 6);
  CHECK(static_cast<unsigned char>(bytes[header.size() + 4]) == 1); // 300 >> 8
  CHECK(static_cast<unsigned char>(bytes[header.size() + 5]) ==
        44); // 300 & 255
  mask.ids[0] = 70000;
  CHECK_THROWS_AS(rubblesim::saveIdPgm(mask, path), rubblesim::ImageError);
  std::filesystem::remove(path);
}

TEST_CASE("Preview colours: black for nothing, stable and distinct") {
  CHECK(rubblesim::idColour(0) == glm::u8vec4(0, 0, 0, 255));
  CHECK(rubblesim::idColour(5) == rubblesim::idColour(5));
  std::set<std::tuple<int, int, int>> seen;
  for (std::uint32_t id = 1; id <= 60; ++id) {
    const glm::u8vec4 c = rubblesim::idColour(id);
    seen.emplace(c.r, c.g, c.b);
    CHECK(c.a == 255);
    // Consecutive objects (often neighbours in a scene) look clearly apart.
    const glm::u8vec4 next = rubblesim::idColour(id + 1);
    const int difference = std::abs(c.r - next.r) + std::abs(c.g - next.g) +
                           std::abs(c.b - next.b);
    CHECK(difference > 60);
  }
  CHECK(seen.size() == 60);
  rubblesim::IdImage mask;
  mask.width = 2;
  mask.height = 1;
  mask.ids = {0, 9};
  const rubblesim::Image preview = rubblesim::idPreview(mask);
  CHECK(preview.pixel(0, 0) == rubblesim::idColour(0));
  CHECK(preview.pixel(1, 0) == rubblesim::idColour(9));
}

TEST_CASE("Each instance carries its object's mask id") {
  rubblesim::DrawItem a;
  a.maskId = 6;
  rubblesim::DrawItem b;
  b.maskId = 1;
  b.transform.position.x = 2.0F;
  const auto batches = rubblesim::batchItems(std::vector{a, b}).batches;
  REQUIRE(batches.size() == 1);
  CHECK(batches[0].instances[0].maskId == 6);
  CHECK(batches[0].instances[1].maskId == 1);
}
