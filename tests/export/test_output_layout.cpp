// P9.9: the export folder's layout, and the 16-bit PNGs it holds.
#include "rubblesim/export/OutputLayout.h"
#include "rubblesim/rendering/Image.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;
using rubblesim::kFrameOutputs;

TEST_CASE("Frame file names: padded to 4 digits, never cut") {
  CHECK(rubblesim::frameFileName(0, "png") == "frame_0000.png");
  CHECK(rubblesim::frameFileName(42, "json") == "frame_0042.json");
  CHECK(rubblesim::frameFileName(12345, "png") == "frame_12345.png");
}

TEST_CASE("Frame paths follow the scope's layout") {
  CHECK(kFrameOutputs.size() == 7);
  CHECK(kFrameOutputs[0].kind == "rgb");
  CHECK(rubblesim::framePath("out/scenario_0001", kFrameOutputs[1], 60) ==
        fs::path("out/scenario_0001/frames/depth/frame_0060.png"));
  CHECK(rubblesim::framePath("o", kFrameOutputs[6], 7) ==
        fs::path("o/frames/contacts/frame_0007.json"));
  // The pattern in metadata.json names the same file.
  CHECK(rubblesim::framePattern(kFrameOutputs[2]) ==
        "frames/object_id/frame_{frame:04d}.png");
}

TEST_CASE("A new export never reuses a scenario folder") {
  const fs::path root = fs::temp_directory_path() / "rubblesim_layout_test";
  fs::remove_all(root);
  CHECK(rubblesim::nextScenarioFolder(root) == root / "scenario_0001");
  fs::create_directories(root / "scenario_0001");
  fs::create_directories(root / "scenario_0002");
  CHECK(rubblesim::nextScenarioFolder(root) == root / "scenario_0003");
  fs::remove_all(root);
}

TEST_CASE("The export plan: sorted, each frame once") {
  const std::vector<std::uint64_t> asked = {60, 0, 60, 30};
  CHECK(rubblesim::exportPlan(asked) == std::vector<std::uint64_t>{0, 30, 60});
}

TEST_CASE("16-bit PNG: every value comes back exactly") {
  // Values that 8 bits can't hold, both bytes varied, and rows that differ
  // (the "up" filter subtracts the row above, with wrap-around).
  rubblesim::Grey16Image image{3, 2, {0, 255, 256, 65535, 1234, 1}};
  const fs::path path = fs::temp_directory_path() / "rubblesim_png16.png";
  rubblesim::savePng16(image, path);

  std::ifstream file(path, std::ios::binary);
  char start[26] = {};
  file.read(start, sizeof(start));
  CHECK(std::string(start + 1, 3) == "PNG");
  CHECK(std::string(start + 12, 4) == "IHDR");
  CHECK(static_cast<int>(start[24]) == 16); // bit depth
  CHECK(static_cast<int>(start[25]) == 0);  // greyscale

  const rubblesim::Grey16Image back = rubblesim::loadPng16(path);
  CHECK(back.width == 3);
  CHECK(back.height == 2);
  CHECK(back.values == image.values);
  fs::remove(path);
}

TEST_CASE("16-bit PNG: a wrong size is refused") {
  const rubblesim::Grey16Image wrong{3, 2, {1, 2, 3}};
  CHECK_THROWS_AS(rubblesim::savePng16(wrong, "never.png"),
                  rubblesim::ImageError);
}
