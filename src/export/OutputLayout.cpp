#include "rubblesim/export/OutputLayout.h"

#include <algorithm>
#include <cstdio>

namespace rubblesim {

std::string frameFileName(std::uint64_t frame, std::string_view extension) {
  char number[32];
  std::snprintf(number, sizeof(number), "%04llu",
                static_cast<unsigned long long>(frame));
  return "frame_" + std::string(number) + "." + std::string(extension);
}

std::filesystem::path framePath(const std::filesystem::path &folder,
                                const FrameOutput &output,
                                std::uint64_t frame) {
  return folder / "frames" / std::string(output.kind) /
         frameFileName(frame, output.extension);
}

std::string framePattern(const FrameOutput &output) {
  return "frames/" + std::string(output.kind) + "/frame_{frame:04d}." +
         std::string(output.extension);
}

std::filesystem::path nextScenarioFolder(const std::filesystem::path &root) {
  for (unsigned long long n = 1;; ++n) {
    char name[32];
    std::snprintf(name, sizeof(name), "scenario_%04llu", n);
    std::filesystem::path folder = root / name;
    if (!std::filesystem::exists(folder)) {
      return folder;
    }
  }
}

std::vector<std::uint64_t> exportPlan(std::span<const std::uint64_t> frames) {
  std::vector<std::uint64_t> plan(frames.begin(), frames.end());
  std::sort(plan.begin(), plan.end());
  plan.erase(std::unique(plan.begin(), plan.end()), plan.end());
  return plan;
}

} // namespace rubblesim
